#include "phantom.h"
#include <string.h>

_Static_assert(sizeof(Phantom) <= 1024, "Exceeds the model RAM budget");
_Static_assert(Bins <= 16, "Two bits per waterfall bin");
_Static_assert(Trace >= Learn && Learn >= Window, "Median window too large");

void phantom_init(Phantom* p) {
    memset(p, 0, sizeof(*p));
    p->menu = true;
    p->peak_row = p->peak_now = -126;
}

bool phantom_ready(const Phantom* p) {
    for(int i = 0; i < Bands; ++i)
        if(p->band[i].count < Learn) return false;
    return true;
}

static Action launch(Phantom* p, Page page) {
    p->started = true;
    p->menu = false;
    p->page = page;
    p->paused = false;
    p->offset = 0;
    p->bin = p->rows = p->row = 0;
    p->peak_now = -126;
    memset(p->patterns, 0, sizeof(p->patterns));
    return p->demo ? NoAction : StartLive;
}

static Action menu_key(Phantom* p, Key key) {
    if(key == Back) {
        if(p->panel == Home) return Quit;
        bool stop = p->panel == Identify && p->state == Listening;
        p->state = Ready;
        p->panel = Home;
        return stop ? IdentifyOff : NoAction;
    }
    if(p->panel == Identify) {
        if(p->state == Listening) {
            if(key != Ok) return NoAction;
            p->state = Ready;
            return IdentifyOff;
        }
        if(key == Up || key == Down || key == Left || key == Right) {
            p->reader = (p->reader + (key == Up || key == Left ? Readers - 1 : 1)) % Readers;
            p->state = Ready;
        } else if(key == Ok) {
            p->result = (Discovery){0};
            p->seconds = p->reader == Weather ? 90 : 10;
            p->state = Listening;
            p->anim = 0;
            if(!p->demo) return IdentifyOn;
        }
    } else if(p->panel == Tools) {
        if(key == Ok) return launch(p, p->tool);
        if(key == Up || key == Down)
            p->tool = (p->tool + (key == Up ? Pages - 1 : 1)) % Pages;
        if(key == Left || key == Right)
            p->tool = (p->tool + (key == Left ? Pages - 5 : 5)) % Pages;
    } else if(key == Up || key == Down) {
        p->home = (p->home + (key == Up ? HomeCount - 1 : 1)) % HomeCount;
    } else if((key == Left || key == Right) && !p->started) {
        p->demo = !p->demo;
    } else if(key == Ok) {
        switch(p->home) {
        case HomeId: p->panel = Identify; p->state = Ready; break;
        case HomeLab: p->panel = Tools; break;
        case HomeDex: return launch(p, Dex);
        case HomeSetup: return launch(p, Alerts);
        default: return launch(p, Watch);
        }
    }
    return NoAction;
}

void phantom_idle(Phantom* p) {
    if(!p->menu) return;
    ++p->anim;
    if(p->reveal) --p->reveal;
    if(p->panel == Identify && p->state == Listening && p->demo && p->anim >= 19) {
        static const char* const examples[] = {"THERMOPRO TX4", "ISO14443-3A", "EM4100"};
        strcpy(p->result.name, examples[p->reader]);
        p->result.tenths = 234;
        p->result.humidity = 48;
        p->state = Found;
        p->reveal = 9;
    }
}

