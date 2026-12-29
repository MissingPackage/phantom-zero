#include "phantom.h"
#ifdef PHANTOM_TEST_DEVICE
#include "fake_furi.h"
#else
#include <furi.h>
#include <furi_hal.h>
#include <furi_hal_infrared.h>
#include <lib/infrared/encoder_decoder/infrared.h>
#include <notification/notification_messages.h>
#include <gui/gui.h>
#include <storage/storage.h>
#include <lib/subghz/devices/cc1101_configs.h>
#endif
#include <stdlib.h>

static const uint32_t centers[Bands] = {315000000, 433920000, 868350000};
static const char* const slots[] = {APP_DATA_PATH("a.bin"), APP_DATA_PATH("b.bin")};
static const char* const dex_slots[] = {APP_DATA_PATH("dex_a.bin"), APP_DATA_PATH("dex_b.bin")};
static const char* const places_slots[] = {APP_DATA_PATH("places_a.bin"), APP_DATA_PATH("places_b.bin")};
enum { QueueSize = 128 };

typedef struct {
    Phantom model;
    FuriMessageQueue* keys;
    FuriMutex* lock;
    uint8_t frame[Frame];
    uint32_t serial, dex_serial, places_serial, edges;
    uint16_t timings[QueueSize];
    uint32_t produced, consumed, last_edge, last_alert;
    InfraredDecoderHandler* decoder;
    NotificationApp* notifications;
    bool stop, radio, infrared, dropped, decoding, alerted;
} App;

static void draw(Canvas* canvas, void* context) {
    App* a = context;
    if(furi_mutex_acquire(a->lock, FuriWaitForever) == FuriStatusOk) {
        canvas_clear(canvas);
        canvas_draw_xbm(canvas, 0, 0, 128, 64, a->frame);
        furi_mutex_release(a->lock);
    }
}

static void refresh(App* a, ViewPort* port) {
    if(furi_mutex_acquire(a->lock, FuriWaitForever) == FuriStatusOk) {
        phantom_render(&a->model, a->frame);
        furi_mutex_release(a->lock);
    }
    view_port_update(port);
}

static void input(InputEvent* e, void* context) {
    App* a = context;
    Key key;
    if(e->key == InputKeyBack && e->type == InputTypePress) {
        // Exit stays available even if the user has filled the input queue.
        __atomic_store_n(&a->stop, true, __ATOMIC_RELAXED);
        key = Back;
    } else if(e->key == InputKeyOk && e->type == InputTypeLong) {
        key = HoldOk;
    } else if(e->type == InputTypeShort) {
        switch(e->key) {
        case InputKeyLeft:
            key = Left;
            break;
        case InputKeyRight:
            key = Right;
            break;
        case InputKeyUp:
            key = Up;
            break;
        case InputKeyDown:
            key = Down;
            break;
        case InputKeyOk:
            key = Ok;
            break;
        default:
            return;
        }
    } else
        return;
    furi_message_queue_put(a->keys, &key, 0);
}

static void edge(void* context, bool level, uint32_t duration) {
    App* a = context;
    __atomic_fetch_add(&a->edges, 1, __ATOMIC_RELAXED);
    if(!duration) return;
    uint32_t head = __atomic_load_n(&a->produced, __ATOMIC_RELAXED);
    if(head - __atomic_load_n(&a->consumed, __ATOMIC_ACQUIRE) >= QueueSize) {
        __atomic_store_n(&a->dropped, true, __ATOMIC_RELEASE);
        return;
    }
    a->timings[head % QueueSize] = (level ? 0x8000 : 0) | (duration > 32767 ? 32767 : duration);
    __atomic_store_n(&a->produced, head + 1, __ATOMIC_RELEASE);
}

static void decoded(App* a, const InfraredMessage* message) {
    if(message && message->protocol >= 0 && message->protocol < InfraredProtocolMAX)
        phantom_protocol(&a->model, infrared_get_protocol_name(message->protocol));
}

