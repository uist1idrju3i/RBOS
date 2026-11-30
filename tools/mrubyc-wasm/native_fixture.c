#include "rbos/native.h"
#include "backend.h"
#include "rbos/bindings.h"

extern const uint8_t rbos_adc_lifetime_worker[];
static mrbc_tcb *adc_worker;
extern const uint8_t rbos_button_lifetime_worker[];
static mrbc_tcb *button_worker;
extern const uint8_t rbos_peripherals_fixture[];
static mrbc_tcb *peripherals_worker;

static void peripherals_spawn(mrbc_vm *vm, mrbc_value v[], int argc)
{
  if (peripherals_worker) { mrbc_raise(vm, MRBC_CLASS(RuntimeError), "Peripheral worker exists"); return; }
  peripherals_worker = mrbc_create_task(rbos_peripherals_fixture, NULL);
  if (!peripherals_worker) { mrbc_raise(vm, MRBC_CLASS(RuntimeError), "Peripheral worker failed"); return; }
  SET_NIL_RETURN();
}

static void peripherals_delete(mrbc_vm *vm, mrbc_value v[], int argc)
{
  if (!peripherals_worker) { mrbc_raise(vm, MRBC_CLASS(RuntimeError), "Peripheral worker missing"); return; }
  mrbc_terminate_task(peripherals_worker);
  mrbc_vm_end(&peripherals_worker->vm);
  mrbc_delete_task(peripherals_worker);
  mrbc_raw_free(peripherals_worker);
  peripherals_worker = NULL;
  SET_NIL_RETURN();
}

static void button_spawn(mrbc_vm *vm, mrbc_value v[], int argc)
{
  if (button_worker) { mrbc_raise(vm, MRBC_CLASS(RuntimeError), "Button worker exists"); return; }
  button_worker = mrbc_create_task(rbos_button_lifetime_worker, NULL);
  if (!button_worker) { mrbc_raise(vm, MRBC_CLASS(RuntimeError), "Button worker failed"); return; }
  SET_INT_RETURN(button_worker->vm.vm_id);
}

static void button_delete(mrbc_vm *vm, mrbc_value v[], int argc)
{
  if (!button_worker) { mrbc_raise(vm, MRBC_CLASS(RuntimeError), "Button worker missing"); return; }
  if (button_worker->state != TASKSTATE_DORMANT) {
    mrbc_terminate_task(button_worker);
    mrbc_vm_end(&button_worker->vm);
  }
  mrbc_delete_task(button_worker);
  mrbc_raw_free(button_worker);
  button_worker = NULL;
  SET_NIL_RETURN();
}

static void button_edge(mrbc_vm *vm, mrbc_value v[], int argc)
{
  mrbc_int_t pin, level, generation;
  if (!rbos_require_argc(vm, argc, 3, 3) ||
      !rbos_require_integer(vm, &v[1], 0, 95, &pin) ||
      !rbos_require_integer(vm, &v[2], 0, 1, &level) ||
      !rbos_require_integer(vm, &v[3], 0, INT32_MAX, &generation)) return;
  rbos_wasm_button_edge(pin, level, generation);
  SET_NIL_RETURN();
}

static void button_generation(mrbc_vm *vm, mrbc_value v[], int argc)
{
  mrbc_int_t pin;
  if (!rbos_require_argc(vm, argc, 1, 1) || !rbos_require_integer(vm, &v[1], 0, 95, &pin)) return;
  SET_INT_RETURN(rbos_wasm_button_generation(pin));
}

static void event_fill(mrbc_vm *vm, mrbc_value v[], int argc)
{
  rbos_wasm_event_fill();
  SET_NIL_RETURN();
}

static void gpio_status(mrbc_vm *vm, mrbc_value v[], int argc)
{
  mrbc_int_t status;
  if (!rbos_require_argc(vm, argc, 1, 1) || !rbos_require_integer(vm, &v[1], 0, 7, &status)) return;
  rbos_wasm_gpio_status(status);
  SET_NIL_RETURN();
}

static void gpio_calls(mrbc_vm *vm, mrbc_value v[], int argc)
{
  SET_INT_RETURN(rbos_wasm_gpio_calls());
}

static void gpio_level(mrbc_vm *vm, mrbc_value v[], int argc)
{
  mrbc_int_t pin, level;
  if (!rbos_require_argc(vm, argc, 2, 2) ||
      !rbos_require_integer(vm, &v[1], 0, 95, &pin) ||
      !rbos_require_integer(vm, &v[2], 0, 1, &level)) return;
  rbos_wasm_gpio_level(pin, level);
  SET_NIL_RETURN();
}

