#define PHANTOM_TEST_DEVICE
#include "../src/flipper.c"
#include <stdio.h>

typedef enum {
    DemoLoop,
    PauseExit,
    Busy,
    BadBand,
    FailedSave,
    DexSave,
    PlacesSave,
    AlertTest,
    FullQueue,
    MenuExit,
    Cases
} Scenario;
static Scenario scenario;

static void send(InputKey key, InputType type) {
    InputEvent event = {key, type};
    hw.input(&event, hw.view_ctx);
}

static int furi_message_queue_get(FuriMessageQueue* q, Key* key, uint32_t wait) {
    App* a = hw.view_ctx;
    Phantom* p = &a->model;
    assert(++hw.callbacks < 1000 && hw.attached);
    if(hw.callbacks == 1) {
        if(scenario == MenuExit)
            send(InputKeyBack, InputTypePress);
        else {
            if(scenario == DemoLoop) send(InputKeyRight, InputTypeShort);
            send(InputKeyOk, InputTypeShort);
        }
    } else if(!q->count && p->menu) {
        send(InputKeyBack, InputTypePress);
    } else if(!q->count && p->tick >= 96) {
        if(!hw.invalid && !p->demo) {
            assert(a->radio && hw.last_hz == centers[p->next]);
            assert(p->band[0].floor == -88 && p->band[2].floor == -88);
        }
        assert(p->ir_busy == hw.busy && p->rf_error == hw.invalid);
        if(!hw.busy && !p->demo) {
            assert(p->ir_bursts == 1 && hw.decoded == 6);
            assert(!strcmp(p->protocol, "MOCK") && p->nwave == 6);
        }
        assert(p->elapsed_ms == 8640);
        if(scenario == PauseExit && !p->paused)
            send(InputKeyOk, InputTypeShort);
        else if(scenario == PlacesSave && p->page != Places) {
            send(InputKeyLeft, InputTypeShort);
            send(InputKeyLeft, InputTypeShort);
            p->captured = 1;
            send(InputKeyOk, InputTypeLong);
        } else if(scenario == AlertTest && p->page != Alerts) {
            for(int i = 0; i < Pages - Alerts; ++i)
                send(InputKeyLeft, InputTypeShort);
            send(InputKeyUp, InputTypeShort);
            send(InputKeyOk, InputTypeLong);
            send(InputKeyOk, InputTypeLong);
        } else if(scenario == DexSave && p->page != Dex) {
            for(int i = 0; i < Dex; ++i)
                send(InputKeyRight, InputTypeShort);
            send(InputKeyOk, InputTypeLong);
        } else if(scenario == DexSave && !a->dex_serial) {
            assert(p->dex_disk == SaveFailed && hw.writes == 1 && !a->serial);
            hw.fail_sync = false;
            send(InputKeyOk, InputTypeLong);
        } else if(scenario == FailedSave && p->page != Memory) {
            send(InputKeyLeft, InputTypeShort);
            send(InputKeyOk, InputTypeShort);
        } else if(scenario == FailedSave && !a->serial) {
            assert(p->disk == SaveFailed && hw.writes == 1);
            hw.fail_sync = false;
            send(InputKeyOk, InputTypeShort);
        } else {
            if(scenario == FailedSave) assert(p->disk == Saved && a->serial == 1);
            if(scenario == DexSave) assert(p->dex_disk == Saved && a->dex_serial == 1);
            if(scenario == PlacesSave) assert(p->places_disk == Saved && a->places_serial == 1);
            if(scenario == AlertTest) assert(hw.notifications == 2 && hw.vibrations == 1);
            if(scenario == FullQueue)
                for(int i = 0; i < 20; ++i)
                    send(InputKeyRight, InputTypeShort);
            send(InputKeyBack, InputTypePress);
        }
    }
    if(q->count) {
        *key = q->data[0];
        memmove(q->data, q->data + 1, --q->count * sizeof(Key));
        return FuriStatusOk;
    }
    hw.now += wait;
    if(hw.ir && p->tick == 33) hw.edge(hw.ir_ctx, true, 400);
    return -1;
}