// Single producer in the IR interrupt. Decode a bounded snapshot on the app thread.
static void drain(App* a, bool discard) {
    if(!a->decoder) return;
    Phantom* p = &a->model;
    bool dropped = __atomic_exchange_n(&a->dropped, false, __ATOMIC_ACQ_REL);
    uint32_t head = __atomic_load_n(&a->produced, __ATOMIC_ACQUIRE);
    uint32_t tail = __atomic_load_n(&a->consumed, __ATOMIC_RELAXED);
    if(discard || dropped) {
        __atomic_store_n(&a->consumed, head, __ATOMIC_RELEASE);
        if(a->decoding) infrared_reset_decoder(a->decoder);
        a->decoding = false;
        if(dropped && !discard) {
            p->overflow = true;
            p->protocol[0] = 0;
            p->nwave = 0;
        }
        return;
    }
    uint32_t now = furi_get_tick();
    while(tail != head) {
        uint16_t v = a->timings[tail++ % QueueSize];
        bool mark = v & 0x8000;
        uint32_t us = v & 0x7fff;
        if(!a->decoding) {
            if(!mark) continue;
            p->overflow = p->clipped = false;
            p->protocol[0] = 0;
            p->nwave = 0;
            a->decoding = true;
        }
        phantom_pulse(p, mark, us);
        decoded(a, infrared_decode(a->decoder, mark, us));
        a->last_edge = now;
    }
    __atomic_store_n(&a->consumed, tail, __ATOMIC_RELEASE);
    if(a->decoding && now - a->last_edge >= furi_ms_to_ticks(30)) {
        decoded(a, infrared_check_decoder_ready(a->decoder));
        infrared_reset_decoder(a->decoder);
        a->decoding = false;
    }
}

static void notify(App* a, unsigned source) {
    if(!a->notifications || !a->model.alerts || source >= Sources) return;
    uint32_t now = furi_get_tick();
    if(a->alerted && now - a->last_alert < furi_ms_to_ticks(1500)) return;
    a->alerted = true;
    a->last_alert = now;
    static const NotificationSequence* const colors[Sources] = {
        &sequence_blink_blue_100, &sequence_blink_green_100,
        &sequence_blink_red_100, &sequence_blink_magenta_100};
    if(a->model.alerts & 1) notification_message(a->notifications, colors[source]);
    if(a->model.alerts & 2) notification_message(a->notifications, &sequence_single_vibro);
}

static void profile(App* a, bool save, Action kind) {
    bool dex = kind == SaveDex, places = kind == SavePlaces;
    const char* const* paths = dex ? dex_slots : places ? places_slots : slots;
    uint32_t* serial = dex ? &a->dex_serial : places ? &a->places_serial : &a->serial;
    Disk* disk = dex ? &a->model.dex_disk : places ? &a->model.places_disk : &a->model.disk;
    Storage* storage = furi_record_open(RECORD_STORAGE);
    File* file = storage_file_alloc(storage);
    uint8_t data[Record];
    if(save) {
        uint32_t next = *serial + 1;
        *disk = SaveFailed;
        storage_common_mkdir(storage, APP_DATA_PATH(""));
        bool packed = dex ? phantom_pack_dex(&a->model, next, data) :
                      places ? phantom_pack_places(&a->model, next, data) :
                               phantom_pack(&a->model, next, data);
        if(packed) {
            bool ok = storage_file_open(file, paths[next & 1], FSAM_WRITE, FSOM_CREATE_ALWAYS) &&
                      storage_file_write(file, data, Record) == Record && storage_file_sync(file);
            if(storage_file_close(file) && ok) {
                *serial = next;
                *disk = Saved;
            }
        }
    } else {
        for(int i = 0; i < 2; ++i) {
            if(storage_file_open(file, paths[i], FSAM_READ, FSOM_OPEN_EXISTING)) {
                if(storage_file_size(file) == Record &&
                   storage_file_read(file, data, Record) == Record) {
                    if(dex)
                        phantom_unpack_dex(&a->model, serial, data);
                    else if(places)
                        phantom_unpack_places(&a->model, serial, data);
                    else
                        phantom_unpack(&a->model, serial, data);
                }
            }
            storage_file_close(file);
        }
    }
    storage_file_free(file);
    furi_record_close(RECORD_STORAGE);
}

static uint32_t bin_frequency(unsigned bin) {
    return centers[bin / 5] - 600000u + (bin % 5) * 300000u;
}

static void tune(const App* a) {
    if(!a->radio) return;
    uint32_t hz = a->model.page == Waterfall ? bin_frequency(a->model.bin) : centers[a->model.next];
    furi_hal_subghz_idle();
    if(!furi_hal_subghz_is_frequency_valid(hz)) return;
    furi_hal_subghz_set_frequency_and_path(hz);
    furi_hal_subghz_rx();
}

static void start(App* a) {
    profile(a, false, SaveProfile);
    profile(a, false, SaveDex);
    profile(a, false, SavePlaces);
    a->notifications = furi_record_open(RECORD_NOTIFICATION);
    a->model.ir_busy = furi_hal_infrared_is_busy();
    if(!a->model.ir_busy) {
        a->decoder = infrared_alloc_decoder();
        furi_hal_infrared_async_rx_start();
        furi_hal_infrared_async_rx_set_capture_isr_callback(edge, a);
        a->infrared = true;
    }
    for(int i = 0; i < Bands; ++i) {
        if(!furi_hal_subghz_is_frequency_valid(centers[i])) {
            a->model.rf_error = true;
            return;
        }
    }
    furi_hal_subghz_reset();
    furi_hal_subghz_load_custom_preset(subghz_device_cc1101_preset_ook_270khz_async_regs);
    a->radio = true;
    tune(a);
}

