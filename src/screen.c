#include "phantom.h"
#include <stdio.h>
#include <string.h>

// Five columns, least significant bit at the top. One framebuffer on all targets.
static const uint8_t font[][5] = {
    {62, 81, 73, 69, 62},  {0, 66, 127, 64, 0},   {98, 81, 73, 73, 70},  {34, 65, 73, 73, 54},
    {24, 20, 18, 127, 16}, {39, 69, 69, 69, 57},  {60, 74, 73, 73, 48},  {1, 113, 9, 5, 3},
    {54, 73, 73, 73, 54},  {6, 73, 73, 41, 30},   {126, 9, 9, 9, 126},   {127, 73, 73, 73, 54},
    {62, 65, 65, 65, 34},  {127, 65, 65, 34, 28}, {127, 73, 73, 73, 65}, {127, 9, 9, 9, 1},
    {62, 65, 73, 73, 122}, {127, 8, 8, 8, 127},   {0, 65, 127, 65, 0},   {32, 64, 65, 63, 1},
    {127, 8, 20, 34, 65},  {127, 64, 64, 64, 64}, {127, 2, 12, 2, 127},  {127, 4, 8, 16, 127},
    {62, 65, 65, 65, 62},  {127, 9, 9, 9, 6},     {62, 65, 81, 33, 94},  {127, 9, 25, 41, 70},
    {38, 73, 73, 73, 50},  {1, 1, 127, 1, 1},     {63, 64, 64, 64, 63},  {31, 32, 64, 32, 31},
    {63, 64, 56, 64, 63},  {99, 20, 8, 20, 99},   {3, 4, 120, 4, 3},     {97, 81, 73, 69, 67},
    {8, 8, 8, 8, 8},       {8, 8, 62, 8, 8},      {64, 32, 16, 8, 4},    {0, 96, 96, 0, 0},
    {8, 20, 34, 65, 0},    {0, 65, 34, 20, 8},    {99, 19, 8, 100, 99},  {0, 54, 54, 0, 0}};
static const char symbols[] = "0123456789ABCDEFGHIJKLMNOPQRSTUVWXYZ-+/.<>%:";
static const char* const mhz[] = {"315.00", "433.92", "868.35"};
static const char* const names[] = {"SCAN", "GHOST", "TIMELINE", "COMPARE", "SIGNAL DEX",
                                    "RHYTHM", "SCOPE", "DNA", "IR PULSE", "IR WAVE", "WATERFALL",
                                    "ALERTS", "HISTORY", "PLACES", "MEMORY"};
static const char* const lanes[] = {"315", "433", "868", "IR"};

static void box(uint8_t* f, int x, int y, int w, int h) {
    for(int j = y; j < y + h && j < 64; ++j)
        for(int i = x; i < x + w && i < 128; ++i)
            if(i >= 0 && j >= 0) f[j * 16 + i / 8] ^= 1u << (i % 8);
}

static void label(uint8_t* f, int x, int y, const char* s) {
    for(; *s; ++s, x += 6) {
        const char* glyph = strchr(symbols, *s);
        if(!glyph) continue;
        for(int i = 0; i < 5; ++i)
            for(int j = 0; j < 7; ++j)
                if(font[glyph - symbols][i] & (1 << j)) box(f, x + i, y + j, 1, 1);
    }
}

static void ghost(uint8_t* f, int x, int y, int scale, bool awake) {
    static const uint16_t sprite[] = {0x07e0, 0x1ff8, 0x3ffc, 0x7ffe, 0x7ffe, 0xffff,
                                      0xffff, 0xffff, 0xffff, 0xffff, 0xffff, 0xffff,
                                      0xffff, 0xf3cf, 0xe187, 0xc003};
    for(int j = 0; j < 16; ++j)
        for(int i = 0; i < 16; ++i)
            if(sprite[j] & (1 << i)) box(f, x + i * scale, y + j * scale, scale, scale);
    for(int i = 3; i <= 10; i += 7)
        box(f, x + i * scale, y + 6 * scale, 3 * scale, (awake ? 4 : 1) * scale);
}

