#include <string.h>
#include "rbos/native.h"
#include "rbos/storage.h"

#define STORAGE_FORMAT 1
static const struct rbos_backend *device;
static mrbc_class *storage_class;

static bool receiver(mrbc_vm *vm, mrbc_value *self)
{
  if (!rbos_require_type(vm, self, MRBC_TT_CLASS)) return false;
  if (self->cls == storage_class) return true;
  mrbc_raise(vm, MRBC_CLASS(TypeError), "Expected Storage class");
  return false;
}

static enum rbos_status status(void)
{
  if (!device || !device->storage_status || !device->storage_read || !device->storage_write)
    return RBOS_UNSUPPORTED;
  return device->storage_status(device->context);
}

static bool ready(mrbc_vm *vm)
{
  enum rbos_status state = status();
  return rbos_require_status(vm, state == RBOS_PENDING ? RBOS_BUSY : state);
}

static bool key_arg(mrbc_vm *vm, mrbc_value v[], int argc, int expected, mrbc_int_t *key)
{
  return rbos_require_argc(vm, argc, expected, expected) && MRBC_KW_END() && receiver(vm, &v[0]) &&
    rbos_require_integer(vm, &v[1], 0, RBOS_STORAGE_KEYS - 1, key);
}

static void storage_read(mrbc_vm *vm, mrbc_value v[], int argc)
{
  mrbc_int_t key;
  if (!key_arg(vm, v, argc, 1, &key) || !ready(vm)) return;
  uint8_t record[RBOS_STORAGE_RECORD_MAX], size;
  if (!rbos_require_status(vm, device->storage_read(device->context, (uint8_t)key, record, &size))) return;
  if (!size) { SET_NIL_RETURN(); return; }
  if (size > sizeof(record) || record[0] != STORAGE_FORMAT) {
    rbos_require_status(vm, RBOS_IO_ERROR);
    return;
  }
  mrbc_string *string = mrbc_alloc(vm, sizeof(*string));
  uint8_t *data = string ? mrbc_alloc(vm, size) : NULL;
  if (!data) {
    if (string) mrbc_free(vm, string);
    mrbc_raise(vm, MRBC_CLASS(NoMemoryError), "Cannot allocate Storage value");
    return;
  }
  memcpy(data, record + 1, size - 1);
  data[size - 1] = 0;
  MRBC_INIT_OBJECT_HEADER(string, "ST");
  string->size = size - 1;
  string->data = data;
  rbos_return_owned(v, mrbc_immediate_value(MRBC_TT_STRING, .string = string));
}

static void storage_write(mrbc_vm *vm, mrbc_value v[], int argc)
{
  mrbc_int_t key;
  if (!key_arg(vm, v, argc, 2, &key) ||
      !rbos_require_type(vm, &v[2], MRBC_TT_STRING)) return;
  int count = mrbc_string_size(&v[2]);
  if (count > RBOS_STORAGE_VALUE_MAX) {
    mrbc_raise(vm, MRBC_CLASS(RangeError), "Storage value exceeds 24 bytes");
    return;
  }
  if (!ready(vm)) return;
  uint8_t record[RBOS_STORAGE_RECORD_MAX] = { STORAGE_FORMAT };
  memcpy(record + 1, mrbc_string_cstr(&v[2]), count);
  if (rbos_require_status(vm, device->storage_write(device->context, (uint8_t)key, record, count + 1)))
    rbos_return_borrowed(v, &v[2]);
}

static void storage_delete(mrbc_vm *vm, mrbc_value v[], int argc)
{
  mrbc_int_t key;
  if (!key_arg(vm, v, argc, 1, &key) || !ready(vm)) return;
  if (rbos_require_status(vm, device->storage_write(device->context, (uint8_t)key, NULL, 0)))
    SET_NIL_RETURN();
}

static void storage_ready(mrbc_vm *vm, mrbc_value v[], int argc)
{
  if (!rbos_require_argc(vm, argc, 0, 0) || !MRBC_KW_END() || !receiver(vm, &v[0])) return;
  enum rbos_status state = status();
  if (state == RBOS_PENDING) { SET_FALSE_RETURN(); }
  else if (rbos_require_status(vm, state)) { SET_TRUE_RETURN(); }
}

static void storage_new(mrbc_vm *vm, mrbc_value v[], int argc)
{
  mrbc_raise(vm, MRBC_CLASS(TypeError), "Storage cannot be instantiated");
}

void rbos_storage_define(const struct rbos_backend *backend)
{
  device = backend;
  storage_class = mrbc_define_class(NULL, "Storage", NULL);
  mrbc_define_method(NULL, storage_class, "new", storage_new);
  mrbc_define_method(NULL, storage_class, "[]", storage_read);
  mrbc_define_method(NULL, storage_class, "[]=", storage_write);
  mrbc_define_method(NULL, storage_class, "delete", storage_delete);
  mrbc_define_method(NULL, storage_class, "ready?", storage_ready);
}