Action phantom_key(Phantom* p, Key key) {
    if(p->menu) return menu_key(p, key);
    if(key == Back) {
        p->menu = true;
        p->capture = p->progress = 0;
        p->panel = p->home == HomeLab ? Tools : Home;
        if(p->panel == Tools) p->tool = p->page;
        return StopLive;
    }
    if(p->page == Places && key == Ok && p->capture) {
        p->capture = p->progress = 0;
    } else if(key == Left || key == Right) {
        bool scanning = p->page == Waterfall;
        p->capture = p->progress = 0;
        p->page = (p->page + (key == Left ? Pages - 1 : 1)) % Pages;
        if(scanning || p->page == Waterfall) {
            p->bin = p->row = 0;
            p->peak_now = -126;
            memset(p->patterns, 0, sizeof(p->patterns));
            if(!scanning) p->rows = 0;
        }
        p->offset = 0;
    } else if(key == Up || key == Down) {
        if(p->page == Alerts) {
            p->alerts = (p->alerts + (key == Up ? 3 : 1)) % 4;
        } else if(p->page == Wave) {
            p->zoom = (p->zoom + (key == Up ? 1 : 2)) % 3;
        } else if(p->page == Places) {
            if(!p->paused && !p->rf_error && !p->capture) {
                p->capture = key == Up ? 1 : 2;
                p->progress = 0;
                return StartCapture;
            }
        } else if(p->page == Dex || p->page == Rhythm) {
            p->lane = (p->lane + (key == Up ? Sources - 1 : 1)) % Sources;
        } else if(p->page == History) {
            if(key == Down && p->offset + 3 < p->nevents) ++p->offset;
            if(key == Up && p->offset) --p->offset;
        } else {
            p->selected = (p->selected + (key == Up ? Bands - 1 : 1)) % Bands;
        }
    } else if(p->page == Places && key == HoldOk) {
        if(!p->demo && p->captured && !p->capture &&
           (p->places_disk == Unsaved || p->places_disk == SaveFailed))
            return SavePlaces;
    } else if(p->page == Alerts && key == HoldOk) {
        if(!p->demo && p->alerts) return TestAlert;
    } else if(p->page == Dex && key == HoldOk) {
        if(!p->demo && p->discoveries && (p->dex_disk == Unsaved || p->dex_disk == SaveFailed))
            return SaveDex;
    } else if(p->page == Memory) {
        if(key == HoldOk) {
            bool demo = p->demo, busy = p->ir_busy, error = p->rf_error;
            uint16_t discoveries = p->discoveries;
            Disk disk = p->dex_disk;
            uint8_t captured = p->captured, alerts = p->alerts;
            uint8_t home = p->home;
            Disk places_disk = p->places_disk;
            int8_t places[2][Bands];
            memcpy(places, p->places, sizeof(places));
            phantom_init(p);
            memcpy(p->places, places, sizeof(places));
            p->captured = captured;
            p->places_disk = places_disk;
            p->alerts = alerts;
            p->home = home;
            p->started = true;
            p->discoveries = discoveries;
            p->dex_disk = disk;
            p->menu = false;
            p->demo = demo;
            p->page = Memory;
            p->ir_busy = busy;
            p->rf_error = error;
        } else if(key == Ok && !p->demo && phantom_ready(p)) {
            return SaveProfile;
        }
    } else if(key == Ok) {
        p->paused = !p->paused;
        if(!p->paused) memset(p->patterns, 0, sizeof(p->patterns));
    }
    return NoAction;
}

// Four onsets, three gaps. All must be within 10% of their mean.
uint16_t phantom_period(const Pattern* r) {
    if(r->onsets < 4) return 0;
    int sum = r->gap[0] + r->gap[1] + r->gap[2];
    for(unsigned i = 0; i < 3; ++i) {
        int diff = 3 * r->gap[i] - sum;
        if(r->gap[i] < 1000 || diff * 10 > sum || diff * 10 < -sum) return 0;
    }
    return (sum + 1) / 3;
}

static void observe(Phantom* p, unsigned source, bool high, bool start) {
    Pattern* r = &p->patterns[source];
    if(!high)
        r->run = 0;
    else if(r->run < 3)
        ++r->run;
    unsigned bits = high ? Seen : 0;
    if(r->run == 3) bits |= Streak;
    if(start) {
        if(r->onsets) {
            r->gap[0] = r->gap[1];
            r->gap[1] = r->gap[2];
            r->gap[2] = p->elapsed_ms - r->last_ms;
        }
        r->last_ms = p->elapsed_ms;
        if(r->onsets < 4) ++r->onsets;
        if(phantom_period(r)) bits |= Regular;
    }
    uint16_t updated = p->discoveries | (bits << (3 * source));
    if(updated != p->discoveries) {
        p->discoveries = updated;
        p->dex_disk = Unsaved;
    }
}

