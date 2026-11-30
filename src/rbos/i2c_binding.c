#include <string.h>
#include "rbos/i2c.h"
#include "rbos/native.h"

extern const uint8_t rbos_i2c_bytecode[];
static const struct rbos_backend *device;
static mrbc_class *i2c_class;
static mrbc_value owner;
static const mrbc_tcb *owner_task;
static uint32_t started;
static uint16_t read_count;
static bool pending, reading;

static void release(void)
{
  device->i2c_close();
  pending = false;
  mrbc_decref_empty(&owner);
  owner_task = NULL;
}

void rbos_i2c_service(void)
{
  if (owner_task && (owner_task->state == TASKSTATE_DORMANT || owner.instance->ref_count == 1))
    release();
}

static void i2c_new(mrbc_vm *vm, mrbc_value v[], int argc)
{
  if (!rbos_require_argc(vm, argc, 0, 1) || !rbos_require_type(vm, &v[0], MRBC_TT_CLASS)) return;
  if (v[0].cls != i2c_class) {
    mrbc_raise(vm, MRBC_CLASS(TypeError), "Expected I2C class");
    return;
  }
  MRBC_KW_ARG(frequency, freq);
  mrbc_int_t unit, speed = 100000;
  bool valid = MRBC_KW_END();
  if (valid && argc && mrbc_type(v[1]) != MRBC_TT_NIL)
    valid = rbos_require_integer(vm, &v[1], 21, 21, &unit);
  if (valid && MRBC_KW_ISVALID(frequency) && MRBC_KW_ISVALID(freq)) {
    mrbc_raise(vm, MRBC_CLASS(ArgumentError), "Specify frequency or freq, not both");
    valid = false;
  }
  if (valid && MRBC_KW_ISVALID(frequency))
    valid = rbos_require_integer(vm, &frequency, 100000, 400000, &speed);
  if (valid && MRBC_KW_ISVALID(freq))
    valid = rbos_require_integer(vm, &freq, 100000, 400000, &speed);
  MRBC_KW_DELETE(frequency, freq);
  if (!valid) return;
  if (speed != 100000 && speed != 400000) {
    mrbc_raise(vm, MRBC_CLASS(RangeError), "Unsupported I2C frequency");
    return;
  }
  if (!device || !device->uptime_ms || !device->i2c_open || !device->i2c_start ||
      !device->i2c_poll || !device->i2c_close) {
    rbos_require_status(vm, RBOS_UNSUPPORTED);
    return;
  }
  rbos_i2c_service();
  if (owner_task) {
    rbos_require_status(vm, RBOS_BUSY);
    return;
  }
  mrbc_value object = mrbc_instance_new(NULL, i2c_class, 0);
  if (!object.instance) {
    mrbc_raise(vm, MRBC_CLASS(NoMemoryError), "Cannot allocate I2C");
    return;
  }
  if (!rbos_require_status(vm, device->i2c_open((uint32_t)speed))) {
    mrbc_decref(&object);
    return;
  }
  owner = object;
  owner_task = mrbc_get_tcb(vm);
  rbos_return_borrowed(v, &owner);
}

static bool receiver(mrbc_vm *vm, const mrbc_value *v)
{
  if (mrbc_type(*v) == MRBC_TT_OBJECT && v->instance->cls == i2c_class) return true;
  mrbc_raise(vm, MRBC_CLASS(TypeError), "Expected I2C instance");
  return false;
}

static bool access(mrbc_vm *vm, const mrbc_value *v)
{
  if (!receiver(vm, v)) return false;
  if (owner_task == mrbc_get_tcb(vm) && owner.instance == v->instance) return true;
  return rbos_require_status(vm, RBOS_BUSY);
}

static bool append(mrbc_vm *vm, const mrbc_value *output, uint8_t *data, uint16_t *length)
{
  mrbc_vtype type = mrbc_type(*output);
  int count = type == MRBC_TT_STRING ? mrbc_string_size(output) :
              type == MRBC_TT_ARRAY ? mrbc_array_size(output) : 1;
  if (count > RBOS_I2C_CAPACITY - *length) {
    mrbc_raise(vm, MRBC_CLASS(RangeError), "I2C output exceeds capacity");
    return false;
  }
  if (type == MRBC_TT_STRING) {
    memcpy(data + *length, mrbc_string_cstr(output), (size_t)count);
  } else {
    for (int i = 0; i < count; ++i) {
      mrbc_value item = type == MRBC_TT_ARRAY ? mrbc_array_get(output, i) : *output;
      mrbc_int_t byte;
      if (!rbos_require_integer(vm, &item, 0, 255, &byte)) return false;
      data[*length + i] = (uint8_t)byte;
    }
  }
  *length += (uint16_t)count;
  return true;
}