static void age(char* out, size_t size, uint32_t ms) {
    unsigned long seconds = ms / 1000;
    if(seconds < 60)
        snprintf(out, size, "%luS", seconds);
    else if(seconds < 3600)
        snprintf(out, size, "%luM", seconds / 60);
    else
        snprintf(out, size, "%luH", seconds / 3600);
}

static void scene(const Phantom* p, uint8_t* f) {
    bool active = p->ir_active && !p->ir_busy;
    bool missing = false;
    int strongest = -1;
    for(int i = 0; i < Bands; ++i) {
        const Band* b = &p->band[i];
        if(b->missing || !b->used)
            missing = true;
        else if(b->active) {
            active = true;
            if(strongest < 0 ||
               b->last - b->floor > p->band[strongest].last - p->band[strongest].floor)
                strongest = i;
        }
    }
    const Event* e = &p->events[0];
    uint32_t elapsed = p->elapsed_ms - e->at_ms;
    bool recent = p->nevents && elapsed < 1800;
    int bob = (int)(p->tick / 4 % 6);
    if(bob > 3) bob = 6 - bob;
    ghost(f, 7, 15 + bob, 2, active || recent);
    if(active || recent) {
        for(int i = 0; i < 3; ++i) {
            box(f, 41 + i, 19 - i, 1, 1);
            box(f, 3 - i, 19 - i, 1, 1);
        }
        box(f, 41, 25, 4, 1);
        box(f, 1, 25, 4, 1);
    }
    char s[32];
    const char* status = active                  ? "ACTIVE"
                         : recent                ? "RECENT"
                         : p->rf_error           ? "RF OFF"
                         : !phantom_ready(p)     ? "LEARNING"
                         : missing || p->ir_busy ? "PARTIAL"
                                                 : "QUIET";
    label(f, 51, 15, status);
    if(active || recent) box(f, 48, 13, 78, 11);
    if(active && strongest >= 0) {
        const Band* b = &p->band[strongest];
        label(f, 51, 29, mhz[strongest]);
        snprintf(s, sizeof(s), "%+d DB%s", b->last - b->floor, p->ir_active ? " +IR" : "");
    } else if(active) {
        label(f, 51, 29, "INFRARED");
        snprintf(s, sizeof(s), "IR BURST");
    } else if(p->nevents) {
        label(f, 51, 29, e->source == Bands ? "LAST IR" : mhz[e->source]);
        char when[12];
        age(when, sizeof(when), elapsed);
        snprintf(s, sizeof(s), "%s AGO", when);
    } else {
        label(f, 51, 29, "NO EVENTS");
        snprintf(s, sizeof(s), "%s", p->ir_busy ? "IR OFF" : "IR READY");
    }
    label(f, 51, 41, s);
}

static void timeline(const Phantom* p, uint8_t* f) {
    for(int i = 0; i <= Bands; ++i) {
        int y = 13 + i * 10;
        label(f, 2, y, lanes[i]);
        box(f, 24, y, 1, 7);
        for(int j = 0; j < Columns; ++j) {
            int x = 28 + j * 2;
            if(p->high[j] & (1u << i))
                box(f, x, y, 2, 7);
            else if(p->valid[j] & (1u << i))
                box(f, x, y + 3, 1, 1);
        }
    }
    box(f, 126, 13, 1, 37);
}

static void dex(const Phantom* p, uint8_t* f, char* footer, size_t size) {
    static const char* const rows[] = {"SEEN", "RUN", "BEAT"};
    unsigned total = 0;
    for(int row = 0; row < 3; ++row)
        label(f, 2, 23 + row * 10, rows[row]);
    for(int i = 0; i < Sources; ++i) {
        int x = 33 + i * 24;
        label(f, x, 13, lanes[i]);
        if(i == p->lane) box(f, x - 2, 12, 21, 9);
        for(int j = 0; j < 3; ++j) {
            int y = 23 + j * 10;
            bool earned = p->discoveries & (1u << (3 * i + j));
            if(earned) ++total;
            box(f, x + 3, y, 11, 7);
            if(!earned) box(f, x + 4, y + 1, 9, 5);
        }
    }
    const char* hint = p->demo                       ? "DEMO ONLY"
                       : p->dex_disk == SaveFailed  ? "HOLD OK RETRY"
                       : p->dex_disk == Saved       ? "SAVED"
                       : p->dex_disk == Loaded      ? "RESTORED"
                       : total                      ? "HOLD OK SAVE"
                                                    : "UP/DOWN LANE";
    snprintf(footer, size, "%u/12  %s", total, hint);
}