static void gpio_mode(mrbc_vm *vm, mrbc_value v[], int argc)
{
  mrbc_int_t pin;
  if (!rbos_require_argc(vm, argc, 1, 1) || !rbos_require_integer(vm, &v[1], 0, 95, &pin)) return;
  SET_INT_RETURN(rbos_wasm_gpio_mode(pin));
}

static void gpio_edge(mrbc_vm *vm, mrbc_value v[], int argc)
{
  mrbc_int_t level, ms;
  if (!rbos_require_argc(vm, argc, 2, 2) ||
      !rbos_require_integer(vm, &v[1], 0, 1, &level) ||
      !rbos_require_integer(vm, &v[2], 0, INT32_MAX, &ms)) return;
  rbos_wasm_gpio_edge(level, ms);
  SET_NIL_RETURN();
}

static void adc_done(mrbc_vm *vm, mrbc_value v[], int argc)
{
  SET_BOOL_RETURN(adc_worker && adc_worker->state == TASKSTATE_DORMANT);
}

static void adc_active(mrbc_vm *vm, mrbc_value v[], int argc)
{
  SET_BOOL_RETURN(rbos_wasm_adc_active());
}

static void adc_time(mrbc_vm *vm, mrbc_value v[], int argc)
{
  const struct rbos_backend *backend = rbos_wasm_backend();
  SET_INT_RETURN(backend->uptime_ms(backend->context));
}

static void adc_spawn(mrbc_vm *vm, mrbc_value v[], int argc)
{
  if (!rbos_require_argc(vm, argc, 0, 0)) return;
  if (adc_worker) {
    mrbc_raise(vm, MRBC_CLASS(RuntimeError), "ADC fixture worker still exists");
    return;
  }
  adc_worker = mrbc_create_task(rbos_adc_lifetime_worker, NULL);
  if (!adc_worker) {
    mrbc_raise(vm, MRBC_CLASS(RuntimeError), "ADC fixture worker creation failed");
    return;
  }
  SET_INT_RETURN(adc_worker->vm.vm_id);
}

static void adc_delete(mrbc_vm *vm, mrbc_value v[], int argc)
{
  if (!rbos_require_argc(vm, argc, 0, 0)) return;
  if (!adc_worker) {
    mrbc_raise(vm, MRBC_CLASS(RuntimeError), "ADC fixture worker missing");
    return;
  }
  if (adc_worker->state != TASKSTATE_DORMANT) {
    mrbc_terminate_task(adc_worker);
    mrbc_vm_end(&adc_worker->vm);
  }
  mrbc_delete_task(adc_worker);
  mrbc_raw_free(adc_worker);
  adc_worker = NULL;
  SET_NIL_RETURN();
}

static void adc_configure(mrbc_vm *vm, mrbc_value v[], int argc)
{
  mrbc_int_t raw, status, delay, stop;
  if (!rbos_require_argc(vm, argc, 4, 4) || !MRBC_KW_END() ||
      !rbos_require_integer(vm, &v[1], INT32_MIN, INT32_MAX, &raw) ||
      !rbos_require_integer(vm, &v[2], RBOS_OK, RBOS_TIMEOUT, &status) ||
      !rbos_require_integer(vm, &v[3], 0, 10000, &delay) ||
      !rbos_require_integer(vm, &v[4], 0, 10000, &stop)) return;
  rbos_wasm_adc_configure(raw, status, delay, stop);
  SET_NIL_RETURN();
}

static void adc_calls(mrbc_vm *vm, mrbc_value v[], int argc)
{
  if (!rbos_require_argc(vm, argc, 0, 0)) return;
  SET_INT_RETURN(rbos_wasm_adc_calls());
}

static void adc_input(mrbc_vm *vm, mrbc_value v[], int argc)
{
  if (!rbos_require_argc(vm, argc, 0, 0)) return;
  SET_INT_RETURN(rbos_wasm_adc_input());
}

static void adc_pin(mrbc_vm *vm, mrbc_value v[], int argc)
{
  if (!rbos_require_argc(vm, argc, 0, 0)) return;
  SET_INT_RETURN(rbos_wasm_adc_pin());
}

static void adc_service(mrbc_vm *vm, mrbc_value v[], int argc)
{
  if (!rbos_require_argc(vm, argc, 0, 0)) return;
  rbos_bindings_service();
  SET_NIL_RETURN();
}