static void start(mrbc_vm *vm, mrbc_value v[], int argc)
{
  mrbc_int_t address, count = 0;
  if (!rbos_require_argc(vm, argc, 3, 3) || !MRBC_KW_END() || !access(vm, v) ||
      !rbos_require_integer(vm, &v[1], 0, 127, &address) ||
      !rbos_require_type(vm, &v[3], MRBC_TT_ARRAY)) return;
  bool read = mrbc_type(v[2]) != MRBC_TT_NIL;
  if (read && !rbos_require_integer(vm, &v[2], 0, RBOS_I2C_CAPACITY, &count)) return;
  if (pending) {
    rbos_require_status(vm, RBOS_BUSY);
    return;
  }
  uint8_t data[RBOS_I2C_CAPACITY];
  uint16_t length = 0;
  for (int i = 0; i < mrbc_array_size(&v[3]); ++i) {
    mrbc_value output = mrbc_array_get(&v[3], i);
    if (!append(vm, &output, data, &length)) return;
  }
  if (length || count) {
    if (!rbos_require_status(vm, device->i2c_start(address, data, length, count))) return;
    pending = true;
    started = device->uptime_ms(device->context);
  }
  reading = read;
  read_count = (uint16_t)count;
  SET_NIL_RETURN();
}

static void poll(mrbc_vm *vm, mrbc_value v[], int argc)
{
  if (!rbos_require_argc(vm, argc, 0, 0) || !MRBC_KW_END() || !access(vm, v)) return;
  uint8_t data[RBOS_I2C_CAPACITY];
  uint16_t count = 0;
  if (pending) {
    enum rbos_status status = device->i2c_poll(read_count ? data : NULL, &count);
    if (status == RBOS_PENDING) {
      if (device->uptime_ms(device->context) - started >= 1000u) {
        release();
        rbos_require_status(vm, RBOS_TIMEOUT);
      } else {
        SET_NIL_RETURN();
      }
      return;
    }
    pending = false;
    if (!rbos_require_status(vm, status)) return;
  }
  if (!reading) {
    SET_INT_RETURN(count);
    return;
  }
  mrbc_value output = mrbc_string_new(vm, data, read_count ? count : 0);
  if (!output.string) {
    mrbc_raise(vm, MRBC_CLASS(NoMemoryError), "Cannot allocate I2C read");
    return;
  }
  rbos_return_owned(v, output);
}

static void cancel(mrbc_vm *vm, mrbc_value v[], int argc)
{
  if (!rbos_require_argc(vm, argc, 0, 0) || !MRBC_KW_END() || !receiver(vm, v)) return;
  if (pending && owner_task == mrbc_get_tcb(vm) && owner.instance == v->instance) release();
  SET_NIL_RETURN();
}

static void i2c_close(mrbc_vm *vm, mrbc_value v[], int argc)
{
  if (!rbos_require_argc(vm, argc, 0, 0) || !MRBC_KW_END() || !receiver(vm, v)) return;
  if (owner_task && owner.instance == v->instance) {
    if (!access(vm, v)) return;
    release();
  }
  SET_NIL_RETURN();
}

void rbos_i2c_define(const struct rbos_backend *backend)
{
  device = backend;
  i2c_class = mrbc_define_class(NULL, "I2C", NULL);
  mrbc_define_method(NULL, i2c_class, "new", i2c_new);
  mrbc_define_method(NULL, i2c_class, "close", i2c_close);
  mrbc_define_method(NULL, i2c_class, "__start", start);
  mrbc_define_method(NULL, i2c_class, "__poll", poll);
  mrbc_define_method(NULL, i2c_class, "__cancel", cancel);
  if (mrbc_run_mrblib(rbos_i2c_bytecode) != 1) hal_abort("I2C library load failed\n");
}
