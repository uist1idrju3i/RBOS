#include <zephyr/kernel.h>
#include "clock.h"

BUILD_ASSERT(IS_ENABLED(CONFIG_NRF_GRTC_TIMER) &&
             IS_ENABLED(CONFIG_TIMER_HAS_64BIT_CYCLE_COUNTER) &&
             CONFIG_SYS_CLOCK_HW_CYCLES_PER_SEC == 1000000,
             "Clock requires a 1 MHz GRTC cycle counter");

uint64_t rbos_nrf_monotonic_us(void *context)
{
  (void)context;
  return k_cycle_get_64();
}
