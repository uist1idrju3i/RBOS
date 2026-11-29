#include <haly/nrfy_pwm.h>
#include "pwm.h"
#include "pwm_policy.h"

static struct {
  NRF_GPIO_Type *port;
  uint32_t local_pin, saved_cnf;
  bool saved_out, running, stopping;
  uint16_t period, pulse;
} output;

static uint16_t dma_value __aligned(4);

bool rbos_nrf_pwm_busy(void)
{
  return output.running || output.stopping;
}

enum rbos_status rbos_nrf_pwm_validate(void *context, uint32_t pin)
{
  (void)context;
  return pin == RBOS_PWM_PIN ? RBOS_OK : RBOS_RESERVED_PIN;
}

enum rbos_status rbos_nrf_pwm_open(void *context, uint32_t pin)
{
  if (rbos_nrf_pwm_validate(context, pin) != RBOS_OK) return RBOS_RESERVED_PIN;
  if (output.port || nrf_pwm_enable_check(RBOS_PWM_INSTANCE)) return RBOS_BUSY;
  output.local_pin = pin;
  output.port = nrf_gpio_pin_port_decode(&output.local_pin);
  output.saved_cnf = output.port->PIN_CNF[output.local_pin];
  output.saved_out = nrf_gpio_pin_out_read(pin);
  output.period = output.pulse = 0;
  nrf_gpio_pin_clear(pin);
  nrf_gpio_cfg_output(pin);
  return RBOS_OK;
}

static void start_output(void)
{
  if (!output.period || !output.pulse) {
    nrf_gpio_pin_clear(RBOS_PWM_PIN);
  } else if (output.pulse == output.period) {
    nrf_gpio_pin_set(RBOS_PWM_PIN);
  } else {
    dma_value = 0x8000u | output.pulse;
    const nrf_pwm_sequence_t sequence = { .values.p_common = &dma_value, .length = 1 };
    nrf_gpio_pin_clear(RBOS_PWM_PIN);
    nrf_pwm_configure(RBOS_PWM_INSTANCE, NRF_PWM_CLK_1MHz, NRF_PWM_MODE_UP, output.period);
    nrf_pwm_decoder_set(RBOS_PWM_INSTANCE, NRF_PWM_LOAD_COMMON, NRF_PWM_STEP_AUTO);
    nrfy_pwm_sequence_set(RBOS_PWM_INSTANCE, 0, &sequence);
    nrfy_pwm_sequence_set(RBOS_PWM_INSTANCE, 1, &sequence);
    nrf_pwm_loop_set(RBOS_PWM_INSTANCE, 1);
    nrf_pwm_shorts_set(RBOS_PWM_INSTANCE, NRF_PWM_SHORT_LOOPSDONE_SEQSTART0_MASK);
    nrf_pwm_pin_set(RBOS_PWM_INSTANCE, 0, RBOS_PWM_PIN);
    nrf_pwm_event_clear(RBOS_PWM_INSTANCE, NRF_PWM_EVENT_STOPPED);
    nrf_pwm_enable(RBOS_PWM_INSTANCE);
    nrfy_pwm_start(RBOS_PWM_INSTANCE, 0, false);
    output.running = true;
  }
}

static void stop_output(void)
{
  nrf_pwm_shorts_set(RBOS_PWM_INSTANCE, 0);
  nrfy_pwm_abort(RBOS_PWM_INSTANCE, false);
  output.stopping = true;
}

enum rbos_status rbos_nrf_pwm_set(void *context, uint16_t period, uint16_t pulse)
{
  (void)context;
  if (!output.port || pulse > period) return RBOS_IO_ERROR;
  if (period == output.period && pulse == output.pulse) return RBOS_OK;
  output.period = period;
  output.pulse = pulse;
  if (!output.stopping) {
    if (output.running) stop_output();
    else start_output();
  }
  return RBOS_OK;
}

bool rbos_nrf_pwm_service(void *context, bool closing)
{
  (void)context;
  if (!output.port) return true;
  if (closing && output.running && !output.stopping) stop_output();
  if (output.stopping) {
    if (!nrf_pwm_event_check(RBOS_PWM_INSTANCE, NRF_PWM_EVENT_STOPPED)) return false;
    nrf_pwm_disable(RBOS_PWM_INSTANCE);
    nrf_pwm_pin_set(RBOS_PWM_INSTANCE, 0, NRF_PWM_PIN_NOT_CONNECTED);
    output.running = output.stopping = false;
    if (!closing) start_output();
  }
  if (closing) {
    nrf_gpio_pin_clear(RBOS_PWM_PIN);
    output.port->PIN_CNF[output.local_pin] = output.saved_cnf;
    if (output.saved_out) nrf_gpio_pin_set(RBOS_PWM_PIN);
    output.port = NULL;
  }
  return closing;
}