static void rhythm(const Phantom* p, uint8_t* f) {
    const Pattern* r = &p->patterns[p->lane];
    char s[24];
    label(f, 2, 14, p->lane == Bands ? "IR" : mhz[p->lane]);
    bool off = p->lane == Bands ? p->ir_busy : p->rf_error;
    uint16_t period = phantom_period(r);
    if(off)
        snprintf(s, sizeof(s), "UNAVAILABLE");
    else if(r->onsets < 4)
        snprintf(s, sizeof(s), "%u/4 ONSETS", (unsigned)r->onsets);
    else if(period)
        snprintf(s, sizeof(s), "MEAN %u MS", (unsigned)period);
    else
        snprintf(s, sizeof(s), "IRREGULAR");
    label(f, 48, 14, s);
    if(period) box(f, 46, 12, 81, 11);
    unsigned max = 1;
    for(int i = 0; i < 3; ++i)
        if(r->gap[i] > max) max = r->gap[i];
    for(int i = 0; i < 3; ++i) {
        int y = 25 + i * 9;
        label(f, 2, y, i == 0 ? "1" : i == 1 ? "2" : "3");
        if(r->onsets > 3 - i) {
            unsigned ms = r->gap[i];
            box(f, 13, y + 1, 1 + 60 * ms / max, 5);
            snprintf(s, sizeof(s), "%5u MS", ms);
            label(f, 78, y, s);
        } else {
            label(f, 78, y, "   -- MS");
        }
    }
}

static void places(const Phantom* p, uint8_t* f) {
    char s[12];
    label(f, 2, 13, "MHZ");
    label(f, 39, 13, "A");
    label(f, 72, 13, "B");
    label(f, 99, 13, "B-A");
    for(int i = 0; i < Bands; ++i) {
        int y = 23 + 10 * i;
        label(f, 2, y, lanes[i]);
        for(int j = 0; j < 2; ++j) {
            if(p->captured & (1u << j))
                snprintf(s, sizeof(s), "%4d", p->places[j][i]);
            else
                snprintf(s, sizeof(s), "  --");
            label(f, 27 + 33 * j, y, s);
        }
        if(p->captured == 3) {
            int delta = p->places[1][i] - p->places[0][i];
            snprintf(s, sizeof(s), "%+4d", delta);
            label(f, 94, y, s);
            if(delta >= TriggerDb || delta <= -TriggerDb) box(f, 92, y - 1, 28, 9);
        } else {
            label(f, 106, y, "--");
        }
    }
}

static void compare(const Phantom* p, uint8_t* f) {
    char s[32];
    for(int i = 0; i < Bands; ++i) {
        const Band* b = &p->band[i];
        int y = 15 + i * 13, delta;
        label(f, 2, y, mhz[i]);
        if(phantom_change(b, &delta)) {
            int width = delta < -21 ? -21 : delta > 21 ? 21 : delta;
            box(f, 64, y, 1, 7);
            if(width) box(f, width < 0 ? 64 + width : 65, y + 1, width < 0 ? -width : width, 5);
            snprintf(s, sizeof(s), "%+4d", delta);
            label(f, 91, y, s);
            if(delta >= TriggerDb) box(f, 89, y - 2, 28, 11);
        } else {
            if(b->missing)
                snprintf(s, sizeof(s), "NO SAMPLE");
            else if(b->count < Learn)
                snprintf(s, sizeof(s), "LEARNING");
            else
                snprintf(s, sizeof(s), "WAIT %u/%u", (unsigned)b->recent, Window);
            label(f, 47, y, s);
        }
    }
}

