#include <board-config.h>
#include <bm/bm_irq.h>
#include <nrfx_gpiote.h>
#include <zephyr/irq.h>
#include <zephyr/kernel.h>
#include <zephyr/devicetree.h>
#include "runtime.h"
#include "gpio.h"
#include "button.h"
#if defined(CONFIG_RBOS_SATURATION_FIXTURE)
#include "rbos_fixture.h"
#endif

#define PIN(node) DT_PROP(node, pin)
#define EDGE_PIN(node) COND_CODE_1(DT_PROP(node, edge_input), (PIN(node),), ())
static const uint32_t edge_pins[] = {
  DT_FOREACH_CHILD_STATUS_OKAY(DT_NODELABEL(rbos_gpio_pins), EDGE_PIN)
  UINT32_MAX
};
static const uint32_t button_pins[] = {
  PIN(DT_ALIAS(sw0)), PIN(DT_ALIAS(sw1)), PIN(DT_ALIAS(sw2)), PIN(DT_ALIAS(sw3))
};
static nrfx_gpiote_t gpiote20 = NRFX_GPIOTE_INSTANCE(NRF_GPIOTE20);
static nrfx_gpiote_t gpiote30 = NRFX_GPIOTE_INSTANCE(NRF_GPIOTE30);
static struct {
  uint32_t pin, generation, edges, previous, debounce_ms;
  uint64_t last_edge_us;
  uint8_t channel;
  bool active;
  bool unconfigured;
  bool sampled;
  nrfx_gpiote_t *instance;
} watches[4];

BUILD_ASSERT(DT_PROP(DT_ALIAS(sw0), active_low) && DT_PROP(DT_ALIAS(sw1), active_low) &&
             DT_PROP(DT_ALIAS(sw2), active_low) && DT_PROP(DT_ALIAS(sw3), active_low),
             "Button pressed? requires the audited active-low DK buttons");

ISR_DIRECT_DECLARE(button_irq20)
{
#if defined(CONFIG_RBOS_SATURATION_FIXTURE)
  rbos_fixture_irq();
#endif
  nrfx_gpiote_irq_handler(&gpiote20);
  return 0;
}

ISR_DIRECT_DECLARE(button_irq30)
{
  nrfx_gpiote_irq_handler(&gpiote30);
  return 0;
}

static void changed(nrfx_gpiote_pin_t pin, nrfx_gpiote_trigger_t trigger, void *context)
{
  (void)context;
  for (unsigned int i = 0; i < 4; ++i) {
    if (!watches[i].active || watches[i].pin != pin) continue;
    uint32_t level = trigger == NRFX_GPIOTE_TRIGGER_LOTOHI ? 1 :
      trigger == NRFX_GPIOTE_TRIGGER_HITOLO ? 0 : nrf_gpio_pin_read(pin);
    if (watches[i].edges && watches[i].debounce_ms) {
      uint64_t now_us = k_cyc_to_us_floor64(k_cycle_get_64());
      if (watches[i].sampled &&
          now_us - watches[i].last_edge_us < (uint64_t)watches[i].debounce_ms * 1000) return;
      watches[i].last_edge_us = now_us;
      watches[i].sampled = true;
    }
    struct rbos_event event = { .type = RBOS_EVENT_BUTTON, .source = pin,
      .value = level, .generation = watches[i].generation };
    bool accepted = rbos_event_post(&event);
#if defined(CONFIG_RBOS_SATURATION_FIXTURE)
    rbos_fixture_edge(pin, event.value, accepted);
#else
    (void)accepted;
#endif
    return;
  }
}

bool rbos_nrf_button_owns(uint32_t pin)
{
  for (unsigned int i = 0; i < 4; ++i)
    if (watches[i].active && watches[i].pin == pin) return true;
  return false;
}

