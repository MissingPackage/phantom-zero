#include "phantom.h"
#ifdef PHANTOM_TEST_DEVICE
#include "fake_furi.h"
#else
#include <furi.h>
#include <furi_hal.h>
#include <furi_hal_infrared.h>
#include <gui/gui.h>
#include <storage/storage.h>
#include <lib/subghz/devices/cc1101_configs.h>
#endif
#include <stdlib.h>

static const uint32_t centers[Bands] = {315000000, 433920000, 868350000};
static const char* const slots[] = {APP_DATA_PATH("a.bin"), APP_DATA_PATH("b.bin")};
static const char* const dex_slots[] = {APP_DATA_PATH("dex_a.bin"), APP_DATA_PATH("dex_b.bin")};

typedef struct {
    Phantom model;
    FuriMessageQueue* keys;
    FuriMutex* lock;
    uint8_t frame[Frame];
    uint32_t serial, dex_serial, edges;
    bool stop, radio, infrared;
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
    (void)level;
    (void)duration;
    App* a = context;
    __atomic_fetch_add(&a->edges, 1, __ATOMIC_RELAXED);
}

static void profile(App* a, bool save, bool dex) {
    const char* const* paths = dex ? dex_slots : slots;
    uint32_t* serial = dex ? &a->dex_serial : &a->serial;
    Disk* disk = dex ? &a->model.dex_disk : &a->model.disk;
    Storage* storage = furi_record_open(RECORD_STORAGE);
    File* file = storage_file_alloc(storage);
    uint8_t data[Record];
    if(save) {
        uint32_t next = *serial + 1;
        *disk = SaveFailed;
        storage_common_mkdir(storage, APP_DATA_PATH(""));
        if(dex ? phantom_pack_dex(&a->model, next, data) : phantom_pack(&a->model, next, data)) {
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

static void tune(const App* a) {
    if(!a->radio) return;
    furi_hal_subghz_idle();
    furi_hal_subghz_set_frequency_and_path(centers[a->model.next]);
    furi_hal_subghz_rx();
}

static void start(App* a) {
    profile(a, false, false);
    profile(a, false, true);
    a->model.ir_busy = furi_hal_infrared_is_busy();
    if(!a->model.ir_busy) {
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
    }
    if(a->radio) {
        furi_hal_subghz_idle();
        furi_hal_subghz_sleep();
    }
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
            Action action = phantom_key(&a->model, key);
            if(action == Quit) break;
            if(action == StartLive) start(a);
            bool saving = action == SaveProfile || action == SaveDex;
            if(saving) profile(a, true, action == SaveDex);
            if((key == HoldOk && a->model.page == Memory) || paused != a->model.paused ||
               action == StartLive || action == StartCapture || saving) {
                reads = 0;
                peak = -126;
                if(key == HoldOk && a->model.page == Memory) tune(a);
                __atomic_exchange_n(&a->edges, 0, __ATOMIC_RELAXED);
                visit_begin = last = furi_get_tick();
            }
        }
        if(furi_get_tick() - last >= interval) {
            if(a->radio && !a->model.paused) {
                float rssi = furi_hal_subghz_get_rssi();
                if(rssi >= -125 && rssi <= 0 && rssi > peak) peak = (int)(rssi - 0.5f);
            }
            if(++reads == 6) {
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
                        phantom_visit(&a->model, peak, edges, ms);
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