static void watch(const Phantom* p, uint8_t* f) {
    char buf[22];
    for(int i = 0; i < Bands; ++i) {
        const Band* b = &p->band[i];
        int y = 13 + i * 10;
        if(i == p->selected) label(f, 0, y, ">");
        label(f, 7, y, lanes[i]);
        if(b->used && !b->missing)
            snprintf(buf, sizeof(buf), "%4d", b->last);
        else
            snprintf(buf, sizeof(buf), "  --");
        label(f, 100, y, buf);
        for(int j = 0; j < 24; ++j) {
            int h = j >= 24 - b->used ? (b->trace[Trace - 24 + j] + 110) / 6 : 0;
            if(h > 7) h = 7;
            if(h < 1) h = 1;
            box(f, 29 + 3 * j, y + 7 - h, 2, h);
        }
        if(b->active && !b->missing) box(f, 100, y - 1, 26, 9);
    }
    label(f, 7, 43, "IR");
    label(f, 29, 43, p->ir_busy ? "BUSY" : p->protocol[0] ? p->protocol :
                     p->ir_active ? "BURST" : "READY");
    if(p->ir_active) box(f, 4, 42, 21, 9);
    for(unsigned i = 0; i < 5; ++i)
        box(f, 111 + i * 3, 43, 2, (i == p->tick % 5) ? 7 : 2);
}

static void mast(uint8_t* f, const Phantom* p, const char* title) {
    label(f, 3, 2, title);
    label(f, 99, 2, p->demo ? "DEMO" : "LIVE");
    for(int i = 0; i < 4; ++i)
        box(f, 82 + 3 * i, 8 - 2 * i, 2, 1 + 2 * i);
    box(f, 0, 0, 128, 11);
}

static void home(const Phantom* p, uint8_t* f) {
    static const char* const items[] = {"SCAN", "IDENTIFY", "DEX", "LAB", "CONFIG"};
    mast(f, p, "PHANTOM 0.6");
    // Floating hood, cut-out visor, blinking eyes and a moving scan line.
    unsigned phase = (p->anim / 2) % 8;
    int y = 15 + (phase < 4 ? phase : 7 - phase);
    ghost(f, 11, y, 2, false);
    box(f, 15, y + 9, 24, 10);
    box(f, 17, y + 12, 6, 2);
    box(f, 31, y + 12, 6, 2);
    bool blink = p->anim % 38 < 36;
    box(f, 18, y + 12, 5, blink ? 4 : 1);
    box(f, 31, y + 12, 5, blink ? 4 : 1);
    for(int i = 0; i < 2; ++i) {
        box(f, 3 + i * 47, 15, 1, 6);
        box(f, 3 + i * 47, 45, 1, 6);
        box(f, 4 + i * 41, 15, 5, 1);
        box(f, 4 + i * 41, 50, 5, 1);
    }
    int line = 19 + p->anim % 28;
    box(f, 5, line, 5, 1);
    box(f, 44, line, 5, 1);
    label(f, 4, 55, p->started ? "BK EXIT" : "< MODE >");
    for(int i = 0; i < HomeCount; ++i) {
        int top = 14 + i * 10;
        label(f, 70, top, items[i]);
        if(i == p->home) {
            label(f, 60, top, ">");
            box(f, 56, top - 1, 71, 9);
        }
    }
}

static void tools(const Phantom* p, uint8_t* f) {
    char s[20];
    snprintf(s, sizeof(s), "LAB  %02u/%u", (unsigned)p->tool + 1, Pages);
    mast(f, p, s);
    for(int i = 0; i < 5; ++i) {
        int n = p->tool / 5 * 5 + i;
        int y = 14 + i * 10;
        snprintf(s, sizeof(s), "%02d / %s", n + 1, names[n]);
        label(f, 5, y, s);
        if(n == p->tool) {
            label(f, 111, y, ">");
            box(f, 2, y - 1, 117, 9);
        }
    }
    box(f, 123, 13 + 16 * (p->tool / 5), 3, 16);
}