static void stop(App* a) {
    if(a->infrared) {
        furi_hal_infrared_async_rx_stop();
        furi_hal_infrared_async_rx_set_capture_isr_callback(NULL, NULL);
        if(a->decoder) infrared_free_decoder(a->decoder);
    }
    if(a->radio) {
        furi_hal_subghz_idle();
        furi_hal_subghz_sleep();
    }
    if(a->notifications) furi_record_close(RECORD_NOTIFICATION);
}

int32_t phantom_zero_app(void* args) {
    (void)args;
    App* a = calloc(1, sizeof(App));
    if(!a) return -1;
    phantom_init(&a->model);
    a->keys = furi_message_queue_alloc(12, sizeof(Key));
    a->lock = furi_mutex_alloc(FuriMutexTypeNormal);
    ViewPort* port = view_port_alloc();
    view_port_draw_callback_set(port, draw, a);
    view_port_input_callback_set(port, input, a);
    Gui* gui = furi_record_open(RECORD_GUI);
    gui_add_view_port(gui, port, GuiLayerFullscreen);
    refresh(a, port);
    // Six observations per visit. Never backfill delayed samples.
    const uint32_t interval = furi_ms_to_ticks(15);
    int peak = -126;
    unsigned reads = 0;
    const uint32_t hz = furi_kernel_get_tick_frequency();
    uint32_t last = furi_get_tick(), visit_begin = last;
    while(!__atomic_load_n(&a->stop, __ATOMIC_RELAXED)) {
        Key key;
        uint32_t elapsed = furi_get_tick() - last;
        uint32_t wait = elapsed < interval ? interval - elapsed : 0;
        bool dirty = furi_message_queue_get(a->keys, &key, wait) == FuriStatusOk;
        if(__atomic_load_n(&a->stop, __ATOMIC_RELAXED)) break;
        if(dirty) {
            bool paused = a->model.paused;
            bool scanning = a->model.page == Waterfall;
            Action action = phantom_key(&a->model, key);
            if(action == Quit) break;
            if(action == StartLive) start(a);
            bool switching = scanning != (a->model.page == Waterfall);
            bool saving = action == SaveProfile || action == SaveDex || action == SavePlaces;
            if(saving) profile(a, true, action);
            if(action == TestAlert) notify(a, Bands);
            if((key == HoldOk && a->model.page == Memory) || paused != a->model.paused ||
               action == StartLive || action == StartCapture || saving || switching) {
                reads = 0;
                peak = -126;
                if(switching || (key == HoldOk && a->model.page == Memory)) tune(a);
                drain(a, true);
                __atomic_exchange_n(&a->edges, 0, __ATOMIC_RELAXED);
                visit_begin = last = furi_get_tick();
            }
        }
        drain(a, a->model.paused || a->model.page == Waterfall);
        if(furi_get_tick() - last >= interval) {
            bool scanning = a->model.page == Waterfall && !a->model.paused && a->radio;
            if(a->radio && !a->model.paused) {
                float rssi = scanning && !furi_hal_subghz_is_frequency_valid(bin_frequency(a->model.bin)) ?
                                 -126 : furi_hal_subghz_get_rssi();
                if(rssi >= -125 && rssi <= 0 && rssi > peak) peak = (int)(rssi - 0.5f);
            }
            if(scanning) {
                phantom_waterfall(&a->model, peak);
                peak = -126;
                __atomic_exchange_n(&a->edges, 0, __ATOMIC_RELAXED);
                tune(a);
                if(!a->model.bin) dirty = true;
            } else if(++reads == 6) {
                reads = 0;
                uint32_t edges = __atomic_exchange_n(&a->edges, 0, __ATOMIC_RELAXED);
                if(!a->model.menu && !a->model.paused) {
                    if(a->model.demo)
                        phantom_demo(&a->model);
                    else {
                        uint32_t now = furi_get_tick();
                        uint32_t ticks = now - visit_begin;
                        visit_begin = now;
                        uint32_t ms = ticks / hz * 1000u + (ticks % hz) * 1000u / hz;
                        uint32_t before = a->model.triggers;
                        phantom_visit(&a->model, peak, edges, ms);
                        if(before != a->model.triggers) notify(a, a->model.events[0].source);
                        tune(a);
                    }
                    dirty = true;
                }
                peak = -126;
            }
            last = furi_get_tick();
        }
        if(dirty) refresh(a, port);
    }
    stop(a);
    view_port_enabled_set(port, false);
    gui_remove_view_port(gui, port);
    view_port_free(port);
    furi_record_close(RECORD_GUI);
    furi_message_queue_free(a->keys);
    furi_mutex_free(a->lock);
    free(a);
    return 0;
}
