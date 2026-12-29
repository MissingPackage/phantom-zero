#include "phantom.h"
#include <string.h>

void phantom_init(Phantom* p) {
    memset(p, 0, sizeof(*p));
    p->menu = true;
}

bool phantom_ready(const Phantom* p) {
    for(int i = 0; i < Bands; ++i)
        if(p->band[i].count < Learn) return false;
    return true;
}

Action phantom_key(Phantom* p, Key key) {
    if(key == Back) return Quit;
    if(p->menu) {
        if(key == Up || key == Down) p->demo = !p->demo;
        if(key == Ok) {
            p->menu = false;
            if(!p->demo) return StartLive;
        }
    } else if(key == Left || key == Right) {
        p->page = (p->page + (key == Left ? Pages - 1 : 1)) % Pages;
        p->offset = 0;
    } else if(key == Up || key == Down) {
        if(p->page == History) {
            if(key == Down && p->offset + 3 < p->nevents) ++p->offset;
            if(key == Up && p->offset) --p->offset;
        } else {
            p->selected = (p->selected + (key == Up ? Bands - 1 : 1)) % Bands;
        }
    } else if(p->page == Memory) {
        if(key == HoldOk) {
            bool demo = p->demo, busy = p->ir_busy, error = p->rf_error;
            phantom_init(p);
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
    }
    return NoAction;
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

static void sample(Phantom* p, int value) {
    Band* b = &p->band[p->next];
    memmove(b->trace, b->trace + 1, Trace - 1);
    b->trace[Trace - 1] = b->last = value;
    if(!b->used || value > b->peak) b->peak = value;
    if(b->used < Trace) ++b->used;
    if(b->count < Learn) {
        int i = b->count++;
        while(i && b->samples[i - 1] > value) {
            b->samples[i] = b->samples[i - 1];
            --i;
        }
        b->samples[i] = value;
        if(b->count == Learn) b->floor = b->samples[Learn / 2];
        return;
    }
    int rise = value - b->floor;
    if(b->recent < Window) ++b->recent;
    p->valid[Columns - 1] |= 1u << p->next;
    if(rise >= TriggerDb) p->high[Columns - 1] |= 1u << p->next;
    ++b->visits;
    if(rise >= TriggerDb) ++b->hits;
    if(onset(&b->active, &b->quiet, rise >= TriggerDb, rise <= RearmDb)) record(p, p->next, rise);
}

// Compare two disjoint samples. A missing visit breaks the recent window.
bool phantom_change(const Band* b, int* delta) {
    if(b->recent < Window) return false;
    int8_t sorted[Window];
    for(int i = 0; i < Window; ++i) {
        int j = i;
        int8_t v = b->trace[Trace - Window + i];
        while(j && sorted[j - 1] > v) {
            sorted[j] = sorted[j - 1];
            --j;
        }
        sorted[j] = v;
    }
    *delta = sorted[Window / 2] - b->floor;
    return true;
}

void phantom_tick(Phantom* p, int dbm, uint32_t edges) {
    phantom_visit(p, dbm, edges, 90);
}

void phantom_visit(Phantom* p, int dbm, uint32_t edges, uint32_t elapsed_ms) {
    if(p->paused || p->menu) return;
    ++p->tick;
    p->elapsed_ms += elapsed_ms;
    if(!p->next) {
        memmove(p->valid, p->valid + 1, Columns - 1);
        memmove(p->high, p->high + 1, Columns - 1);
        p->valid[Columns - 1] = p->high[Columns - 1] = 0;
    }
    Band* b = &p->band[p->next];
    b->missing = p->rf_error || dbm < -125 || dbm > 0;
    if(b->missing) {
        b->recent = 0;
        b->quiet = 0;
    } else
        sample(p, dbm);
    p->next = (p->next + 1) % Bands;
    if(p->ir_busy) return;
    p->valid[Columns - 1] |= 1u << Bands;
    if(edges >= 6) p->high[Columns - 1] |= 1u << Bands;
    p->edges = edges;
    memmove(p->ir_trace, p->ir_trace + 1, Trace - 1);
    p->ir_trace[Trace - 1] = edges > 255 ? 255 : edges;
    if(onset(&p->ir_active, &p->ir_quiet, edges >= 6, edges < 2)) {
        ++p->ir_bursts;
        record(p, Bands, 0);
    }
}

void phantom_demo(Phantom* p) {
    if(!p->demo) return;
    uint32_t t = p->tick, phase = t % 100;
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

bool phantom_pack(const Phantom* p, uint32_t serial, uint8_t data[Record]) {
    if(!phantom_ready(p) || p->demo) return false;
    memset(data, 0, Record);
    memcpy(data, "PHZ1", 4);
    for(int i = 0; i < 4; ++i)
        data[4 + i] = serial >> (8 * i);
    for(int i = 0; i < Bands; ++i)
        data[8 + i] = -p->band[i].floor;
    uint16_t crc = checksum(data);
    data[14] = crc;
    data[15] = crc >> 8;
    return true;
}

bool phantom_unpack(Phantom* p, uint32_t* serial, const uint8_t data[Record]) {
    if(p->demo || memcmp(data, "PHZ1", 4) || checksum(data) != (data[14] | data[15] << 8))
        return false;
    for(int i = 0; i < Bands; ++i)
        if(data[8 + i] > 125) return false;
    uint32_t version = 0;
    for(int i = 3; i >= 0; --i)
        version = (version << 8) | data[4 + i];
    if(p->disk == Loaded && (version - *serial) >= 0x80000000u) return false;
    *serial = version;
    for(int i = 0; i < Bands; ++i) {
        p->band[i].count = Learn;
        p->band[i].floor = -data[8 + i];
    }
    p->disk = Loaded;
    return true;
}
