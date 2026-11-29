#include <math.h>
#include "rbos/gpio.h"
#include "rbos/pwm.h"

#define DUTY_SCALE 1000000u

static const struct rbos_backend *device;
static mrbc_class *pwm_class;
static mrbc_value owner;
static const mrbc_tcb *owner_task;
static uint32_t pin, duty_ratio;
static uint16_t period_us;
static bool closing;
static mrbc_func_t task_run;

void rbos_pwm_service(void)
{
  if (mrbc_type(owner) != MRBC_TT_OBJECT) return;
  if (!closing && (owner.instance->ref_count == 1 || owner_task->state == TASKSTATE_DORMANT)) closing = true;
  if (device->pwm_service(device->context, closing) && closing) {
    rbos_gpio_unclaim(pin);
    mrbc_decref_empty(&owner);
    owner_task = NULL;
  }
}

static void run_task(mrbc_vm *vm, mrbc_value v[], int argc)
{
  rbos_pwm_service();
  task_run(vm, v, argc);
}

static bool number(mrbc_vm *vm, const mrbc_value *value, double *result)
{
  if (mrbc_type(*value) == MRBC_TT_INTEGER) *result = mrbc_integer(*value);
#if MRBC_USE_FLOAT
  else if (mrbc_type(*value) == MRBC_TT_FLOAT) *result = mrbc_float(*value);
#endif
  else {
    mrbc_raise(vm, MRBC_CLASS(TypeError), "Expected numeric PWM setting");
    return false;
  }
  return true;
}

static bool setting_range(mrbc_vm *vm)
{
  mrbc_raise(vm, MRBC_CLASS(RangeError), "PWM setting out of range");
  return false;
}

static bool frequency_value(mrbc_vm *vm, const mrbc_value *value, uint16_t *period)
{
  double hz;
  if (!number(vm, value, &hz)) return false;
  if (hz == 0) { *period = 0; return true; }
  if (!isfinite(hz) || hz < 1000000.0 / RBOS_PWM_PERIOD_MAX || hz > 1000000.0 / RBOS_PWM_PERIOD_MIN)
    return setting_range(vm);
  *period = (uint16_t)(1000000.0 / hz + 0.5);
  return true;
}

static bool duty_value(mrbc_vm *vm, const mrbc_value *value, uint32_t *ratio)
{
  double percent;
  if (!number(vm, value, &percent)) return false;
  if (!isfinite(percent) || percent < 0 || percent > 100) return setting_range(vm);
  *ratio = (uint32_t)(percent * (DUTY_SCALE / 100) + 0.5);
  return true;
}

static enum rbos_status apply(uint16_t period, uint32_t ratio)
{
  uint16_t pulse = ((uint64_t)period * ratio + DUTY_SCALE / 2) / DUTY_SCALE;
  enum rbos_status status = device->pwm_set(device->context, period, pulse);
  if (status == RBOS_OK) {
    period_us = period;
    duty_ratio = ratio;
  }
  return status;
}

static void pwm_new(mrbc_vm *vm, mrbc_value v[], int argc)
{
  if (!rbos_require_argc(vm, argc, 1, 1) || !rbos_require_type(vm, &v[0], MRBC_TT_CLASS)) return;
  if (v[0].cls != pwm_class) {
    mrbc_raise(vm, MRBC_CLASS(TypeError), "Expected PWM class");
    return;
  }
  MRBC_KW_ARG(frequency, freq, duty);
  uint16_t period = 0;
  uint32_t ratio = DUTY_SCALE / 2, output;
  bool valid = MRBC_KW_END();
  if (valid && MRBC_KW_ISVALID(frequency) && MRBC_KW_ISVALID(freq)) {
    mrbc_raise(vm, MRBC_CLASS(ArgumentError), "Specify frequency or freq, not both");
    valid = false;
  }
  if (valid && MRBC_KW_ISVALID(frequency)) valid = frequency_value(vm, &frequency, &period);
  if (valid && MRBC_KW_ISVALID(freq)) valid = frequency_value(vm, &freq, &period);
  if (valid && MRBC_KW_ISVALID(duty)) valid = duty_value(vm, &duty, &ratio);
  MRBC_KW_DELETE(frequency, freq, duty);
  if (!valid) return;
  if (!device || !device->pwm_validate || !device->pwm_open || !device->pwm_set || !device->pwm_service) {
    rbos_require_status(vm, RBOS_UNSUPPORTED);
    return;
  }
  if (!rbos_gpio_pin(vm, &v[1], &output) ||
      !rbos_require_status(vm, device->pwm_validate(device->context, output))) return;
  rbos_pwm_service();
  if (mrbc_type(owner) == MRBC_TT_OBJECT) {
    rbos_require_status(vm, RBOS_BUSY);
    return;
  }
  mrbc_value object = mrbc_instance_new(NULL, pwm_class, 0);
  if (!object.instance) {
    mrbc_raise(vm, MRBC_CLASS(NoMemoryError), "Cannot allocate PWM");
    return;
  }
  if (!rbos_gpio_claim_output(vm, output)) { mrbc_decref(&object); return; }
  if (!rbos_require_status(vm, device->pwm_open(device->context, output))) {
    rbos_gpio_unclaim(output);
    mrbc_decref(&object);
    return;
  }
  owner = object;
  owner_task = mrbc_get_tcb(vm);
  pin = output;
  closing = false;
  if (!rbos_require_status(vm, apply(period, ratio))) {
    closing = true;
    rbos_pwm_service();
    return;
  }
  rbos_return_borrowed(&v[0], &owner);
}

