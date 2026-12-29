#include "phantom.h"
#include <assert.h>
#include <stdio.h>
#include <string.h>

static void sweep(Phantom* p, int a) {
    phantom_tick(p, a, 0);
    phantom_tick(p, -94, 0);
    phantom_tick(p, -87, 0);
}

static Phantom calibrated(void) {
    Phantom p;
    phantom_init(&p);
    assert(phantom_key(&p, Back) == Quit);
    assert(phantom_key(&p, Ok) == StartLive);
    for(int i = 0; i < Learn; ++i) {
        assert(!phantom_ready(&p));
        sweep(&p, i < 15 ? -53 : -102);
    }
    assert(phantom_ready(&p));
    assert(p.band[0].floor == -102 && p.band[1].floor == -94 && p.band[2].floor == -87);
    assert(!p.triggers);
    return p;
}

static void detection(void) {
    Phantom p = calibrated();
    sweep(&p, -91);
    assert(!p.triggers);
    for(int i = 0; i < 50; ++i)
        sweep(&p, -90);
    assert(p.triggers == 1 && p.events[0].rise == 12 && p.band[0].hits == 50);
    sweep(&p, -96);
    sweep(&p, -92);
    sweep(&p, -70);
    assert(p.triggers == 1);
    sweep(&p, -96);
    sweep(&p, -96);
    sweep(&p, -70);
    assert(p.triggers == 2 && p.band[0].floor == -102);
    uint32_t visits = p.band[0].visits;
    sweep(&p, -126);
    sweep(&p, 1);
    assert(p.band[0].visits == visits);
    for(int i = 0; i < 40; ++i) {
        phantom_tick(&p, -100, 6);
        phantom_tick(&p, -100, 200);
        phantom_tick(&p, -100, 1);
        phantom_tick(&p, -100, 0);
    }
    assert(p.ir_bursts == 40 && p.nevents == Events);
    assert(p.events[0].source == Bands && p.events[0].tick > p.events[1].tick);
    p.ir_busy = true;
    phantom_tick(&p, -100, 6);
    assert(p.ir_bursts == 40);
}

static void storage(void) {
    Phantom p = calibrated(), q;
    uint8_t newer[Record], older[Record];
    uint32_t seq = 0;
    assert(phantom_pack(&p, 27, older));
    p.band[1].floor = -81;
    assert(phantom_pack(&p, 28, newer));
    phantom_init(&q);
    assert(!phantom_pack(&q, 1, newer));
    assert(phantom_unpack(&q, &seq, older));
    for(unsigned i = 0; i < Record * 8; ++i) {
        newer[i / 8] ^= 1u << (i % 8);
        assert(!phantom_unpack(&q, &seq, newer));
        assert(q.band[1].floor == -94 && seq == 27);
        newer[i / 8] ^= 1u << (i % 8);
    }
    assert(phantom_unpack(&q, &seq, newer));
    assert(!phantom_unpack(&q, &seq, older));
    assert(q.band[1].floor == -81 && seq == 28);
    q.demo = true;
    assert(!phantom_pack(&q, 2, newer) && !phantom_unpack(&q, &seq, older));
}

static void navigation(void) {
    Phantom p = calibrated();
    uint8_t f[Frame];
    for(int i = 0; i < Pages; ++i) {
        assert((int)p.page == i);
        assert(phantom_key(&p, Back) == Quit);
        phantom_render(&p, f);
        if(i == Memory) {
            assert(phantom_key(&p, Ok) == SaveProfile);
            phantom_key(&p, HoldOk);
            assert(!phantom_ready(&p) && phantom_key(&p, Ok) == NoAction);
        } else {
            phantom_key(&p, Ok);
            Phantom paused = p;
            phantom_tick(&p, -38, 6);
            assert(!memcmp(&paused, &p, sizeof(p)) && phantom_key(&p, Back) == Quit);
            phantom_key(&p, Ok);
        }
        phantom_key(&p, Right);
    }
    assert(p.page == Watch);
    phantom_init(&p);
    phantom_key(&p, Down);
    assert(phantom_key(&p, Ok) == NoAction && p.demo);
    for(int i = 0; i < 3000; ++i) {
        phantom_demo(&p);
        if(i % 41 == 0) phantom_key(&p, Right);
        if(i % 3 == 0) phantom_key(&p, Down);
        phantom_render(&p, f);
        assert(p.offset <= Events - 3 && p.selected < Bands);
    }
    assert(p.ir_bursts && p.triggers > p.ir_bursts);
}

int main(void) {
    detection();
    storage();
    navigation();
    printf("PASS  detection, persistence, navigation, demo (%zu B model)\n", sizeof(Phantom));
}