static enum rbos_status watch(void *context, uint32_t pin, uint32_t generation,
                              uint32_t edges, uint32_t debounce_ms)
{
  enum rbos_status status = rbos_nrf_pin_validate(context, pin);
  if (status != RBOS_OK) return status;
  bool supported = false;
  for (unsigned int n = 0; n < ARRAY_SIZE(button_pins); ++n)
    if (pin == button_pins[n]) {
      if (edges) return RBOS_UNSUPPORTED;
      supported = true;
    }
  if (edges)
    for (unsigned int n = 0; n + 1 < ARRAY_SIZE(edge_pins); ++n)
      if (pin == edge_pins[n]) supported = true;
  if (!supported || !generation) return RBOS_UNSUPPORTED;
  unsigned int key = irq_lock();
  unsigned int i;
  for (i = 0; i < 4 && watches[i].active; ++i) {}
  if (i == 4 || rbos_nrf_button_owns(pin)) { irq_unlock(key); return RBOS_BUSY; }
  nrfx_gpiote_t *instance = pin / 32 == 0 ? &gpiote30 : &gpiote20;
  if (!nrfx_gpiote_init_check(instance)) {
    if (nrfx_gpiote_init(instance, 7)) { irq_unlock(key); return RBOS_IO_ERROR; }
  }
  BM_IRQ_DIRECT_CONNECT(NRFX_IRQ_NUMBER_GET(NRF_GPIOTE20) + NRF_GPIOTE_IRQ_GROUP, 7, button_irq20, 0);
  BM_IRQ_DIRECT_CONNECT(NRFX_IRQ_NUMBER_GET(NRF_GPIOTE30) + NRF_GPIOTE_IRQ_GROUP, 7, button_irq30, 0);
  uint8_t channel;
  if (nrfx_gpiote_channel_alloc(instance, &channel)) { irq_unlock(key); return RBOS_BUSY; }
  uint32_t local_pin = pin;
  NRF_GPIO_Type *port = nrf_gpio_pin_port_decode(&local_pin);
  uint32_t previous = port->PIN_CNF[local_pin];
  nrf_gpio_pin_pull_t pull = edges ? nrf_gpio_pin_pull_get(pin) : NRF_GPIO_PIN_PULLUP;
  nrfx_gpiote_trigger_config_t trigger = {
    .trigger = edges == RBOS_GPIO_RISING ? NRFX_GPIOTE_TRIGGER_LOTOHI :
      edges == RBOS_GPIO_FALLING ? NRFX_GPIOTE_TRIGGER_HITOLO : NRFX_GPIOTE_TRIGGER_TOGGLE,
    .p_in_channel = &channel };
  nrfx_gpiote_handler_config_t handler = { .handler = changed };
  nrfx_gpiote_input_pin_config_t config = { .p_pull_config = &pull, .p_trigger_config = &trigger,
    .p_handler_config = &handler };
  int configured;
#if defined(CONFIG_RBOS_SATURATION_FIXTURE)
  if (pin == RBOS_FIXTURE_PIN) {
    nrfx_gpiote_output_config_t output = { .drive = NRF_GPIO_PIN_S0S1,
      .input_connect = NRF_GPIO_PIN_INPUT_CONNECT, .pull = NRF_GPIO_PIN_NOPULL };
    nrfx_gpiote_task_config_t task = { .task_ch = channel,
      .polarity = NRF_GPIOTE_POLARITY_TOGGLE, .init_val = NRF_GPIOTE_INITIAL_VALUE_LOW };
    trigger.p_in_channel = NULL;
    config.p_pull_config = NULL;
    configured = nrfx_gpiote_output_configure(instance, pin, &output, &task);
    if (!configured) configured = nrfx_gpiote_input_configure(instance, pin, &config);
    if (!configured) configured = rbos_fixture_connect(nrfx_gpiote_out_task_address_get(instance, pin));
  } else
#endif
  {
    configured = nrfx_gpiote_input_configure(instance, pin, &config);
  }
  if (configured) {
    nrfx_gpiote_pin_uninit(instance, pin);
    nrfx_gpiote_channel_free(instance, channel);
    port->PIN_CNF[local_pin] = previous;
    irq_unlock(key);
    return RBOS_IO_ERROR;
  }
#if defined(CONFIG_RBOS_SATURATION_FIXTURE)
  if (pin != RBOS_FIXTURE_PIN)
#endif
    {
      if (edges) port->PIN_CNF[local_pin] = previous;
      else nrf_gpio_cfg_input(pin, NRF_GPIO_PIN_PULLUP);
    }
  watches[i].pin = pin;
  watches[i].edges = edges;
  watches[i].previous = previous;
  watches[i].debounce_ms = debounce_ms;
  watches[i].sampled = false;
  watches[i].instance = instance;
  watches[i].generation = generation;
  watches[i].channel = channel;
  watches[i].unconfigured = false;
  watches[i].active = true;
  nrfx_gpiote_trigger_enable(instance, pin, true);
#if defined(CONFIG_RBOS_SATURATION_FIXTURE)
  if (pin == RBOS_FIXTURE_PIN) {
    nrfx_gpiote_out_task_enable(instance, pin);
    rbos_fixture_begin(pin, generation);
  }
#endif
  irq_unlock(key);
  return RBOS_OK;
}

enum rbos_status rbos_nrf_button_watch(void *context, uint32_t pin, uint32_t generation)
{
  return watch(context, pin, generation, 0, 0);
}

enum rbos_status rbos_nrf_gpio_edge_watch(void *context, uint32_t pin, uint32_t generation,
                                        uint32_t edges, uint32_t debounce_ms)
{
  return watch(context, pin, generation, edges, debounce_ms);
}

enum rbos_status rbos_nrf_button_unwatch(void *context, uint32_t pin, uint32_t generation)
{
  (void)context;
  unsigned int key = irq_lock();
  for (unsigned int i = 0; i < 4; ++i) {
    if (!watches[i].active || watches[i].pin != pin || watches[i].generation != generation) continue;
    if (!watches[i].unconfigured) {
#if defined(CONFIG_RBOS_SATURATION_FIXTURE)
      if (pin == RBOS_FIXTURE_PIN) rbos_fixture_disconnect();
#endif
      nrfx_gpiote_trigger_disable(watches[i].instance, pin);
      if (nrfx_gpiote_pin_uninit(watches[i].instance, pin)) { irq_unlock(key); return RBOS_IO_ERROR; }
      watches[i].unconfigured = true;
    }
    if (nrfx_gpiote_channel_free(watches[i].instance, watches[i].channel))
      { irq_unlock(key); return RBOS_IO_ERROR; }
    watches[i].active = false;
    if (watches[i].edges) {
      uint32_t local_pin = pin;
      NRF_GPIO_Type *port = nrf_gpio_pin_port_decode(&local_pin);
      port->PIN_CNF[local_pin] = watches[i].previous;
    } else nrf_gpio_cfg_default(pin);
    irq_unlock(key);
    return RBOS_OK;
  }
  irq_unlock(key);
  return RBOS_IO_ERROR;
}

bool rbos_nrf_event_take(void *context, struct rbos_event *event)
{
  (void)context;
  return rbos_event_take(event);
}

void rbos_nrf_event_stats(void *context, struct rbos_event_stats *stats)
{
  (void)context;
  rbos_event_snapshot(stats);
}
