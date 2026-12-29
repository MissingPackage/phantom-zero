#include "phantom.h"

static Phantom p;

void reset(void) {
    phantom_init(&p);
    p.demo = true;
}

void press(int key) {
    if(p.menu && p.panel == Home && (key == Left || key == Right)) return;
    phantom_key(&p, key);
}

void step(void) {
    if(p.menu) phantom_idle(&p);
    else phantom_demo(&p);
}

void render(uint8_t* out) {
    phantom_render(&p, out);
}
