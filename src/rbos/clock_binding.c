#include "rbos/clock.h"
#include "rbos/native.h"

static const struct rbos_backend *device;
static mrbc_class *clock_class;

static void monotonic(mrbc_vm *vm, mrbc_value v[], int argc, unsigned divisor)
{
  if (!rbos_require_argc(vm, argc, 0, 0) || !MRBC_KW_END() ||
      !rbos_require_type(vm, &v[0], MRBC_TT_CLASS)) return;
  if (v[0].cls != clock_class) {
    mrbc_raise(vm, MRBC_CLASS(TypeError), "Expected Clock class");
    return;
  }
#if MRBC_USE_FLOAT == 2
  if (!device || !device->monotonic_us) {
    rbos_require_status(vm, RBOS_UNSUPPORTED);
    return;
  }
  SET_FLOAT_RETURN((mrbc_float_t)(device->monotonic_us(device->context) / divisor));
#else
  mrbc_raise(vm, MRBC_CLASS(NotImplementedError), "Clock requires double precision Float");
#endif
}

static void monotonic_ms(mrbc_vm *vm, mrbc_value v[], int argc)
{
  monotonic(vm, v, argc, 1000);
}

static void monotonic_us(mrbc_vm *vm, mrbc_value v[], int argc)
{
  monotonic(vm, v, argc, 1);
}

static void clock_new(mrbc_vm *vm, mrbc_value v[], int argc)
{
  mrbc_raise(vm, MRBC_CLASS(TypeError), "Clock cannot be instantiated");
}

void rbos_clock_define(const struct rbos_backend *backend)
{
  device = backend;
  clock_class = mrbc_define_class(NULL, "Clock", NULL);
  mrbc_define_method(NULL, clock_class, "new", clock_new);
  mrbc_define_method(NULL, clock_class, "monotonic_ms", monotonic_ms);
  mrbc_define_method(NULL, clock_class, "monotonic_us", monotonic_us);
}