static void identify_test(void) {
    App app = {0};
    Phantom* p = &app.model;
    phantom_init(p);
    p->panel = Identify;
    p->reader = NfcTag;
    available = 12000;
    identify_start(&app);
    assert(p->state == LowRam && !mock_scanner);
    available = 65536;
    for(unsigned i = 0; i < 100; ++i) {
        for(unsigned r = 0; r < Readers; ++r) {
            p->reader = r;
            hw.now = UINT32_MAX - 100;
            assert(phantom_key(p, Ok) == IdentifyOn);
            identify_start(&app);
            assert(!identify_poll(&app, 1000));
            if(r == Weather) {
                assert(app.weather_rx);
                hw.now += 90000;
                assert(identify_poll(&app, 1000) && p->state == TimedOut);
            } else if(r == NfcTag) {
                unsigned ids[] = {1};
                on_nfc((NfcScannerEvent){NfcScannerEventTypeDetected, {1, ids}}, &app);
                assert(identify_poll(&app, 1000) && p->state == Found);
                assert(!strcmp(p->result.name, "TYPE A"));
            } else {
                on_lf(LFRFIDWorkerReadDone, -1, &app);
                assert(!identify_poll(&app, 1000));
                on_lf(LFRFIDWorkerReadDone, 2, &app);
                assert(identify_poll(&app, 1000) && !strcmp(p->result.name, "MOCK LF"));
            }
            assert(!hw.powered && !mock_nfc && !mock_lf && !mock_dict);
            assert(phantom_key(p, Ok) == IdentifyOn);
            identify_start(&app);
            assert(phantom_key(p, Ok) == IdentifyOff);
            identify_stop(&app);
            assert(!hw.powered && !mock_nfc && !mock_lf && !mock_dict);
        }
    }
}

int main(void) {
    identify_test();
    App app = {0};
    app.decoder = infrared_alloc_decoder();
    app.produced = app.consumed = UINT32_MAX - 5;
    for(unsigned i = 0; i <= QueueSize; ++i)
        edge(&app, i % 2, 500);
    drain(&app, false);
    assert(app.model.overflow && app.produced == app.consumed && !hw.decoded);
    edge(&app, true, 700);
    drain(&app, false);
    assert(!app.model.overflow && app.model.nwave == 1 && hw.decoded == 1);
    drain(&app, true);
    assert(!app.decoding);
    infrared_free_decoder(app.decoder);
    assert(bin_frequency(0) == 314400000u && bin_frequency(Bins - 1) == 868950000u);
    for(unsigned i = 0; i < Bands; ++i)
        assert(bin_frequency(5 * i + 2) == centers[i]);
    for(int cycle = 0; cycle < 30; ++cycle) {
        for(scenario = 0; scenario < Cases; ++scenario) {
            memset(&hw, 0, sizeof(hw));
            hw.now = UINT32_MAX - 37;
            hw.busy = scenario == Busy;
            hw.invalid = scenario == BadBand;
            hw.fail_sync = scenario == FailedSave || scenario == DexSave;
            assert(phantom_zero_app(NULL) == 0);
            assert(!hw.ir && !hw.edge && !hw.ir_ctx && !hw.rx && !hw.powered);
            assert(!hw.decoder && !hw.refs[2]);
            assert(!hw.attached && !hw.locked && !hw.open && !hw.refs[0] && !hw.refs[1]);
            assert(hw.frames);
            if(scenario == FullQueue) assert(hw.overflow == 9 && hw.queue.count == 11);
            if(scenario == DemoLoop || scenario == MenuExit)
                assert(!hw.closes && !hw.starts);
            else
                assert(hw.closes == 6 + hw.writes);
        }
    }
    printf("PASS  %d simulated app launches and exits\n", 30 * Cases);
}