static void record(Phantom* p, uint8_t source, int rise) {
    memmove(p->events + 1, p->events, (Events - 1) * sizeof(Event));
    p->events[0] = (Event){p->tick, p->elapsed_ms, source, rise};
    if(p->nevents < Events) ++p->nevents;
    ++p->triggers;
}

// A sustained change counts once. Two quiet visits rearm the detector.
static bool onset(bool* active, uint8_t* quiet, bool high, bool low) {
    if(!*active && high) {
        *active = true;
        *quiet = 0;
        return true;
    }
    if(*active) {
        *quiet = low ? *quiet + 1 : 0;
        if(*quiet >= 2) *active = false;
    }
    return false;
}

// Reuse the tail of the trace for both medians instead of retaining a
// second calibration array in every band. Invalid visits never enter it.
static int median(const Band* b, int n) {
    int8_t sorted[Learn];
    for(int i = 0; i < n; ++i) {
        int j = i;
        int8_t v = b->trace[Trace - n + i];
        while(j && sorted[j - 1] > v) {
            sorted[j] = sorted[j - 1];
            --j;
        }
        sorted[j] = v;
    }
    return sorted[n / 2];
}

static void sample(Phantom* p, int value) {
    Band* b = &p->band[p->next];
    memmove(b->trace, b->trace + 1, Trace - 1);
    b->trace[Trace - 1] = b->last = value;
    if(!b->used || value > b->peak) b->peak = value;
    if(b->used < Trace) ++b->used;
    if(b->count < Learn) {
        if(++b->count == Learn) b->floor = median(b, Learn);
        return;
    }
    int rise = value - b->floor;
    if(b->recent < Window) ++b->recent;
    p->valid[Columns - 1] |= 1u << p->next;
    if(rise >= TriggerDb) p->high[Columns - 1] |= 1u << p->next;
    ++b->visits;
    if(rise >= TriggerDb) ++b->hits;
    bool start = onset(&b->active, &b->quiet, rise >= TriggerDb, rise <= RearmDb);
    observe(p, p->next, rise >= TriggerDb, start);
    if(start) record(p, p->next, rise);
}

// Compare two disjoint samples. A missing visit breaks the recent window.
bool phantom_change(const Band* b, int* delta) {
    if(b->recent < Window) return false;
    *delta = median(b, Window) - b->floor;
    return true;
}

void phantom_tick(Phantom* p, int dbm, uint32_t edges) {
    phantom_visit(p, dbm, edges, 90);
}

void phantom_visit(Phantom* p, int dbm, uint32_t edges, uint32_t elapsed_ms) {
    if(p->paused || p->menu) return;
    ++p->tick;
    p->elapsed_ms += elapsed_ms;
    for(unsigned i = 0; i < Sources; ++i) {
        Pattern* r = &p->patterns[i];
        if(elapsed_ms > GapLimit || (r->onsets && p->elapsed_ms - r->last_ms > GapLimit))
            memset(r, 0, sizeof(*r));
    }
    if(!p->next) {
        memmove(p->valid, p->valid + 1, Columns - 1);
        memmove(p->high, p->high + 1, Columns - 1);
        p->valid[Columns - 1] = p->high[Columns - 1] = 0;
    }
    Band* b = &p->band[p->next];
    b->missing = p->rf_error || dbm < -125 || dbm > 0;
    if(b->missing) {
        memset(&p->patterns[p->next], 0, sizeof(Pattern));
        b->recent = 0;
        b->quiet = 0;
    } else
        sample(p, dbm);
    // Exactly 15 fresh visits per band, even when starting mid-sweep.
    // Commit all three medians together so a cancelled retake keeps the old values.
    if(p->capture) {
        if(b->missing) {
            p->progress = 0;
        } else if(++p->progress == Bands * Window) {
            for(int i = 0; i < Bands; ++i)
                p->places[p->capture - 1][i] = median(&p->band[i], Window);
            p->captured |= p->capture;
            p->places_disk = Unsaved;
            p->capture = p->progress = 0;
        }
    }
    p->next = (p->next + 1) % Bands;
    if(p->ir_busy) {
        memset(&p->patterns[Bands], 0, sizeof(Pattern));
        return;
    }
    p->valid[Columns - 1] |= 1u << Bands;
    if(edges >= 6) p->high[Columns - 1] |= 1u << Bands;
    p->edges = edges;
    memmove(p->ir_trace, p->ir_trace + 1, Trace - 1);
    p->ir_trace[Trace - 1] = edges > 255 ? 255 : edges;
    bool start = onset(&p->ir_active, &p->ir_quiet, edges >= 6, edges < 2);
    observe(p, Bands, edges >= 6, start);
    if(start) {
        ++p->ir_bursts;
        record(p, Bands, 0);
    }
}