static void identify(const Phantom* p, uint8_t* f) {
    static const char* const titles[] = {"SUB-GHZ", "NFC", "LF RFID"};
    static const char* const hints[] = {"WEATHER / 433.92 MHZ", "TAG / 13.56 MHZ", "TAG / 125 KHZ"};
    char s[26];
    mast(f, p, p->state == Found ? "DISCOVERY" : "IDENTIFY");
    if(p->state == Found) {
        if(p->reveal) {
            int cut = p->reveal * 3;
            ghost(f, 8, 21, 2, true);
            label(f, 47, 24, "MATCH FOUND");
            label(f, 47, 39, titles[p->reader]);
            for(int j = 0; j < 5; ++j)
                box(f, 48 + j * 12, 51, 9, j * 2 < 10 - p->reveal ? 4 : 1);
            box(f, 2, 14 + cut, 124, 1);
            return;
        }
        label(f, 4, 16, p->result.name);
        box(f, 2, 14, 124, 11);
        if(p->reader == Weather) {
            int t = p->result.tenths, mag = t < 0 ? -t : t;
            snprintf(s, sizeof(s), "%s%d.%d C", t < 0 ? "-" : "", mag / 10, mag % 10);
            label(f, 5, 30, s);
            if(p->result.humidity <= 100) {
                snprintf(s, sizeof(s), "RH %u%%", (unsigned)p->result.humidity);
                label(f, 78, 30, s);
            }
        } else {
            label(f, 5, 30, "PROTOCOL ONLY");
        }
        label(f, 5, 42, hints[p->reader]);
        label(f, 4, 55, "OK AGAIN  BACK HOME");
        return;
    }
    label(f, 3, 15, titles[p->reader]);
    label(f, 90, 15, p->reader == Weather ? "RX" : "ACTIVE");
    label(f, 3, 26, hints[p->reader]);
    if(p->state == Listening) {
        for(int x = 0; x < 30; ++x)
            box(f, 4 + x * 4, 40, 2, (x + 30 - p->anim % 30) % 30 < 5 ? 8 : 2);
        snprintf(s, sizeof(s), "OK STOP   %02u SEC", (unsigned)p->seconds);
        label(f, 3, 55, s);
    } else {
        const char* status = p->state == LowRam ? "LOW MEMORY" :
                             p->state == TimedOut ? "NO MATCH" :
                             p->state == Unavailable ? "UNAVAILABLE" :
                             p->reader == Weather ? "LISTEN ONLY" : "PRESENT YOUR TAG";
        label(f, 4, 40, status);
        box(f, 0, 53, 128, 1);
        label(f, 3, 56, "UP/DOWN     OK START");
    }
}

static void trace(uint8_t* f, const Phantom* p, bool ir) {
    const Band* b = &p->band[p->selected];
    char s[36];
    if(ir)
        snprintf(s, sizeof(s), "EDGE %lu RUN %lu", (unsigned long)p->edges,
                 (unsigned long)p->ir_bursts);
    else if(b->used && !b->missing)
        snprintf(s, sizeof(s), "%s MHZ %d DBM", mhz[p->selected], b->last);
    else
        snprintf(s, sizeof(s), "%s MHZ -- DBM", mhz[p->selected]);
    label(f, 3, 15, s);
    box(f, 3, 50, 121, 1);
    for(int i = 0; i < Trace; ++i) {
        if(!ir && i < Trace - b->used) continue;
        int n = ir ? p->ir_trace[i] : b->trace[i] - (b->count < Learn ? -110 : b->floor) + 2;
        if(n > 0) box(f, 4 + 2 * i, 50 - (n > 25 ? 25 : n), 1, n > 25 ? 25 : n);
    }
    if(!ir && b->count == Learn)
        for(int i = 0; i < 120; i += 4)
            box(f, 5 + i, 50 - TriggerDb - 2, 1, 1);
}

static void waveform(const Phantom* p, uint8_t* f) {
    if(p->ir_busy || p->overflow || !p->nwave) {
        label(f, 6, 28, p->ir_busy ? "IR RECEIVER BUSY" :
                        p->overflow ? "IR BUFFER FULL" : "WAITING FOR IR");
        return;
    }
    label(f, 3, 14, p->protocol[0] ? p->protocol : "UNKNOWN");
    char s[20];
    snprintf(s, sizeof(s), "%u%s EDGES", (unsigned)p->nwave, p->clipped ? "+" : "");
    label(f, 73, 14, s);
    // Display the demodulated envelope. Each dotted division is 20 pixels.
    unsigned scale = 500 >> p->zoom;
    for(int x = 3; x <= 123; x += 20)
        for(int y = 30; y <= 40; y += 3)
            box(f, x, y, 1, 1);
    unsigned elapsed = 0;
    for(int i = 0; i < p->nwave; ++i) {
        unsigned x = 3 + elapsed / scale;
        if(x >= 124) break;
        elapsed += p->wave[i] & 0x7fff;
        unsigned end = 3 + elapsed / scale;
        if(end == x) continue;
        if(end > 124) end = 124;
        box(f, x, p->wave[i] & 0x8000 ? 26 : 44, end - x, 1);
        if(i) box(f, x, 27, 1, 17);
    }
    box(f, 3, 49, 21, 1);
    label(f, 27, 46, p->zoom == 0 ? "10 MS" : p->zoom == 1 ? "5 MS" : "2.5 MS");
}

