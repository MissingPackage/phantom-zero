#include "phantom.h"

static Phantom p;

void reset(void) {
    phantom_init(&p);
}

void press(int key) {
    if(p.menu && key == Ok && !p.demo) phantom_key(&p, Down);
    phantom_key(&p, key);
}

void step(void) {
    phantom_demo(&p);
}

void render(uint8_t* out) {
    phantom_render(&p, out);
}