void phantom_waterfall(Phantom* p, int dbm) {
    if(p->paused || p->page != Waterfall) return;
    if(dbm >= -125 && dbm <= 0) {
        unsigned power = dbm < -95 ? 1 : dbm < -80 ? 2 : 3;
        p->row |= power << (2 * p->bin);
        if(dbm > p->peak_now) p->peak_now = dbm;
    }
    if(++p->bin != Bins) return;
    memmove(p->waterfall + 1, p->waterfall, (Rows - 1) * sizeof(uint32_t));
    p->waterfall[0] = p->row;
    if(p->rows < Rows) ++p->rows;
    p->bin = p->row = 0;
    p->peak_row = p->peak_now;
    p->peak_now = -126;
}

void phantom_pulse(Phantom* p, bool mark, uint32_t us) {
    if(!us || (!mark && !p->nwave)) return;
    if(p->nwave == Pulses) {
        p->clipped = true;
        return;
    }
    if(us > 32767) us = 32767;
    p->wave[p->nwave++] = us | (mark ? 0x8000 : 0);
}

void phantom_protocol(Phantom* p, const char* name) {
    size_t i = 0;
    for(; name[i] && i + 1 < sizeof(p->protocol); ++i) {
        char ch = name[i];
        p->protocol[i] = ch >= 'a' && ch <= 'z' ? ch - 'a' + 'A' : ch;
    }
    p->protocol[i] = 0;
}

void phantom_demo(Phantom* p) {
    if(!p->demo || p->paused || p->menu) return;
    if(p->page == Waterfall) {
        for(int i = 0; i < Bins; ++i)
            phantom_waterfall(p, (i + p->tick / 2) % 9 == 0 ? -67 : (i == 7 ? -87 : -103));
        ++p->tick;
        return;
    }
    uint32_t t = p->tick, phase = t % 100;
    if(phase == 57) {
        p->nwave = 0;
        phantom_pulse(p, true, 9000);
        phantom_pulse(p, false, 4500);
        for(int i = 0; i < 32; ++i) {
            phantom_pulse(p, true, 560);
            phantom_pulse(p, false, (i / 8) % 2 ? 1690 : 560);
        }
        phantom_protocol(p, "NEC");
    }
    int dbm = -100 + 5 * p->next + (int)((t * 13 + t / 7) % 7) - 3;
    if(t >= Learn * Bands && phase >= 8 && phase < 24 && p->next == (1 + t / 100) % 3) dbm += 29;
    if(t >= 300 && t % 300 >= 28 && t % 300 < 78 && p->next == 0) dbm += 16;
    phantom_tick(p, dbm, phase >= 57 && phase < 60 ? 32 : 0);
}

