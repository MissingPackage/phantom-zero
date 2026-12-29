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
            if(scenario == DemoLoop) send(InputKeyDown, InputTypeShort);
            send(InputKeyOk, InputTypeShort);
        }
    } else if(!q->count && p->tick >= 96) {
        if(!hw.invalid && !p->demo) {
            assert(a->radio && hw.last_hz == centers[p->next]);
            assert(p->band[0].floor == -88 && p->band[2].floor == -88);
        }
        assert(p->ir_busy == hw.busy && p->rf_error == hw.invalid);
        if(!hw.busy && !p->demo) assert(p->ir_bursts == 1);
        assert(p->elapsed_ms == 8640);
        if(scenario == PauseExit && !p->paused)
            send(InputKeyOk, InputTypeShort);
        else if(scenario == DexSave && p->page != Dex) {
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

int main(void) {
    for(int cycle = 0; cycle < 30; ++cycle) {
        for(scenario = 0; scenario < Cases; ++scenario) {
            memset(&hw, 0, sizeof(hw));
            hw.now = UINT32_MAX - 37;
            hw.busy = scenario == Busy;
            hw.invalid = scenario == BadBand;
            hw.fail_sync = scenario == FailedSave || scenario == DexSave;
            assert(phantom_zero_app(NULL) == 0);
            assert(!hw.ir && !hw.edge && !hw.ir_ctx && !hw.rx && !hw.powered);
            assert(!hw.attached && !hw.locked && !hw.open && !hw.refs[0] && !hw.refs[1]);
            assert(hw.frames);
            if(scenario == FullQueue) assert(hw.overflow == 9 && hw.queue.count == 11);
            if(scenario == DemoLoop || scenario == MenuExit)
                assert(!hw.closes && !hw.starts);
            else
                assert(hw.closes == (scenario == FailedSave || scenario == DexSave ? 6u : 4u));
        }
    }
    printf("PASS  %d simulated app launches and exits\n", 30 * Cases);
}
