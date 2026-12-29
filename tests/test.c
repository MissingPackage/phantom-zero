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
        Phantom leaving = p;
        assert(phantom_key(&leaving, Back) == StopLive && leaving.menu);
        assert(phantom_key(&leaving, Back) == Quit);
        phantom_render(&p, f);
        if(i == Memory) {
            assert(phantom_key(&p, Ok) == SaveProfile);
            phantom_key(&p, HoldOk);
            assert(!phantom_ready(&p) && phantom_key(&p, Ok) == NoAction);
        } else {
            phantom_key(&p, Ok);
            Phantom paused = p;
            phantom_tick(&p, -38, 6);
            assert(!memcmp(&paused, &p, sizeof(p)) && phantom_key(&paused, Back) == StopLive);
            phantom_key(&p, Ok);
        }
        phantom_key(&p, Right);
    }
    assert(p.page == Watch);
    phantom_init(&p);
    phantom_key(&p, Right);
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

static void comparison(void) {
    Phantom p = calibrated();
    int delta;
    for(int i = 0; i < Window; ++i) {
        assert(!phantom_change(&p.band[0], &delta));
        sweep(&p, i < 7 ? -40 : -102);
    }
    assert(phantom_change(&p.band[0], &delta) && delta == 0);
    for(int i = 0; i < 8; ++i)
        sweep(&p, -83);
    assert(phantom_change(&p.band[0], &delta) && delta == 19);
    sweep(&p, -126);
    assert(p.band[0].missing && !phantom_change(&p.band[0], &delta));
    assert(phantom_change(&p.band[1], &delta) && !delta);
    for(int i = 0; i < Window; ++i)
        sweep(&p, -112);
    assert(!p.band[0].missing && phantom_change(&p.band[0], &delta) && delta == -10);
}

static void timeline(void) {
    Phantom p = calibrated();
    p.elapsed_ms = UINT32_MAX - 10;
    phantom_visit(&p, -90, 6, 9);
    assert(p.high[Columns - 1] == 9 && p.valid[Columns - 1] == 9 && p.nevents == 2);
    phantom_visit(&p, 1, 0, 81);
    phantom_visit(&p, -88, 0, 15);
    assert(p.valid[Columns - 1] == 13 && p.high[Columns - 1] == 9);
    assert(p.elapsed_ms - p.events[0].at_ms == 96);
    p.ir_busy = true;
    sweep(&p, -103);
    assert(p.high[Columns - 2] == 9 && p.valid[Columns - 1] == 7 && p.high[Columns - 1] == 0);
    for(int i = 1; i < Columns; ++i)
        sweep(&p, -103);
    for(int i = 0; i < Columns; ++i)
        assert(!p.high[i] && p.valid[i] == 7);
    p.page = Memory;
    phantom_key(&p, HoldOk);
    assert(!p.nevents && !p.elapsed_ms && !p.valid[Columns - 1] && p.ir_busy);
}

