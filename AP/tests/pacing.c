// Test actual production limiter with a simulated microsecond clock.
#include <stdint.h>
#include <stdbool.h>
#include "../firmware/main/bridge_pacer.h"
#define CHECK(x) do { if (!(x)) return __LINE__; } while (0)

int test_main(void)
{
    bridge_pacer_t p;
    bridge_pacer_init(&p, 0, 3028, 0);
    CHECK(bridge_pacer_delay_us(&p, 0, 1514) == 0);
    CHECK(bridge_pacer_commit(&p, 1514));
    CHECK(bridge_pacer_commit(&p, 1514));
    CHECK(bridge_pacer_commit(&p, 1514)); // disabled means genuinely unlimited

    bridge_pacer_init(&p, 3000, 3028, 0);
    CHECK(bridge_pacer_delay_us(&p, 0, 1514) == 0);
    CHECK(bridge_pacer_commit(&p, 1514));
    CHECK(bridge_pacer_delay_us(&p, 0, 1514) == 0);
    CHECK(bridge_pacer_commit(&p, 1514));
    CHECK(!bridge_pacer_commit(&p, 1514)); // no underflow
    CHECK(bridge_pacer_delay_us(&p, 0, 1514) == 4038);
    CHECK(bridge_pacer_delay_us(&p, 4037, 1514) == 1);
    CHECK(bridge_pacer_delay_us(&p, 4038, 1514) == 0);
    uint64_t credit = p.credit;
    for (unsigned i = 0; i < 100; i++)
        CHECK(bridge_pacer_delay_us(&p, 4038, 1514) == 0);
    CHECK(p.credit == credit); // readiness queries never spend or invent tokens
    CHECK(bridge_pacer_commit(&p, 1514));
    CHECK(bridge_pacer_delay_us(&p, UINT64_C(1000000000000), 1514) == 0);
    CHECK(p.credit == p.capacity); // long idle remains a two-frame burst
    CHECK(bridge_pacer_delay_us(&p, UINT64_C(1000000000000), 3029) == UINT32_MAX);

    // Two independent directions each meet their own budget under a jittery
    // scheduler, including small ACK-like frames. No bandwidth borrowing.
    bridge_pacer_t up, down;
    bridge_pacer_init(&up, 3000, 3028, 0);
    bridge_pacer_init(&down, 3000, 3028, 0);
    uint64_t up_bytes = 0, down_bytes = 0;
    unsigned sent = 0;
    for (uint64_t now = 0; now <= 5000000; now += 1000) {
        for (unsigned i = 0; i < 8; i++) {
            uint32_t len = (sent % 7 == 0) ? 64 : 1514;
            if (!bridge_pacer_delay_us(&up, now, len)) {
                CHECK(bridge_pacer_commit(&up, len)); up_bytes += len; sent++;
            }
            if (!bridge_pacer_delay_us(&down, now, 1514)) {
                CHECK(bridge_pacer_commit(&down, 1514)); down_bytes += 1514;
            }
        }
        CHECK(up_bytes * 8 <= UINT64_C(3000000) * now / 1000000 + 3028 * 8);
        CHECK(down_bytes * 8 <= UINT64_C(3000000) * now / 1000000 + 3028 * 8);
    }
    CHECK(up_bytes >= 1875000 - 1514);
    CHECK(down_bytes >= 1875000 - 1514);

    // A USB generation reset discards pacing history along with stale frames.
    bridge_pacer_init(&up, 3000, 3028, UINT64_C(1000000000000));
    CHECK(bridge_pacer_delay_us(&up, UINT64_C(1000000000000), 1514) == 0);
    return 0;
}