static void temperature_configure(mrbc_vm *vm, mrbc_value v[], int argc)
{
  mrbc_int_t value, status;
  if (!rbos_require_argc(vm, argc, 2, 2) ||
      !rbos_require_integer(vm, &v[1], INT32_MIN, INT32_MAX, &value) ||
      !rbos_require_integer(vm, &v[2], RBOS_OK, RBOS_TIMEOUT + 1, &status)) return;
  rbos_wasm_temperature_configure(value, (enum rbos_status)status);
  SET_NIL_RETURN();
}

static void temperature_available(mrbc_vm *vm, mrbc_value v[], int argc)
{
  mrbc_int_t available;
  if (!rbos_require_argc(vm, argc, 1, 1) ||
      !rbos_require_integer(vm, &v[1], 0, 1, &available)) return;
  rbos_wasm_temperature_available(available);
  SET_NIL_RETURN();
}

static void temperature_calls(mrbc_vm *vm, mrbc_value v[], int argc)
{
  if (!rbos_require_argc(vm, argc, 0, 0)) return;
  SET_INT_RETURN(rbos_wasm_temperature_calls());
}

static void memory_used(mrbc_vm *vm, mrbc_value v[], int argc)
{
  if (!rbos_require_argc(vm, argc, 0, 0)) return;
  struct MRBC_ALLOC_STATISTICS stats;
  mrbc_alloc_statistics(&stats);
  SET_INT_RETURN(stats.used);
}

static enum rbos_status status;
static unsigned int calls;

static enum rbos_status fake_read(mrbc_int_t input, mrbc_int_t *output)
{
  ++calls;
  if (status == RBOS_OK) *output = input;
  return status;
}

static void sample(mrbc_vm *vm, mrbc_value v[], int argc)
{
  mrbc_int_t input, output;
  if (!rbos_require_argc(vm, argc, 1, 1) ||
      !rbos_require_integer(vm, &v[1], -100, 100, &input)) return;
  if (!rbos_require_status(vm, fake_read(input, &output))) return;
  SET_INT_RETURN(output);
}

static void set_failure(mrbc_vm *vm, mrbc_value v[], int argc)
{
  mrbc_int_t input;
  if (!rbos_require_argc(vm, argc, 1, 1) ||
      !rbos_require_integer(vm, &v[1], 0, 4, &input)) return;
  status = (enum rbos_status)input;
  SET_NIL_RETURN();
}

static void call_count(mrbc_vm *vm, mrbc_value v[], int argc)
{
  if (!rbos_require_argc(vm, argc, 0, 0)) return;
  SET_INT_RETURN(calls);
}

static void optional(mrbc_vm *vm, mrbc_value v[], int argc)
{
  if (!rbos_require_argc(vm, argc, 0, 1)) return;
  SET_INT_RETURN(argc);
}

static void echo(mrbc_vm *vm, mrbc_value v[], int argc)
{
  if (!rbos_require_argc(vm, argc, 1, 1)) return;
  rbos_return_borrowed(&v[0], &v[1]);
}

static void itself(mrbc_vm *vm, mrbc_value v[], int argc)
{
  if (!rbos_require_argc(vm, argc, 0, 0)) return;
  rbos_return_borrowed(&v[0], &v[0]);
}

static void fresh(mrbc_vm *vm, mrbc_value v[], int argc)
{
  if (!rbos_require_argc(vm, argc, 0, 0)) return;
  mrbc_value string = mrbc_string_new_cstr(vm, "native");
  if (!string.string) return;
  rbos_return_owned(&v[0], string);
}

static void ownership(mrbc_vm *vm, mrbc_value v[], int argc)
{
  if (!rbos_require_argc(vm, argc, 0, 0)) return;
  struct MRBC_ALLOC_STATISTICS before, after;
  mrbc_alloc_statistics(&before);
  for (int i = 0; i < 500; ++i) {
    mrbc_value string = mrbc_string_new_cstr(vm, "native");
    mrbc_value array = mrbc_array_new(vm, 0);
    if (!string.string || !array.array) return;
    mrbc_value slot = mrbc_nil_value();
    rbos_return_owned(&slot, array);
    rbos_return_borrowed(&slot, &string);
    rbos_return_borrowed(&slot, &slot);
    mrbc_decref(&slot);
    mrbc_decref(&string);
  }
  mrbc_alloc_statistics(&after);
  if (before.used != after.used) {
    mrbc_raise(vm, MRBC_CLASS(RuntimeError), "Native reference leak");
    return;
  }
  SET_TRUE_RETURN();
}

