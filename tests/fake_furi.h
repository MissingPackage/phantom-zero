#pragma once
#include <assert.h>
#include <string.h>

// Single-threaded contract checks for the real device loop. Each scheduled
// queue timeout advances a simulated wrapping clock and can deliver IR edges.
typedef int FuriMutex, Storage, Gui, Canvas, ViewPort, File;
typedef struct {
    Key data[12];
    unsigned count;
} FuriMessageQueue;
typedef enum {
    InputKeyLeft,
    InputKeyRight,
    InputKeyUp,
    InputKeyDown,
    InputKeyOk,
    InputKeyBack
} InputKey;
typedef enum { InputTypePress, InputTypeShort, InputTypeLong } InputType;
typedef struct {
    InputKey key;
    InputType type;
} InputEvent;
enum {
    FuriWaitForever = -1,
    FuriStatusOk = 0,
    FuriMutexTypeNormal,
    GuiLayerFullscreen,
    RECORD_GUI = 0,
    RECORD_STORAGE = 1,
    RECORD_NOTIFICATION,
    FSAM_WRITE,
    FSAM_READ,
    FSOM_OPEN_EXISTING,
    FSOM_CREATE_ALWAYS
};
#define APP_DATA_PATH(x) x
static const uint8_t subghz_device_cc1101_preset_ook_270khz_async_regs[1] = {0};

static struct {
    int refs[3], port, mutex, file, canvas;
    bool decoder, places_file;
    unsigned notifications, vibrations, decoded;
    bool locked, attached, open, ir, busy, invalid, powered, rx, preset, fail_sync, dex_file;
    uint32_t now, reads, last_hz, tunes, starts, closes, writes, frames, overflow, callbacks;
    FuriMessageQueue queue;
    void (*draw)(Canvas*, void*);
    void (*input)(InputEvent*, void*);
    void (*edge)(void*, bool, uint32_t);
    void *view_ctx, *ir_ctx;
} hw;

typedef int NotificationApp, NotificationSequence;
static const NotificationSequence sequence_blink_blue_100 = 1, sequence_blink_green_100 = 2,
    sequence_blink_red_100 = 3, sequence_blink_magenta_100 = 4, sequence_single_vibro = 5;

static void notification_message(NotificationApp* app, const NotificationSequence* seq) {
    assert(*app && seq && *seq >= 1 && *seq <= 5);
    ++hw.notifications;
    if(*seq == 5) ++hw.vibrations;
}

#ifdef PHANTOM_REAL_IR
#include <infrared.h>
#else
typedef int InfraredDecoderHandler;
typedef struct { int protocol; } InfraredMessage;
enum { InfraredProtocolMAX = 1 };
static InfraredDecoderHandler* infrared_alloc_decoder(void) {
    static int decoder;
    assert(!hw.decoder);
    hw.decoder = true;
    return &decoder;
}
static void infrared_free_decoder(InfraredDecoderHandler* decoder) {
    assert(decoder && hw.decoder && !hw.ir);
    hw.decoder = false;
}
static void infrared_reset_decoder(InfraredDecoderHandler* decoder) {
    assert(decoder && hw.decoder);
}
static const InfraredMessage* infrared_decode(InfraredDecoderHandler* d, bool level, uint32_t us) {
    assert(d && hw.decoder && us);
    (void)level;
    ++hw.decoded;
    return NULL;
}
static const InfraredMessage* infrared_check_decoder_ready(InfraredDecoderHandler* decoder) {
    static const InfraredMessage test = {0};
    assert(decoder && hw.decoder);
    return &test;
}
static const char* infrared_get_protocol_name(int protocol) {
    assert(protocol == 0);
    return "Mock";
}
#endif

