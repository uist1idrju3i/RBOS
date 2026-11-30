#include "rbos/bindings.h"
#include "rbos/native.h"
#include "rbos/gpio.h"
#include "rbos/button.h"
#include "rbos/pwm.h"
#include "rbos/uart.h"
#include "rbos/i2c.h"
#include "rbos/spi.h"
#include "rbos/storage.h"
#include "rbos/rng.h"
#include "rbos/clock.h"
#include "rbos/power.h"
#include "rbos/nfc.h"
#include "rbos/ble.h"

static const struct rbos_backend *device;
static mrbc_func_t task_run;

static void run_task(mrbc_vm *vm, mrbc_value v[], int argc)
{
  rbos_button_reap();
  rbos_pwm_service();
  rbos_uart_service();
  rbos_i2c_service();
  rbos_spi_service();
  rbos_nfc_service();
  rbos_ble_service();
  task_run(vm, v, argc);
}

static void temperature_read(mrbc_vm *vm, mrbc_value v[], int argc)
{
  if (!rbos_require_argc(vm, argc, 0, 0) ||
      !MRBC_KW_END() ||
      !rbos_require_type(vm, &v[0], MRBC_TT_CLASS)) return;
#if MRBC_USE_FLOAT
  if (!device || !device->temperature_read) {
    rbos_require_status(vm, RBOS_IO_ERROR);
    return;
  }
  int32_t quarter_celsius;
  if (!rbos_require_status(vm, device->temperature_read(device->context, &quarter_celsius))) return;
  SET_FLOAT_RETURN((mrbc_float_t)quarter_celsius / 4);
#else
  mrbc_raise(vm, MRBC_CLASS(NotImplementedError), "Temperature requires Float");
#endif
}

static void temperature_new(mrbc_vm *vm, mrbc_value v[], int argc)
{
  mrbc_raise(vm, MRBC_CLASS(TypeError), "Temperature cannot be instantiated");
}

void rbos_define_classes(const struct rbos_backend *backend)
{
  device = backend;
  mrbc_class *cls = mrbc_define_class(NULL, "Temperature", NULL);
  mrbc_define_method(NULL, cls, "read", temperature_read);
  mrbc_define_method(NULL, cls, "new", temperature_new);
  rbos_adc_define(backend);
  rbos_gpio_define(backend);
  rbos_button_define(backend);
  rbos_pwm_define(backend);
  rbos_uart_define(backend);
  rbos_i2c_define(backend);
  rbos_spi_define(backend);
  rbos_storage_define(backend);
  rbos_rng_define(backend);
  rbos_clock_define(backend);
  rbos_power_define(backend);
  rbos_nfc_define(backend);
  rbos_ble_define(backend);
  mrbc_class *task = mrbc_get_class_by_name("Task");
  mrbc_method run;
  if (task && mrbc_find_method(&run, task, mrbc_str_to_symid("run")) &&
      run.c_func && run.func != run_task) {
    task_run = run.func;
    mrbc_define_method(NULL, task, mrbc_symid_to_str(run.sym_id), run_task);
  }
}
