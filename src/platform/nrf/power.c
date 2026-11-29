#include <hal/nrf_clock.h>
#include <hal/nrf_gpio.h>
#include <zephyr/devicetree.h>
#include <zephyr/kernel.h>
#include <zephyr/sys/poweroff.h>
#include <zephyr/sys/reboot.h>
#include <zephyr/drivers/timer/system_timer.h>
#include "power.h"

BUILD_ASSERT(DT_NODE_HAS_STATUS_OKAY(RBOS_WAKE_BUTTON));
BUILD_ASSERT(RBOS_WAKE_PIN == 41 && DT_PROP(RBOS_WAKE_BUTTON, active_low));

void rbos_nrf_power_enter(void)
{
  (void)irq_lock();
  if (nrf_clock_is_running(NRF_CLOCK, NRF_CLOCK_DOMAIN_HFCLK, NULL)) {
    nrf_clock_task_trigger(NRF_CLOCK, NRF_CLOCK_TASK_HFCLKSTOP);
    for (unsigned int i = 0; i < 2000; ++i) {
      if (!nrf_clock_is_running(NRF_CLOCK, NRF_CLOCK_DOMAIN_HFCLK, NULL)) break;
      k_busy_wait(1);
    }
    if (nrf_clock_is_running(NRF_CLOCK, NRF_CLOCK_DOMAIN_HFCLK, NULL))
      sys_reboot(SYS_REBOOT_COLD);
  }
  sys_clock_disable();
  nrf_gpio_pin_latch_clear(RBOS_WAKE_PIN);
  nrf_gpio_cfg_sense_set(RBOS_WAKE_PIN, NRF_GPIO_PIN_SENSE_LOW);
  sys_poweroff();
}
