#include "phantom.h"
#include <string.h>

// 433 MHz weather sensors. The 1/2 ms and 2/4 ms gap alphabets
// overlap, so retain both interpretations until the frame boundary.
enum { ShortSync = 1, Fast = 2, Slow = 4 };

static bool finish(WeatherDecoder* d, Discovery* out) {
    unsigned humidity, raw;
    const char* name;
    uint64_t frame;
    bool checksum = false;
    if(d->count == 40 && (d->format & Fast)) {
        frame = d->fast;
        uint8_t sum = (frame >> 32) + (frame >> 24) + (frame >> 16) + (frame >> 8);
        if(!frame || sum != (uint8_t)frame) return false;
        humidity = (frame >> 8) & 255;
        raw = (frame >> 16) & 4095;
        name = "ACURITE 609TXC";
        checksum = true;
    } else if(d->count == 37 && (d->format & Slow)) {
        frame = d->slow;
        if((frame >> 33) != 9 && (frame >> 33) != 6) return false;
        raw = (frame >> 9) & 4095;
        humidity = (frame >> 1) & 255;
        if(humidity == 0xcc) humidity = 255;
        name = "THERMOPRO TX4";
    } else if(d->count == 36 && (d->format & ShortSync)) {
        frame = d->fast;
        if(((frame >> 8) & 15) != 15 || (frame >> 4) == 0xffffffffu) return false;
        raw = (frame >> 12) & 4095;
        humidity = frame & 255;
        name = "NEXUS TH";
    } else {
        return false;
    }
    int temp = (int)raw - (raw & 2048 ? 4096 : 0);
    if(temp < -600 || temp > 800 || (humidity > 100 && humidity != 255)) return false;
    // Formats without an integrity byte need two matching observations.
    bool repeat = d->previous_bits == d->count && d->previous == frame;
    d->previous = frame;
    d->previous_bits = d->count;
    if(!checksum && !repeat) return false;
    out->tenths = temp;
    out->humidity = humidity;
    strcpy(out->name, name);
    return true;
}

bool weather_feed(WeatherDecoder* d, bool high, uint32_t us, Discovery* out) {
    if(high) {
        if(d->mark || us < 320 || us > 710) d->format = 0;
        d->mark = us >= 320 && us <= 710;
        return false;
    }
    bool paired = d->mark;
    d->mark = false;
    bool sync = us >= 7400 && us <= 10400;
    bool wide = us >= 3400 && us <= 4600;
    bool end_fast = d->count == 40 && (d->format & Fast) &&
                    ((us >= 350 && us <= 650) || us > 3000);
    if(sync || (wide && !(d->format & Slow)) || end_fast) {
        bool found = paired && finish(d, out);
        d->count = 0;
        d->format = sync ? Fast | Slow : wide ? ShortSync : 0;
        d->fast = d->slow = 0;
        return found;
    }
    if(!paired || d->count >= 40) {
        d->format = 0;
        return false;
    }
    bool narrow = us >= 720 && us <= 1280;
    bool medium = us >= 1650 && us <= 2350;
    if(!narrow && !medium) d->format &= ~(Fast | ShortSync);
    if(!medium && !wide) d->format &= ~Slow;
    if(d->format) {
        d->fast = (d->fast << 1) | medium;
        d->slow = (d->slow << 1) | wide;
        d->count++;
    }
    return false;
}