static bool pwm_receiver(mrbc_vm *vm, const mrbc_value *value)
{
  if (mrbc_type(*value) == MRBC_TT_OBJECT && value->instance->cls == pwm_class) return true;
  mrbc_raise(vm, MRBC_CLASS(TypeError), "Expected PWM instance");
  return false;
}

static bool owns_output(mrbc_vm *vm, const mrbc_value *value)
{
  return !closing && mrbc_type(owner) == MRBC_TT_OBJECT && owner.instance == value->instance &&
         owner_task == mrbc_get_tcb(vm);
}

enum setting { FREQUENCY, PERIOD, DUTY, PULSE };

static void set(mrbc_vm *vm, mrbc_value v[], int argc, enum setting setting)
{
  if (!rbos_require_argc(vm, argc, 1, 1) || !MRBC_KW_END() || !pwm_receiver(vm, &v[0])) return;
  uint16_t period = period_us;
  uint32_t ratio = duty_ratio;
  mrbc_int_t micros = 0;
  switch (setting) {
  case FREQUENCY: if (!frequency_value(vm, &v[1], &period)) return; break;
  case DUTY: if (!duty_value(vm, &v[1], &ratio)) return; break;
  case PERIOD:
    if (!rbos_require_integer(vm, &v[1], 0, RBOS_PWM_PERIOD_MAX, &micros)) return;
    if (micros == 1) { setting_range(vm); return; }
    period = (uint16_t)micros;
    break;
  case PULSE: if (!rbos_require_integer(vm, &v[1], 0, INT32_MAX, &micros)) return; break;
  }
  if (!owns_output(vm, &v[0]) || (setting == PULSE && !period)) {
    mrbc_raise(vm, MRBC_CLASS(RuntimeError), "PWM is closed, belongs to another task, or has no active period");
    return;
  }
  if (setting == PULSE)
    ratio = micros >= period ? DUTY_SCALE : ((uint64_t)micros * DUTY_SCALE + period / 2) / period;
  if (rbos_require_status(vm, apply(period, ratio))) SET_NIL_RETURN();
}

#define SET_METHOD(name, setting) \
  static void name(mrbc_vm *vm, mrbc_value v[], int argc) { set(vm, v, argc, setting); }
SET_METHOD(frequency, FREQUENCY)
SET_METHOD(period, PERIOD)
SET_METHOD(duty, DUTY)
SET_METHOD(pulse, PULSE)

static void close_pwm(mrbc_vm *vm, mrbc_value v[], int argc)
{
  if (!rbos_require_argc(vm, argc, 0, 0) || !MRBC_KW_END() || !pwm_receiver(vm, &v[0])) return;
  if (mrbc_type(owner) == MRBC_TT_OBJECT && owner.instance == v[0].instance &&
      owner_task != mrbc_get_tcb(vm)) {
    rbos_require_status(vm, RBOS_BUSY);
    return;
  }
  if (owns_output(vm, &v[0])) {
    closing = true;
    rbos_pwm_service();
  }
  SET_NIL_RETURN();
}

void rbos_pwm_define(const struct rbos_backend *backend)
{
  device = backend;
  mrbc_class *task = mrbc_get_class_by_name("Task");
  mrbc_method run;
  if (task && mrbc_find_method(&run, task, mrbc_str_to_symid("run")) &&
      run.c_func && run.func != run_task) {
    task_run = run.func;
    mrbc_define_method(NULL, task, mrbc_symid_to_str(run.sym_id), run_task);
  }
  pwm_class = mrbc_define_class(NULL, "PWM", NULL);
  mrbc_define_method(NULL, pwm_class, "new", pwm_new);
  mrbc_define_method(NULL, pwm_class, "frequency", frequency);
  mrbc_define_method(NULL, pwm_class, "period_us", period);
  mrbc_define_method(NULL, pwm_class, "duty", duty);
  mrbc_define_method(NULL, pwm_class, "pulse_width_us", pulse);
  mrbc_define_method(NULL, pwm_class, "close", close_pwm);
}