static void backend_calls(mrbc_vm *vm, mrbc_value v[], int argc)
{
  SET_INT_RETURN(rbos_wasm_backend_calls());
}

static void pwm_period(mrbc_vm *vm, mrbc_value v[], int argc) { SET_INT_RETURN(rbos_wasm_pwm_period()); }
static void uart_baud(mrbc_vm *vm, mrbc_value v[], int argc) { SET_INT_RETURN(rbos_wasm_uart_baud()); }

static void uart_clock(mrbc_vm *vm, mrbc_value v[], int argc)
{
  mrbc_int_t ms;
  if (!rbos_require_argc(vm, argc, 1, 1) || !MRBC_KW_END() ||
      !rbos_require_integer(vm, &v[1], -1, 1000, &ms)) return;
  rbos_wasm_uart_clock(ms);
  SET_NIL_RETURN();
}

static void uart_control(mrbc_vm *vm, mrbc_value v[], int argc)
{
  mrbc_int_t hold_tx, hold_close;
  if (!rbos_require_argc(vm, argc, 2, 2) || !MRBC_KW_END() ||
      !rbos_require_integer(vm, &v[1], 0, 1, &hold_tx) ||
      !rbos_require_integer(vm, &v[2], 0, 1, &hold_close)) return;
  rbos_wasm_uart_control(hold_tx, hold_close);
  SET_NIL_RETURN();
}
static void clock_set_us(mrbc_vm *vm, mrbc_value v[], int argc)
{
  mrbc_int_t seconds, us;
  if (!rbos_require_argc(vm, argc, 2, 2) || !MRBC_KW_END() ||
      !rbos_require_integer(vm, &v[1], 0, INT32_MAX, &seconds) ||
      !rbos_require_integer(vm, &v[2], 0, 999999, &us)) return;
  rbos_wasm_clock_set_us((uint64_t)seconds * 1000000 + us);
  SET_NIL_RETURN();
}

static void rng_fail(mrbc_vm *vm, mrbc_value v[], int argc)
{
  mrbc_int_t fail;
  if (!rbos_require_argc(vm, argc, 1, 1) ||
      !rbos_require_integer(vm, &v[1], 0, 1, &fail)) return;
  rbos_wasm_rng_fail(fail != 0);
  SET_NIL_RETURN();
}

static void storage_control(mrbc_vm *vm, mrbc_value v[], int argc)
{
  mrbc_int_t action;
  if (!rbos_require_argc(vm, argc, 1, 1) || !MRBC_KW_END() ||
      !rbos_require_integer(vm, &v[1], 0, 3, &action)) return;
  rbos_wasm_storage_control(action);
  SET_NIL_RETURN();
}

static void pwm_pulse(mrbc_vm *vm, mrbc_value v[], int argc) { SET_INT_RETURN(rbos_wasm_pwm_pulse()); }
static void pwm_control(mrbc_vm *vm, mrbc_value v[], int argc)
{
  mrbc_int_t hold, status;
  if (!rbos_require_argc(vm, argc, 2, 2) ||
      !rbos_require_integer(vm, &v[1], 0, 1, &hold) ||
      !rbos_require_integer(vm, &v[2], 0, 7, &status)) return;
  rbos_wasm_pwm_control(hold != 0, status);
  SET_NIL_RETURN();
}

static void power_busy(mrbc_vm *vm, mrbc_value v[], int argc)
{
  mrbc_int_t busy;
  if (!rbos_require_argc(vm, argc, 1, 1) || !MRBC_KW_END() ||
      !rbos_require_integer(vm, &v[1], 0, 1, &busy)) return;
  rbos_wasm_system_off_busy(busy);
  SET_NIL_RETURN();
}

static void power_requests(mrbc_vm *vm, mrbc_value v[], int argc)
{
  if (!rbos_require_argc(vm, argc, 0, 0) || !MRBC_KW_END()) return;
  SET_INT_RETURN(rbos_wasm_system_off_requests());
}

static void nfc_payload(mrbc_vm *vm, mrbc_value v[], int argc)
{
  if (!rbos_require_argc(vm, argc, 0, 0) || !MRBC_KW_END()) return;
  uint16_t size;
  const uint8_t *data = rbos_wasm_nfc_ndef(&size);
  if (!data) { SET_NIL_RETURN(); return; }
  mrbc_value result = mrbc_string_new(vm, data, size);
  if (mrbc_type(result) == MRBC_TT_STRING) SET_RETURN(result);
}