static int* furi_record_open(int id) {
    assert(!hw.refs[id]);
    hw.refs[id] = 1;
    return &hw.refs[id];
}
static void furi_record_close(int id) {
    assert(hw.refs[id]);
    hw.refs[id] = 0;
}
static uint32_t furi_get_tick(void) {
    return hw.now;
}
static uint32_t furi_ms_to_ticks(uint32_t n) {
    return n;
}
static uint32_t furi_kernel_get_tick_frequency(void) {
    return 1000;
}
static FuriMutex* furi_mutex_alloc(int type) {
    assert(type == FuriMutexTypeNormal);
    return &hw.mutex;
}
static int furi_mutex_acquire(FuriMutex* m, int wait) {
    assert(m == &hw.mutex && !hw.locked && wait == FuriWaitForever);
    hw.locked = true;
    return FuriStatusOk;
}
static void furi_mutex_release(FuriMutex* m) {
    assert(hw.locked && m == &hw.mutex);
    hw.locked = false;
}
static void furi_mutex_free(FuriMutex* m) {
    assert(!hw.locked && m == &hw.mutex);
}
static FuriMessageQueue* furi_message_queue_alloc(unsigned n, unsigned size) {
    assert(n == 12 && size == sizeof(Key));
    return &hw.queue;
}
static int furi_message_queue_put(FuriMessageQueue* q, Key* k, unsigned wait) {
    assert(!wait);
    if(q->count < 12)
        q->data[q->count++] = *k;
    else {
        ++hw.overflow;
        return -1;
    }
    return FuriStatusOk;
}
static int furi_message_queue_get(FuriMessageQueue*, Key*, uint32_t);
static void furi_message_queue_free(FuriMessageQueue* q) {
    assert(q == &hw.queue && !hw.attached);
}
static ViewPort* view_port_alloc(void) {
    return &hw.port;
}
static void view_port_draw_callback_set(ViewPort* v, void (*cb)(Canvas*, void*), void* ctx) {
    assert(v == &hw.port);
    hw.draw = cb;
    hw.view_ctx = ctx;
}
static void view_port_input_callback_set(ViewPort* v, void (*cb)(InputEvent*, void*), void* ctx) {
    assert(v == &hw.port && ctx == hw.view_ctx);
    hw.input = cb;
}
static void gui_add_view_port(Gui* g, ViewPort* v, int layer) {
    assert(*g && v == &hw.port && layer == GuiLayerFullscreen);
    hw.attached = true;
}
static void view_port_update(ViewPort* v) {
    assert(v == &hw.port && hw.attached && !hw.locked);
    hw.draw(&hw.canvas, hw.view_ctx);
}
static void canvas_clear(Canvas* c) {
    assert(c == &hw.canvas && hw.locked);
}
static void canvas_draw_xbm(Canvas* c, int x, int y, int w, int h, const uint8_t* f) {
    assert(c == &hw.canvas && hw.locked && !x && !y && w == 128 && h == 64 && f);
    ++hw.frames;
}
static void view_port_enabled_set(ViewPort* v, bool active) {
    assert(v == &hw.port && !active);
}
static void gui_remove_view_port(Gui* g, ViewPort* v) {
    assert(*g && v == &hw.port && hw.attached);
    hw.attached = false;
}
static void view_port_free(ViewPort* v) {
    assert(!hw.attached && v == &hw.port);
}

static File* storage_file_alloc(Storage* s) {
    assert(*s);
    return &hw.file;
}
static void storage_common_mkdir(Storage* s, const char* dir) {
    assert(*s && dir);
}
static bool storage_file_open(File* f, const char* path, int mode, int flags) {
    assert(f == &hw.file && !hw.open && path && flags);
    hw.open = true;
    hw.dex_file = !strncmp(path, "dex_", 4);
    hw.places_file = !strncmp(path, "places_", 7);
    return mode == FSAM_WRITE;
}
static bool storage_file_close(File* f) {
    assert(f == &hw.file && hw.open);
    hw.open = false;
    ++hw.closes;
    return true;
}
static int storage_file_write(File* f, const uint8_t* data, int n) {
    assert(hw.open && f == &hw.file && n == Record &&
           !memcmp(data, hw.dex_file ? "PHD1" : hw.places_file ? "PHP1" : "PHZ1", 4));
    ++hw.writes;
    return n;
}
static bool storage_file_sync(File* f) {
    assert(hw.open && f == &hw.file);
    return !hw.fail_sync;
}
static void storage_file_free(File* f) {
    assert(f == &hw.file && !hw.open);
}
#define storage_file_read(f, data, n) 0
#define storage_file_size(f) 0

