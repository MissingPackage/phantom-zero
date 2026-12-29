#pragma once
#include <stdint.h>
#include <stdbool.h>

enum { Bands = 3, Learn = 31, Trace = 60, Events = 16, Frame = 1024, Record = 16 };
typedef enum { Watch, Scope, Dna, Pulse, History, Memory, Pages } Page;
typedef enum { Left, Right, Up, Down, Ok, HoldOk, Back } Key;
typedef enum { NoAction, StartLive, SaveProfile, Quit } Action;
typedef enum { Unsaved, Loaded, Saved, SaveFailed } Disk;

typedef struct {
    int8_t samples[Learn], floor, last, peak, trace[Trace];
    uint8_t count, used, quiet;
    bool active;
    uint32_t visits, hits;
} Band;

typedef struct {
    uint32_t tick;
    uint8_t source;
    int8_t rise;
} Event;

typedef struct {
    Band band[Bands];
    Event events[Events];
    uint32_t tick, edges, ir_bursts, triggers;
    uint8_t next, nevents, ir_quiet, selected, offset, ir_trace[Trace];
    bool menu, demo, paused, ir_busy, rf_error, ir_active;
    Page page;
    Disk disk;
} Phantom;

void phantom_init(Phantom* p);
Action phantom_key(Phantom* p, Key key);
void phantom_tick(Phantom* p, int dbm, uint32_t edges);
void phantom_demo(Phantom* p);
void phantom_render(const Phantom* p, uint8_t frame[Frame]);
bool phantom_ready(const Phantom* p);
bool phantom_pack(const Phantom* p, uint32_t serial, uint8_t data[Record]);
bool phantom_unpack(Phantom* p, uint32_t* serial, const uint8_t data[Record]);
