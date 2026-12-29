// Native test only. Use the firmware codecs in memory, without a transmitter.
#define PHANTOM_TEST_DEVICE
#define PHANTOM_REAL_IR
#include "../src/flipper.c"
#include <stdio.h>

static int furi_message_queue_get(FuriMessageQueue* q, Key* key, uint32_t wait) {
    (void)q;
    (void)key;
    (void)wait;
    abort();
}

int main(void) {
    App app = {0};
    app.decoder = infrared_alloc_decoder();
    InfraredEncoderHandler* encoder = infrared_alloc_encoder();
    unsigned matched = 0;
    for(int id = 0; id < InfraredProtocolMAX; ++id) {
        InfraredMessage msg = {.protocol = id, .address = 1, .command = 2};
        infrared_reset_encoder(encoder, &msg);
        unsigned elapsed = 0, pending = 0;
        bool level = false;
        for(unsigned n = 0; n < 512; ++n) {
            uint32_t us;
            bool mark;
            InfraredStatus status = infrared_encode(encoder, &us, &mark);
            assert(status != InfraredStatusError);
            // A physical edge is only observed when the level changes.
            // Manchester coding can put two equal half-symbols together.
            if(pending && level != mark) {
                edge(&app, level, pending);
                pending = 0;
            }
            level = mark;
            pending += us;
            if(status == InfraredStatusDone) edge(&app, level, pending);
            elapsed += us;
            if(elapsed >= 15000 || status == InfraredStatusDone) {
                hw.now += elapsed / 1000;
                elapsed = 0;
                drain(&app, false);
            }
            if(status == InfraredStatusDone) break;
        }
        hw.now += 45;
        drain(&app, false);
        const char* expected = infrared_get_protocol_name(id);
        Phantom ref = {0};
        phantom_protocol(&ref, expected);
        bool ok = !strcmp(ref.protocol, app.model.protocol);
        printf("%s %s -> %s\n", ok ? "PASS" : "FAIL", expected, app.model.protocol);
        matched += ok;
        assert(!app.model.overflow && app.model.nwave);
    }
    infrared_free_encoder(encoder);
    infrared_free_decoder(app.decoder);
    printf("%u/%d protocol labels\n", matched, InfraredProtocolMAX);
    return matched == InfraredProtocolMAX ? 0 : 1;
}
