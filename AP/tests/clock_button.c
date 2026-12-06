#include <stdint.h>
#include <stdbool.h>
#include "../firmware/main/clock_button.h"
#define CHECK(x) do { if (!(x)) return __LINE__; } while (0)

int test_main(void)
{
    clock_button_t b;
    clock_button_init(&b, false, 0);
    CHECK(!clock_button_poll(&b, true, 100));
    CHECK(!clock_button_poll(&b, false, 120)); // contact bounce
    CHECK(!clock_button_poll(&b, true, 140));
    CHECK(!clock_button_poll(&b, true, 199));
    CHECK(clock_button_poll(&b, true, 200));
    CHECK(!clock_button_poll(&b, true, 5000)); // held button fires once
    CHECK(!clock_button_poll(&b, false, 5010));
    CHECK(!clock_button_poll(&b, true, 5030)); // release bounce cannot rearm
    CHECK(!clock_button_poll(&b, true, 5100));
    CHECK(!clock_button_poll(&b, false, 5110));
    CHECK(!clock_button_poll(&b, false, 5170));
    CHECK(!clock_button_poll(&b, true, 5180));
    CHECK(clock_button_poll(&b, true, 5240));
    CHECK(clock_button_next_mhz(80) == 160);
    CHECK(clock_button_next_mhz(160) == 240);
    CHECK(clock_button_next_mhz(240) == 80);
    // BOOT held across startup must not change clock before a full release.
    clock_button_init(&b, true, 0);
    CHECK(!clock_button_poll(&b, true, 2000));
    CHECK(!clock_button_poll(&b, false, 2020));
    CHECK(!clock_button_poll(&b, false, 2080));
    CHECK(!clock_button_poll(&b, true, 2100));
    CHECK(clock_button_poll(&b, true, 2160));
    // Timestamp rollover does not create phantom/late button presses.
    clock_button_init(&b, false, UINT32_MAX - 100);
    CHECK(!clock_button_poll(&b, true, UINT32_MAX - 20));
    CHECK(!clock_button_poll(&b, true, 20));
    CHECK(clock_button_poll(&b, true, 40));
    return 0;
}
