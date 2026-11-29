#include "rbos/native.h"
#include "rbos/rng.h"

static const struct rbos_backend *device;
static mrbc_class *rng_class;

static void rng_bytes(mrbc_vm *vm, mrbc_value v[], int argc)
{
  mrbc_int_t size;
  if (!rbos_require_argc(vm, argc, 1, 1) || !MRBC_KW_END() ||
      !rbos_require_type(vm, &v[0], MRBC_TT_CLASS)) return;
  if (v[0].cls != rng_class) {
    mrbc_raise(vm, MRBC_CLASS(TypeError), "Expected RNG class");
    return;
  }
  if (!rbos_require_integer(vm, &v[1], 0, 256, &size)) return;
  if (size && (!device || !device->rng_bytes)) {
    rbos_require_status(vm, RBOS_UNSUPPORTED);
    return;
  }

  mrbc_string *string = mrbc_alloc(vm, sizeof(*string));
  uint8_t *data = string ? mrbc_alloc(vm, size + 1) : NULL;
  if (!data) {
    if (string) mrbc_free(vm, string);
    mrbc_raise(vm, MRBC_CLASS(NoMemoryError), "Cannot allocate RNG bytes");
    return;
  }
  enum rbos_status status = size ? device->rng_bytes(device->context, data, size) : RBOS_OK;
  if (status != RBOS_OK) {
    mrbc_free(vm, data);
    mrbc_free(vm, string);
    rbos_require_status(vm, status);
    return;
  }
  data[size] = 0;
  MRBC_INIT_OBJECT_HEADER(string, "ST");
  string->size = size;
  string->data = data;
  rbos_return_owned(v, mrbc_immediate_value(MRBC_TT_STRING, .string = string));
}

static void rng_new(mrbc_vm *vm, mrbc_value v[], int argc)
{
  mrbc_raise(vm, MRBC_CLASS(TypeError), "RNG cannot be instantiated");
}

void rbos_rng_define(const struct rbos_backend *backend)
{
  device = backend;
  rng_class = mrbc_define_class(NULL, "RNG", NULL);
  mrbc_define_method(NULL, rng_class, "new", rng_new);
  mrbc_define_method(NULL, rng_class, "bytes", rng_bytes);
}