static bool furi_hal_infrared_is_busy(void) {
    return hw.busy;
}
static void furi_hal_infrared_async_rx_start(void) {
    assert(!hw.ir && !hw.busy);
    hw.ir = true;
}
static void furi_hal_infrared_async_rx_stop(void) {
    assert(hw.ir);
    hw.ir = false;
}
static void furi_hal_infrared_async_rx_set_capture_isr_callback(void (*cb)(void*, bool, uint32_t),
                                                                void* ctx) {
    assert((cb != NULL) == hw.ir);
    hw.edge = cb;
    hw.ir_ctx = ctx;
}
static bool furi_hal_subghz_is_frequency_valid(uint32_t hz) {
    return hz && !hw.invalid;
}
static void furi_hal_subghz_reset(void) {
    assert(!hw.invalid && !hw.powered);
    hw.powered = true;
    ++hw.starts;
}
static void furi_hal_subghz_load_custom_preset(const uint8_t* regs) {
    assert(hw.powered && regs);
    hw.preset = true;
}
static void furi_hal_subghz_idle(void) {
    assert(hw.powered);
    hw.rx = false;
}
static void furi_hal_subghz_set_frequency_and_path(uint32_t hz) {
    assert(hw.preset && !hw.rx && hw.powered);
    hw.last_hz = hz;
    ++hw.tunes;
}
static void furi_hal_subghz_rx(void) {
    assert(hw.last_hz && !hw.rx);
    hw.rx = true;
}
static float furi_hal_subghz_get_rssi(void) {
    assert(hw.rx && hw.powered);
    return ++hw.reads % 6 == 0 ? -88.0f : -101.0f;
}
static void furi_hal_subghz_sleep(void) {
    assert(!hw.rx && hw.powered);
    hw.powered = false;
}
typedef int Nfc, NfcScanner, LFRFIDWorker, ProtocolDict, ProtocolId, LFRFIDWorkerReadResult;
typedef struct {
    int type;
    struct {
        size_t protocol_num;
        unsigned* protocols;
    } data;
} NfcScannerEvent;
enum { NfcScannerEventTypeDetected, LFRFIDWorkerReadDone, LFRFIDWorkerReadTypeAuto,
       NfcProtocolNum = 4, LFRFIDProtocolMax = 5 };
typedef int ProtocolBase;
enum { LFRFIDProtocolInstaFob = 3 };
static int mock_nfc, mock_scanner, mock_dict, mock_lf;
static const ProtocolBase entries[] = {0, 1, 2, 3, 4};
static const ProtocolBase* const lfrfid_protocols[] = {
    &entries[0], &entries[1], &entries[2], &entries[3], &entries[4]};
static size_t available = 65536;
static size_t memmgr_get_free_heap(void) { return available; }
static size_t memmgr_heap_get_max_free_block(void) { return available / 2; }
static Nfc* nfc_alloc(void) {
    assert(!mock_lf && !mock_nfc && !hw.powered);
    mock_nfc = 1;
    return &mock_nfc;
}
static NfcScanner* nfc_scanner_alloc(Nfc* nfc) {
    assert(*nfc && !mock_scanner);
    return &mock_scanner;
}
static void nfc_scanner_start(NfcScanner* s, void (*cb)(NfcScannerEvent, void*), void* ctx) {
    assert(!*s && cb && ctx);
    *s = 1;
}
static void nfc_scanner_stop(NfcScanner* s) { assert(*s); *s = 0; }
static void nfc_scanner_free(NfcScanner* s) { assert(!*s); }
static void nfc_free(Nfc* n) { assert(*n && !mock_scanner); *n = 0; }
static const char* nfc_device_get_protocol_name(unsigned id) { assert(id == 1); return "Type A"; }
static ProtocolDict* protocol_dict_alloc(const ProtocolBase* const* base, int n) {
    assert(base && n == LFRFIDProtocolMax - 1 && !mock_dict);
    assert(*base[3] == 4);
    mock_dict = 1;
    return &mock_dict;
}
static LFRFIDWorker* lfrfid_worker_alloc(ProtocolDict* d) {
    assert(*d && !mock_nfc && !hw.powered);
    return &mock_lf;
}
static void lfrfid_worker_start_thread(LFRFIDWorker* w) { assert(!*w); *w = 1; }
static void lfrfid_worker_read_start(LFRFIDWorker* w, int mode, void (*cb)(int,int,void*), void* ctx) {
    assert(*w == 1 && mode == LFRFIDWorkerReadTypeAuto && cb && ctx);
    *w = 2;
}
static const char* protocol_dict_get_name(ProtocolDict* d, unsigned id) {
    assert(*d && id == 2);
    return "Mock LF";
}
static void lfrfid_worker_stop(LFRFIDWorker* w) { assert(*w == 2); *w = 1; }
static void lfrfid_worker_stop_thread(LFRFIDWorker* w) { assert(*w == 1); *w = 0; }
static void lfrfid_worker_free(LFRFIDWorker* w) { assert(!*w); }
static void protocol_dict_free(ProtocolDict* d) { assert(*d && !mock_lf); *d = 0; }
static void furi_hal_subghz_start_async_rx(void (*cb)(bool,uint32_t,void*), void* ctx) {
    assert(!hw.ir && cb && ctx && !hw.rx);
    furi_hal_subghz_rx();
}
static void furi_hal_subghz_stop_async_rx(void) {
    assert(hw.rx);
    furi_hal_subghz_idle();
}
