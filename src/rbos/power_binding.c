#include "rbos/power.h"

static const struct rbos_backend *device;
static mrbc_class *power_class;
static mrbc_vm *system_vm;

static void system_off(mrbc_vm *vm, mrbc_value v[], int argc)
{
  if (!rbos_require_argc(vm, argc, 0, 0) ||
      !rbos_require_type(vm, &v[0], MRBC_TT_CLASS)) return;
  if (v[0].cls != power_class) {
    mrbc_raise(vm, MRBC_CLASS(TypeError), "Expected Power class");
    return;
  }
  MRBC_KW_ARG(wake);
  bool valid = MRBC_KW_END();
  if (valid && !MRBC_KW_ISVALID(wake)) {
    mrbc_raise(vm, MRBC_CLASS(ArgumentError), "wake is required");
    valid = false;
  }
  if (valid) valid = rbos_require_type(vm, &wake, MRBC_TT_SYMBOL);
  if (valid && wake.sym_id != mrbc_str_to_symid("button0")) {
    mrbc_raise(vm, MRBC_CLASS(ArgumentError), "Only :button0 supports System OFF wake");
    valid = false;
  }
  MRBC_KW_DELETE(wake);
  if (!valid) return;
  if (!device || !device->system_off) {
    rbos_require_status(vm, RBOS_UNSUPPORTED);
    return;
  }
  if (vm != system_vm) {
    mrbc_raise(vm, MRBC_CLASS(RuntimeError), "System OFF requires the system task");
    return;
  }
  if (rbos_require_status(vm, device->system_off(device->context))) SET_NIL_RETURN();
}

static void power_new(mrbc_vm *vm, mrbc_value v[], int argc)
{
  mrbc_raise(vm, MRBC_CLASS(TypeError), "Power cannot be instantiated");
}

void rbos_power_define(const struct rbos_backend *backend)
{
  device = backend;
  system_vm = NULL;
  power_class = mrbc_define_class(NULL, "Power", NULL);
  mrbc_define_method(NULL, power_class, "new", power_new);
  mrbc_define_method(NULL, power_class, "system_off", system_off);
}

void rbos_power_set_system_vm(mrbc_vm *vm)
{
  system_vm = vm;
}