static void dex(void) {
    Phantom p = calibrated();
    p.page = Dex;
    assert(!p.discoveries && phantom_key(&p, HoldOk) == NoAction);
    phantom_key(&p, Up);
    assert(p.lane == Bands);
    phantom_key(&p, Right);
    assert(p.page == Rhythm && p.lane == Bands);
    phantom_key(&p, Down);
    assert(!p.lane);
    p.elapsed_ms = UINT32_MAX - 1100;
    for(int i = 0; i < 4; ++i) {
        sweep(&p, -80);
        sweep(&p, -102);
        sweep(&p, -102);
        sweep(&p, -102);
        if(i < 3) assert(p.discoveries == Seen);
    }
    assert(p.discoveries == (Seen | Regular));
    assert(phantom_period(&p.patterns[0]) == 1080);
    phantom_key(&p, Ok);
    assert(phantom_period(&p.patterns[0]) == 1080);
    phantom_key(&p, Ok);
    assert(!p.patterns[0].onsets);
    sweep(&p, -75);
    sweep(&p, -75);
    sweep(&p, -126);
    sweep(&p, -75);
    assert(!(p.discoveries & Streak));
    sweep(&p, -75);
    sweep(&p, -75);
    assert(p.discoveries == 7);
    for(int i = 0; i < 4; ++i) {
        for(int j = 0; j < 12; ++j)
            phantom_tick(&p, -102, j < 3 ? 6 : 0);
    }
    assert(phantom_period(&p.patterns[Bands]) == 1080);
    assert(p.discoveries == (7 | (7 << 9)));
    phantom_visit(&p, -102, 0, GapLimit + 1);
    assert(!p.patterns[Bands].onsets);
    Pattern r = {.onsets = 4, .gap = {1800, 2000, 2200}};
    assert(phantom_period(&r) == 2000);
    r.gap[2]++;
    assert(phantom_period(&r) == 0);
    r = (Pattern){.onsets = 4, .gap = {900, 900, 900}};
    assert(phantom_period(&r) == 0);
    p.page = Memory;
    phantom_key(&p, HoldOk);
    assert(!p.nevents && p.discoveries == (7 | (7 << 9)));
    p.page = Dex;
    assert(phantom_key(&p, HoldOk) == SaveDex);
    uint8_t old[Record], fresh[Record];
    assert(phantom_pack_dex(&p, UINT32_MAX, old));
    p.discoveries |= Seen << 3;
    assert(phantom_pack_dex(&p, 0, fresh));
    Phantom q;
    phantom_init(&q);
    uint32_t seq = 0;
    assert(!phantom_unpack(&q, &seq, old));
    assert(phantom_unpack_dex(&q, &seq, old));
    for(unsigned i = 0; i < 8 * Record; ++i) {
        fresh[i / 8] ^= 1u << (i % 8);
        assert(!phantom_unpack_dex(&q, &seq, fresh));
        fresh[i / 8] ^= 1u << (i % 8);
    }
    assert(phantom_unpack_dex(&q, &seq, fresh));
    assert(!phantom_unpack_dex(&q, &seq, old));
    assert(seq == 0 && q.discoveries == p.discoveries && !phantom_ready(&q));
    q.demo = true;
    assert(!phantom_pack_dex(&q, 1, old) && !phantom_unpack_dex(&q, &seq, fresh));
}

static void places(void) {
    Phantom p = calibrated();
    phantom_tick(&p, -45, 0); // Start a capture in the middle of a sweep.
    phantom_key(&p, Left);
    phantom_key(&p, Left);
    assert(p.page == Places && phantom_key(&p, Up) == StartCapture);
    for(int i = 0; i < Bands * Window - 1; ++i)
        phantom_tick(&p, -35, 0);
    assert(!p.captured && p.progress == 44);
    phantom_tick(&p, -126, 0);
    assert(!p.progress && !p.captured && p.capture == 1);
    for(int i = 0; i < Bands * Window; ++i)
        phantom_tick(&p, i < 7 * Bands ? -50 : -100 + p.next, 0);
    assert(p.captured == 1 && !p.capture);
    assert(phantom_key(&p, Down) == StartCapture);
    for(int i = 0; i < Bands * Window; ++i)
        phantom_tick(&p, -102 + 7 * p.next, 0);
    assert(p.captured == 3 && !p.capture);
    for(int i = 0; i < Bands; ++i) {
        assert(p.places[0][i] == -100 + i);
        assert(p.places[1][i] == -102 + 7 * i);
    }
    assert(p.band[0].floor == -102 && p.band[1].floor == -94 && p.band[2].floor == -87);
    phantom_key(&p, Up);
    phantom_tick(&p, -65, 0);
    phantom_key(&p, Ok);
    assert(!p.capture && !p.progress && !p.paused && p.places[0][0] == -100);
    phantom_key(&p, Ok);
    assert(phantom_key(&p, Down) == NoAction && !p.capture);
    phantom_key(&p, Ok);
    phantom_key(&p, Down);
    phantom_key(&p, Left);
    assert(!p.capture && p.captured == 3 && p.places[1][0] == -102);
}