static void waterfall(const Phantom* p, uint8_t* f) {
    for(int i = 0; i < Bands; ++i) {
        label(f, 13 + 42 * i, 13, lanes[i]);
        box(f, 21 + 42 * i, 21, 1, 2);
    }
    if(!p->rows) {
        label(f, 29, 33, "SCANNING...");
        return;
    }
    for(int y = 0; y < p->rows; ++y) {
        for(int i = 0; i < Bins; ++i) {
            unsigned level = (p->waterfall[y] >> (2 * i)) & 3u;
            int x = 2 + i * 8 + (i / 5) * 2;
            if(level == 3)
                box(f, x, 24 + y, 8, 1);
            else if(level == 2)
                for(int j = y & 1; j < 8; j += 2)
                    box(f, x + j, 24 + y, 1, 1);
            else if(level == 1)
                box(f, x + (y * 3 + i) % 8, 24 + y, 1, 1);
        }
    }
}

void phantom_render(const Phantom* p, uint8_t f[Frame]) {
    char s[36];
    memset(f, 0, Frame);
    if(p->menu) {
        if(p->panel == Identify) identify(p, f);
        else if(p->panel == Tools) tools(p, f);
        else home(p, f);
        return;
    }
    label(f, 2, 2, names[p->page]);
    label(f, 67, 2, p->demo ? "DEMO" : "LIVE");
    label(f, 101, 2, p->paused ? "HOLD" : "<  >");
    box(f, 0, 0, 128, 11);
    const Band* b = &p->band[p->selected];
    const char* footer = p->paused ? "OK RESUME" : "OK PAUSE   BACK MENU";
    if(p->rf_error &&
       (p->page != Ghost && p->page != Timeline && p->page != Pulse && p->page != History &&
        p->page != Dex && p->page != Rhythm && p->page != Wave && p->page != Alerts)) {
        label(f, 5, 23, "RADIO UNAVAILABLE");
        label(f, 5, 36, "TRY IR PULSE");
    } else if(p->page == Watch) {
        watch(p, f);
        if(!p->paused) {
            if(!phantom_ready(p))
                snprintf(s, sizeof(s), "CAL %02u/31     OK HOLD", (unsigned)p->band[2].count);
            else
                snprintf(s, sizeof(s), "EVENTS %lu  OK HOLD", (unsigned long)p->triggers);
            footer = s;
        }
    } else if(p->page == Ghost) {
        scene(p, f);
    } else if(p->page == Timeline) {
        timeline(p, f);
        if(!p->paused) footer = "48 SWEEPS    OK HOLD";
    } else if(p->page == Compare) {
        compare(p, f);
        if(!p->paused) footer = "MEDIAN DB    OK HOLD";
    } else if(p->page == Dex) {
        dex(p, f, s, sizeof(s));
        footer = s;
    } else if(p->page == Rhythm) {
        rhythm(p, f);
        if(!p->paused) footer = "UP/DOWN LANE  OK HOLD";
    } else if(p->page == Places) {
        places(p, f);
        if(p->capture) {
            snprintf(s, sizeof(s), "%c %2u/%u  OK CANCEL", p->capture == 1 ? 'A' : 'B',
                     (unsigned)p->progress, Bands * Window);
            footer = s;
        } else if(!p->paused) {
            footer = p->places_disk == SaveFailed ? "FAILED  HOLD OK RETRY" :
                     p->places_disk == Saved ? "UP A  DOWN B   SAVED" :
                     p->places_disk == Loaded ? "UP A  DOWN B  LOADED" :
                     p->captured && !p->demo ? "UP/DN AB HOLD OK SAVE" :
                                              "UP A  DOWN B   DBM/DB";
        }
    } else if(p->page == Wave) {
        waveform(p, f);
        if(!p->paused) footer = "UP/DOWN ZOOM  OK HOLD";
    } else if(p->page == Waterfall) {
        waterfall(p, f);
        if(!p->paused && p->rows && p->peak_row >= -125) {
            snprintf(s, sizeof(s), "15 BINS  MAX %d DBM", p->peak_row);
            footer = s;
        }
    } else if(p->page == Alerts) {
        static const char* const modes[] = {"OFF", "LED", "VIBRATION", "LED + VIBRATION"};
        label(f, 5, 15, modes[p->alerts]);
        box(f, 2, 13, 124, 11);
        label(f, 4, 28, "315 BLUE   433 GREEN");
        label(f, 4, 40, "868 RED    IR PINK");
        if(!p->paused) footer = p->demo ? "DEMO  ALERTS MUTED" :
                               p->alerts ? "UP/DOWN HOLD OK TEST" : "UP/DOWN CHOOSE MODE";
    } else if(p->page == Scope || p->page == Pulse) {
        if(p->page == Pulse && p->ir_busy)
            label(f, 13, 30, "IR RECEIVER BUSY");
        else
            trace(f, p, p->page == Pulse);
        if(p->page == Scope && !p->paused) footer = "UP/DOWN BAND  OK HOLD";
    } else if(p->page == Dna) {
        snprintf(s, sizeof(s), "%s MHZ", mhz[p->selected]);
        label(f, 3, 14, s);
        if(b->missing)
            label(f, 3, 31, "NO SAMPLE");
        else if(b->count == Learn && b->used) {
            snprintf(s, sizeof(s), "BASE %d  PEAK %d", b->floor, b->peak);
            label(f, 3, 24, s);
            snprintf(s, sizeof(s), "RISE %+d DB", b->last - b->floor);
            label(f, 3, 34, s);
            snprintf(s, sizeof(s), "HIGH %lu/%lu", (unsigned long)b->hits,
                     (unsigned long)b->visits);
            label(f, 3, 44, s);
        } else {
            snprintf(s, sizeof(s), "SAMPLES %u/31", (unsigned)b->count);
            label(f, 3, 31, s);
        }
        if(!p->paused) footer = "UP/DOWN BAND  OK HOLD";
    } else if(p->page == History) {
        if(!p->nevents) label(f, 10, 28, "NO CHANGES YET");
        for(int i = 0; i < 3 && i + p->offset < p->nevents; ++i) {
            const Event* e = &p->events[i + p->offset];
            if(e->source == Bands)
                snprintf(s, sizeof(s), "IR BURST");
            else
                snprintf(s, sizeof(s), "%s +%d DB", mhz[e->source], e->rise);
            label(f, 3, 16 + i * 13, s);
            age(s, sizeof(s), p->elapsed_ms - e->at_ms);
            label(f, 127 - (int)strlen(s) * 6, 16 + i * 13, s);
        }
        if(!p->paused) footer = "UP/DOWN LOG  OK HOLD";
    } else {
        static const char* const state[] = {"RAM ONLY", "RESTORED", "SAVED", "SAVE FAILED"};
        label(f, 3, 15, p->demo ? "DEMO / RAM ONLY" : state[p->disk]);
        for(int i = 0; i < Bands; ++i) {
            if(p->band[i].count == Learn)
                snprintf(s, sizeof(s), "%d", p->band[i].floor);
            else
                snprintf(s, sizeof(s), "%u/31", (unsigned)p->band[i].count);
            label(f, 3 + 42 * i, 28, s);
        }
        label(f, 3, 42, "HOLD OK TO RELEARN");
        footer = p->demo            ? "DEMO  NO SD WRITES"
                 : phantom_ready(p) ? "OK SAVE    BACK MENU"
                                    : "LEARNING   BACK MENU";
        if(p->paused && !phantom_ready(p)) footer = "RESUME IN WATCH";
    }
    box(f, 0, 53, 128, 1);
    label(f, 2, 56, footer);
}