// A small versioned, endian-independent record. CRC protects against torn SD writes.
static uint16_t checksum(const uint8_t* data) {
    uint16_t crc = 0xffff;
    for(int i = 0; i < Record - 2; ++i) {
        crc ^= (uint16_t)data[i] << 8;
        for(int bit = 0; bit < 8; ++bit)
            crc = (crc << 1) ^ ((crc & 0x8000) ? 0x1021 : 0);
    }
    return crc;
}

static void seal(uint8_t data[Record], uint32_t serial, const char* magic) {
    memcpy(data, magic, 4);
    for(int i = 0; i < 4; ++i)
        data[4 + i] = serial >> (8 * i);
    uint16_t crc = checksum(data);
    data[14] = crc;
    data[15] = crc >> 8;
}

bool phantom_pack(const Phantom* p, uint32_t serial, uint8_t data[Record]) {
    if(!phantom_ready(p) || p->demo) return false;
    memset(data, 0, Record);
    for(int i = 0; i < Bands; ++i)
        data[8 + i] = -p->band[i].floor;
    seal(data, serial, "PHZ1");
    return true;
}

bool phantom_pack_dex(const Phantom* p, uint32_t serial, uint8_t data[Record]) {
    if(!p->discoveries || p->demo) return false;
    memset(data, 0, Record);
    data[8] = p->discoveries;
    data[9] = p->discoveries >> 8;
    seal(data, serial, "PHD1");
    return true;
}

static bool accept_record(const uint8_t data[Record], const char* magic, Disk disk, uint32_t* serial) {
    if(memcmp(data, magic, 4) || checksum(data) != (data[14] | data[15] << 8))
        return false;
    uint32_t version = 0;
    for(int i = 3; i >= 0; --i)
        version = (version << 8) | data[4 + i];
    if(disk == Loaded && (version - *serial) >= 0x80000000u) return false;
    *serial = version;
    return true;
}

// Zero marks an empty column. Store -dBm + 1 to represent 0 dBm unambiguously.
bool phantom_pack_places(const Phantom* p, uint32_t serial, uint8_t data[Record]) {
    if(p->demo || !p->captured || p->capture) return false;
    memset(data, 0, Record);
    for(int j = 0; j < 2; ++j)
        if(p->captured & (1u << j))
            for(int i = 0; i < Bands; ++i)
                data[8 + j * Bands + i] = 1 - p->places[j][i];
    seal(data, serial, "PHP1");
    return true;
}

bool phantom_unpack_places(Phantom* p, uint32_t* serial, const uint8_t data[Record]) {
    uint8_t mask = 0;
    int8_t places[2][Bands] = {0};
    for(int j = 0; j < 2; ++j) {
        const uint8_t* column = data + 8 + j * Bands;
        for(int i = 0; i < Bands; ++i) {
            if(column[i] > 126 || (!column[i] != !column[0])) return false;
            if(column[i]) places[j][i] = 1 - column[i];
        }
        if(column[0]) mask |= 1u << j;
    }
    if(p->demo || !mask || !accept_record(data, "PHP1", p->places_disk, serial)) return false;
    memcpy(p->places, places, sizeof(places));
    p->captured = mask;
    p->places_disk = Loaded;
    return true;
}

bool phantom_unpack_dex(Phantom* p, uint32_t* serial, const uint8_t data[Record]) {
    uint16_t bits = data[8] | (data[9] << 8);
    if(p->demo || !bits || bits >= (1u << (Sources * 3)) ||
       !accept_record(data, "PHD1", p->dex_disk, serial))
        return false;
    p->discoveries = bits;
    p->dex_disk = Loaded;
    return true;
}

bool phantom_unpack(Phantom* p, uint32_t* serial, const uint8_t data[Record]) {
    for(int i = 0; i < Bands; ++i)
        if(data[8 + i] > 125) return false;
    if(p->demo || !accept_record(data, "PHZ1", p->disk, serial)) return false;
    for(int i = 0; i < Bands; ++i) {
        p->band[i].count = Learn;
        p->band[i].floor = -data[8 + i];
    }
    p->disk = Loaded;
    return true;
}