static void place_storage(void) {
    Phantom p = calibrated(), q;
    p.page = Places;
    uint8_t one[Record], both[Record];
    uint32_t seq = 0;
    assert(!phantom_pack_places(&p, 1, one));
    p.captured = 2;
    p.places[1][0] = -125;
    p.places[1][1] = -1;
    p.places[1][2] = 0;
    assert(phantom_key(&p, HoldOk) == SavePlaces);
    assert(phantom_pack_places(&p, UINT32_MAX, one));
    assert(phantom_key(&p, Up) == StartCapture);
    assert(!phantom_pack_places(&p, 0, both));
    for(unsigned i = 0; i < Window; ++i)
        sweep(&p, -91);
    assert(phantom_pack_places(&p, 0, both));
    phantom_init(&q);
    assert(!phantom_unpack(&q, &seq, one) && !phantom_unpack_dex(&q, &seq, one));
    assert(phantom_unpack_places(&q, &seq, one));
    assert(q.captured == 2 && !memcmp(q.places[1], p.places[1], Bands));
    for(unsigned i = 0; i < 8 * Record; ++i) {
        both[i / 8] ^= 1u << (i % 8);
        assert(!phantom_unpack_places(&q, &seq, both));
        assert(q.captured == 2 && seq == UINT32_MAX);
        both[i / 8] ^= 1u << (i % 8);
    }
    assert(phantom_unpack_places(&q, &seq, both) && !seq);
    assert(!phantom_unpack_places(&q, &seq, one));
    assert(q.captured == 3 && !memcmp(q.places, p.places, sizeof(p.places)));
    assert(!phantom_ready(&q) && q.disk == Unsaved && q.dex_disk == Unsaved);
    q.menu = false;
    q.page = Memory;
    phantom_key(&q, HoldOk);
    assert(q.captured == 3 && q.places_disk == Loaded && q.places[0][0] == -91);
    q.page = Places;
    assert(phantom_key(&q, HoldOk) == NoAction);
    q.demo = true;
    assert(!phantom_pack_places(&q, 0, one) && !phantom_unpack_places(&q, &seq, one));
}

static void displays(void) {
    Phantom p = calibrated();
    p.page = Waterfall;
    int bins[Bins] = {-126, -125, -96, -95, -81, -80, 0, 1, -100, -90, -110, -90, -80, -70, -68};
    uint32_t tick = p.tick;
    for(int i = 0; i < Bins; ++i)
        phantom_waterfall(&p, bins[i]);
    assert(p.rows == 1 && p.peak_row == 0 && p.tick == tick && !p.triggers);
    assert((p.waterfall[0] & 0xFFFFu) == 0x3E94u);
    phantom_key(&p, Ok);
    phantom_waterfall(&p, -100);
    assert(!p.bin);
    phantom_key(&p, Ok);
    for(unsigned i = 0; i < Rows * Bins; ++i)
        phantom_waterfall(&p, -120);
    assert(p.rows == Rows && p.waterfall[Rows - 1] == 0x15555555u);
    assert(p.band[0].floor == -102 && p.peak_row == -120);
    phantom_key(&p, Left);
    assert(p.page == Wave && !p.bin);
    phantom_pulse(&p, false, 12000);
    phantom_pulse(&p, true, 0);
    assert(!p.nwave);
    phantom_pulse(&p, true, 9000);
    phantom_pulse(&p, false, 4500);
    assert(p.wave[0] == (0x8000 | 9000) && p.wave[1] == 4500);
    for(int i = 0; i < 1000; ++i)
        phantom_pulse(&p, i & 1, UINT32_MAX);
    assert(p.wave[2] == 32767 && p.nwave == Pulses && p.clipped);
    phantom_protocol(&p, "Samsung32");
    assert(!strcmp(p.protocol, "SAMSUNG32"));
    uint8_t f[Frame];
    for(int i = 0; i < 3; ++i) {
        assert(p.zoom == i);
        phantom_render(&p, f);
        phantom_key(&p, Up);
    }
    p.page = Alerts;
    assert(!p.alerts && phantom_key(&p, HoldOk) == NoAction);
    phantom_key(&p, Up);
    assert(p.alerts == 3 && phantom_key(&p, HoldOk) == TestAlert);
    p.demo = true;
    assert(phantom_key(&p, HoldOk) == NoAction);
}

static bool packet(WeatherDecoder* d, Discovery* out, uint64_t bits, int count,
                   unsigned unit, unsigned sync) {
    weather_feed(d, false, sync, out);
    for(int i = count - 1; i >= 0; --i) {
        weather_feed(d, true, i % 2 ? 470 : 560, out);
        unsigned gap = unit * (1 + ((bits >> i) & 1));
        weather_feed(d, false, gap + (i % 3) * 70, out);
    }
    weather_feed(d, true, 500, out);
    return weather_feed(d, false, sync, out);
}

