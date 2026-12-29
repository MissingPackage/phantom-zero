#pragma once
#include <stdint.h>
#include <stdbool.h>

enum {
    Bands = 3,
    Learn = 31,
    Trace = 60,
    Events = 16,
    Frame = 1024,
    Record = 16,
    Columns = 48,
    Window = 15,
    TriggerDb = 12,
    RearmDb = 6,
    Sources = Bands + 1,
    Bins = Bands * 5,
    Rows = 28,
    Pulses = 48,
    GapLimit = 60000,
    Seen = 1,
    Streak = 2,
    Regular = 4
};
typedef enum {
    Watch, Ghost, Timeline, Compare, Dex, Rhythm, Scope, Dna, Pulse, Wave, Waterfall, Alerts,
    History, Places, Memory, Pages
} Page;
typedef enum { Left, Right, Up, Down, Ok, HoldOk, Back } Key;
typedef enum {
    NoAction, StartLive, SaveProfile, SaveDex, SavePlaces, StartCapture, TestAlert,
    StopLive, IdentifyOn, IdentifyOff, Quit
} Action;
typedef enum { HomeScan, HomeId, HomeDex, HomeLab, HomeSetup, HomeCount } HomeEntry;
typedef enum { Home, Tools, Identify } Panel;
typedef enum { Weather, NfcTag, LfTag, Readers } Reader;
typedef enum { Ready, Listening, Found, TimedOut, LowRam, Unavailable } ReaderState;
typedef struct {
    int16_t tenths;
    uint8_t humidity;
    char name[21];
} Discovery;
typedef struct {
    uint64_t fast, slow, previous;
    uint8_t count, format, previous_bits;
    bool mark;
} WeatherDecoder;
bool weather_feed(WeatherDecoder* d, bool high, uint32_t us, Discovery* result);
typedef enum { Unsaved, Loaded, Saved, SaveFailed } Disk;

typedef struct {
    int8_t floor, last, peak, trace[Trace];
    uint8_t count, used, quiet, recent;
    bool missing;
    bool active;
    uint32_t visits, hits;
} Band;

typedef struct {
    uint32_t tick, at_ms;
    uint8_t source;
    int8_t rise;
} Event;

typedef struct {
    uint32_t last_ms;
    uint16_t gap[3];
    uint8_t onsets, run;
} Pattern;

typedef struct {
    Band band[Bands];
    Event events[Events];
    // Each column has one validity bit and one activity bit per source.
    uint8_t valid[Columns], high[Columns];
    Pattern patterns[Sources];
    int8_t places[2][Bands];
    uint8_t captured, capture, progress;
    Disk places_disk;
    uint32_t waterfall[Rows], row;
    uint8_t bin, rows, alerts;
    int8_t peak_now, peak_row;
    uint16_t wave[Pulses];
    uint8_t nwave, zoom;
    bool clipped, overflow;
    char protocol[14];
    uint16_t discoveries;
    uint8_t lane;
    Disk dex_disk;
    uint32_t elapsed_ms;
    uint32_t tick, edges, ir_bursts, triggers;
    uint8_t next, nevents, ir_quiet, selected, offset, ir_trace[Trace];
    bool menu, demo, paused, ir_busy, rf_error, ir_active;
    bool started;
    uint8_t home, panel, tool, reader, state, seconds, anim, reveal;
    Discovery result;
    Page page;
    Disk disk;
} Phantom;

void phantom_init(Phantom* p);
void phantom_idle(Phantom* p);
Action phantom_key(Phantom* p, Key key);
void phantom_tick(Phantom* p, int dbm, uint32_t edges);
void phantom_visit(Phantom* p, int dbm, uint32_t edges, uint32_t elapsed_ms);
bool phantom_change(const Band* band, int* delta);
uint16_t phantom_period(const Pattern* pattern);
bool phantom_pack_dex(const Phantom* p, uint32_t serial, uint8_t data[Record]);
bool phantom_unpack_dex(Phantom* p, uint32_t* serial, const uint8_t data[Record]);
void phantom_demo(Phantom* p);
void phantom_waterfall(Phantom* p, int dbm);
void phantom_pulse(Phantom* p, bool mark, uint32_t us);
void phantom_protocol(Phantom* p, const char* name);
bool phantom_pack_places(const Phantom* p, uint32_t serial, uint8_t data[Record]);
bool phantom_unpack_places(Phantom* p, uint32_t* serial, const uint8_t data[Record]);
void phantom_render(const Phantom* p, uint8_t frame[Frame]);
bool phantom_ready(const Phantom* p);
bool phantom_pack(const Phantom* p, uint32_t serial, uint8_t data[Record]);
bool phantom_unpack(Phantom* p, uint32_t* serial, const uint8_t data[Record]);