static void nfc_fail(mrbc_vm *vm, mrbc_value v[], int argc)
{
  mrbc_int_t fail;
  if (!rbos_require_argc(vm, argc, 1, 1) || !MRBC_KW_END() ||
      !rbos_require_integer(vm, &v[1], 0, 1, &fail)) return;
  rbos_wasm_nfc_fail(fail != 0);
  SET_NIL_RETURN();
}

static void i2c_control(mrbc_vm *vm, mrbc_value v[], int argc)
{
  mrbc_int_t flags;
  if (!rbos_require_argc(vm, argc, 1, 1) ||
      !rbos_require_integer(vm, &v[1], 0, 7, &flags)) return;
  rbos_wasm_i2c_control(flags);
  SET_NIL_RETURN();
}

static void i2c_speed(mrbc_vm *vm, mrbc_value v[], int argc)
{
  SET_INT_RETURN(rbos_wasm_i2c_speed());
}

static void i2c_open(mrbc_vm *vm, mrbc_value v[], int argc)
{
  SET_BOOL_RETURN(rbos_wasm_i2c_open());
}

static void i2c_transfer_active(mrbc_vm *vm, mrbc_value v[], int argc)
{
  SET_BOOL_RETURN(rbos_wasm_i2c_transfer_active());
}

static void i2c_tx(mrbc_vm *vm, mrbc_value v[], int argc)
{
  uint16_t size;
  const uint8_t *data = rbos_wasm_i2c_tx(&size);
  rbos_return_owned(v, mrbc_string_new(vm, data, size));
}

static void spi_control(mrbc_vm *vm, mrbc_value v[], int argc)
{
  mrbc_int_t flags;
  if (!rbos_require_argc(vm, argc, 1, 1) ||
      !rbos_require_integer(vm, &v[1], 0, 7, &flags)) return;
  rbos_wasm_spi_control(flags);
  SET_NIL_RETURN();
}

static void spi_setup(mrbc_vm *vm, mrbc_value v[], int argc)
{
  uint8_t mode;
  bool lsb_first;
  uint32_t frequency = rbos_wasm_spi_setup(&mode, &lsb_first);
  SET_INT_RETURN(frequency * 8 + mode * 2 + lsb_first);
}

static void spi_open(mrbc_vm *vm, mrbc_value v[], int argc)
{
  SET_BOOL_RETURN(rbos_wasm_spi_open());
}

static void spi_transfer_active(mrbc_vm *vm, mrbc_value v[], int argc)
{
  SET_BOOL_RETURN(rbos_wasm_spi_transfer_active());
}

static void spi_tx(mrbc_vm *vm, mrbc_value v[], int argc)
{
  uint16_t size;
  const uint8_t *data = rbos_wasm_spi_tx(&size);
  rbos_return_owned(v, mrbc_string_new(vm, data, size));
}

static void ble_control(mrbc_vm *vm, mrbc_value v[], int argc)
{
  mrbc_int_t flags;
  if (!rbos_require_argc(vm, argc, 1, 1) || !MRBC_KW_END() ||
      !rbos_require_integer(vm, &v[1], 0, 31, &flags)) return;
  rbos_wasm_ble_control(flags);
  SET_NIL_RETURN();
}

static void ble_data(mrbc_vm *vm, mrbc_value v[], int argc)
{
  mrbc_int_t field;
  if (!rbos_require_argc(vm, argc, 1, 1) || !MRBC_KW_END() ||
      !rbos_require_integer(vm, &v[1], 0, 3, &field)) return;
  uint8_t size;
  const uint8_t *data = rbos_wasm_ble_data(field, &size);
  mrbc_value result = mrbc_string_new(vm, data, size);
  if (mrbc_type(result) == MRBC_TT_STRING) SET_RETURN(result);
}