static void sensors(void) {
    WeatherDecoder w = {0};
    Discovery out = {0};
    uint64_t tx = (9ull << 33) | (234u << 9) | (48u << 1);
    assert(!packet(&w, &out, tx, 37, 2000, 9000));
    assert(packet(&w, &out, tx, 37, 2000, 9000));
    assert(!strcmp(out.name, "THERMOPRO TX4") && out.tenths == 234 && out.humidity == 48);
    w = (WeatherDecoder){0};
    uint64_t nexus = (12ull << 28) | ((4096 - 72) << 12) | 0xf00 | 67;
    assert(!packet(&w, &out, nexus, 36, 1000, 4000));
    assert(packet(&w, &out, nexus, 36, 1000, 4000));
    assert(!strcmp(out.name, "NEXUS TH") && out.tenths == -72 && out.humidity == 67);
    w = (WeatherDecoder){0};
    uint64_t acu = (12ull << 32) | (155u << 16) | (67u << 8) | (12 + 155 + 67);
    assert(!packet(&w, &out, acu ^ 1, 40, 1000, 8500));
    assert(packet(&w, &out, acu, 40, 1000, 8500));
    assert(!strcmp(out.name, "ACURITE 609TXC") && out.tenths == 155 && out.humidity == 67);
    assert(!packet(&w, &out, 0, 40, 1000, 8500));
    assert(!packet(&w, &out, tx, 31, 2000, 9000));
    assert(!packet(&w, &out, tx, 37, 2000, 9000));
    assert(!packet(&w, &out, tx | (1u << 9), 37, 2000, 9000));
    uint32_t noise = 19;
    for(int i = 0; i < 1000000; ++i) {
        noise = noise * 1664525u + 1013904223u;
        assert(!weather_feed(&w, i & 1, (noise >> 16) % 11500, &out));
    }
}

static void launcher(void) {
    Phantom p;
    uint8_t f[Frame];
    phantom_init(&p);
    phantom_key(&p, Down);
    phantom_key(&p, Ok);
    assert(p.menu && p.panel == Identify);
    for(int i = 0; i < Readers; ++i) {
        assert(p.reader == i && phantom_key(&p, Ok) == IdentifyOn);
        phantom_key(&p, Down);
        assert(p.reader == i && p.state == Listening);
        phantom_render(&p, f);
        assert(phantom_key(&p, Ok) == IdentifyOff);
        phantom_key(&p, Down);
    }
    phantom_key(&p, Ok);
    assert(phantom_key(&p, Back) == IdentifyOff && p.panel == Home);
    phantom_key(&p, Right);
    phantom_key(&p, Ok);
    phantom_key(&p, Down);
    assert(phantom_key(&p, Ok) == NoAction);
    for(int i = 0; i < 20; ++i) phantom_idle(&p);
    assert(p.state == Found && !strcmp(p.result.name, "ISO14443-3A"));
    phantom_key(&p, Back);
    phantom_key(&p, Down);
    phantom_key(&p, Down);
    phantom_key(&p, Ok);
    assert(p.panel == Tools);
    phantom_key(&p, Left);
    assert(p.tool == Waterfall);
    phantom_key(&p, Ok);
    assert(!p.menu && p.demo && p.page == Waterfall);
    phantom_key(&p, Back);
    assert(p.menu && p.panel == Tools);
    phantom_key(&p, Back);
    assert(phantom_key(&p, Back) == Quit);
}

static void soak(void) {
    Phantom p = calibrated();
    uint8_t f[Frame];
    uint32_t rng = 37;
    for(int i = 0; i < 1000000; ++i) {
        rng = rng * 1664525u + 1013904223u;
        int dbm = (int)(rng >> 24) - 168;
        phantom_visit(&p, dbm, (rng >> 17) & 7, 90 + (rng & 3));
        if(i % 211 == 0) {
            phantom_key(&p, (Key)((rng >> 8) % 4));
            phantom_render(&p, f);
        }
        assert(p.next < Bands && p.nevents <= Events && p.offset <= Events - 3);
        assert(!(p.high[Columns - 1] & ~p.valid[Columns - 1]));
        assert(p.band[p.next].recent <= Window && p.band[p.next].used <= Trace);
    }
    assert(p.band[0].floor == -102 && p.band[1].floor == -94 && p.band[2].floor == -87);
    assert(p.nevents == Events && p.triggers > Events);
}

int main(void) {
    launcher();
    sensors();
    displays();
    place_storage();
    places();
    dex();
    comparison();
    timeline();
    soak();
    detection();
    storage();
    navigation();
    printf(
        "PASS  detection, persistence, controls, dex, rhythm, places, waterfall, IR, 1M visits (%zu B model)\n",
        sizeof(Phantom));
}