void rbos_wasm_native_fixture_define(void)
{
  mrbc_class *cls = mrbc_define_class(NULL, "NativeFixture", NULL);
  mrbc_define_method(NULL, cls, "backend_calls", backend_calls);
  mrbc_define_method(NULL, cls, "pwm_period", pwm_period);
  mrbc_define_method(NULL, cls, "pwm_pulse", pwm_pulse);
  mrbc_define_method(NULL, cls, "pwm_control", pwm_control);
  mrbc_define_method(NULL, cls, "pwm_service", adc_service);
  mrbc_define_method(NULL, cls, "uart_baud", uart_baud);
  mrbc_define_method(NULL, cls, "uart_clock", uart_clock);
  mrbc_define_method(NULL, cls, "uart_control", uart_control);
  mrbc_define_method(NULL, cls, "storage_control", storage_control);
  mrbc_define_method(NULL, cls, "rng_fail", rng_fail);
  mrbc_define_method(NULL, cls, "clock_set_us", clock_set_us);
  mrbc_define_method(NULL, cls, "power_busy", power_busy);
  mrbc_define_method(NULL, cls, "power_requests", power_requests);
  mrbc_define_method(NULL, cls, "nfc_payload", nfc_payload);
  mrbc_define_method(NULL, cls, "nfc_fail", nfc_fail);
  mrbc_define_method(NULL, cls, "ble_control", ble_control);
  mrbc_define_method(NULL, cls, "i2c_control", i2c_control);
  mrbc_define_method(NULL, cls, "i2c_open", i2c_open);
  mrbc_define_method(NULL, cls, "i2c_transfer_active", i2c_transfer_active);
  mrbc_define_method(NULL, cls, "i2c_speed", i2c_speed);
  mrbc_define_method(NULL, cls, "i2c_tx", i2c_tx);
  mrbc_define_method(NULL, cls, "spi_control", spi_control);
  mrbc_define_method(NULL, cls, "spi_open", spi_open);
  mrbc_define_method(NULL, cls, "spi_transfer_active", spi_transfer_active);
  mrbc_define_method(NULL, cls, "spi_setup", spi_setup);
  mrbc_define_method(NULL, cls, "spi_tx", spi_tx);
  mrbc_define_method(NULL, cls, "ble_data", ble_data);
  mrbc_define_method(NULL, cls, "button_spawn", button_spawn);
  mrbc_define_method(NULL, cls, "peripherals_spawn", peripherals_spawn);
  mrbc_define_method(NULL, cls, "peripherals_delete", peripherals_delete);
  mrbc_define_method(NULL, cls, "button_delete", button_delete);
  mrbc_define_method(NULL, cls, "button_edge", button_edge);
  mrbc_define_method(NULL, cls, "button_generation", button_generation);
  mrbc_define_method(NULL, cls, "event_fill", event_fill);
  mrbc_define_method(NULL, cls, "gpio_status=", gpio_status);
  mrbc_define_method(NULL, cls, "gpio_calls", gpio_calls);
  mrbc_define_method(NULL, cls, "gpio_level", gpio_level);
  mrbc_define_method(NULL, cls, "gpio_mode", gpio_mode);
  mrbc_define_method(NULL, cls, "gpio_edge", gpio_edge);
  mrbc_define_method(NULL, cls, "adc_spawn", adc_spawn);
  mrbc_define_method(NULL, cls, "adc_delete", adc_delete);
  mrbc_define_method(NULL, cls, "adc_done", adc_done);
  mrbc_define_method(NULL, cls, "adc_active", adc_active);
  mrbc_define_method(NULL, cls, "adc_time", adc_time);
  mrbc_define_method(NULL, cls, "adc_configure", adc_configure);
  mrbc_define_method(NULL, cls, "adc_calls", adc_calls);
  mrbc_define_method(NULL, cls, "adc_input", adc_input);
  mrbc_define_method(NULL, cls, "adc_pin", adc_pin);
  mrbc_define_method(NULL, cls, "adc_service", adc_service);
  mrbc_define_method(NULL, cls, "temperature_configure", temperature_configure);
  mrbc_define_method(NULL, cls, "temperature_available=", temperature_available);
  mrbc_define_method(NULL, cls, "temperature_calls", temperature_calls);
  mrbc_define_method(NULL, cls, "memory_used", memory_used);
  mrbc_define_method(NULL, cls, "sample", sample);
  mrbc_define_method(NULL, cls, "failure=", set_failure);
  mrbc_define_method(NULL, cls, "calls", call_count);
  mrbc_define_method(NULL, cls, "optional", optional);
  mrbc_define_method(NULL, cls, "echo", echo);
  mrbc_define_method(NULL, cls, "itself", itself);
  mrbc_define_method(NULL, cls, "fresh", fresh);
  mrbc_define_method(NULL, cls, "ownership", ownership);
}
