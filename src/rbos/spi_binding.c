#include <string.h>
#include "rbos/native.h"
#include "rbos/spi.h"

extern const uint8_t rbos_spi_bytecode[];
static const struct rbos_backend *device;
static mrbc_class *spi_class;
static mrbc_value owner;
static const mrbc_tcb *owner_task;
static struct spi_settings {
  mrbc_int_t frequency, mode, first_bit;
} settings;
static uint32_t started;
static uint16_t read_count;
static bool active, pending, reading;

static void release(void)
{
  device->spi_close();
  pending = false;
  active = false;
  mrbc_decref_empty(&owner);
  owner_task = NULL;
}

void rbos_spi_service(void)
{
  if (owner_task && (owner_task->state == TASKSTATE_DORMANT || owner.instance->ref_count == 1))
    release();
}

static bool configure_args(mrbc_vm *vm, mrbc_value v[], int argc, struct spi_settings *config)
{
  MRBC_KW_ARG(unit, frequency, mode, first_bit);
  mrbc_int_t id;
  bool valid = MRBC_KW_END();
  if (valid && argc && mrbc_type(v[1]) != MRBC_TT_NIL)
    valid = rbos_require_integer(vm, &v[1], 22, 22, &id);
  if (valid && MRBC_KW_ISVALID(unit)) {
    if (argc && mrbc_type(v[1]) != MRBC_TT_NIL) {
      mrbc_raise(vm, MRBC_CLASS(ArgumentError), "Specify SPI id or unit, not both");
      valid = false;
    } else {
      valid = rbos_require_integer(vm, &unit, 22, 22, &id);
    }
  }
  if (valid && MRBC_KW_ISVALID(frequency))
    valid = rbos_require_integer(vm, &frequency, 250000, 8000000, &config->frequency);
  if (valid && MRBC_KW_ISVALID(mode))
    valid = rbos_require_integer(vm, &mode, 0, 3, &config->mode);
  if (valid && MRBC_KW_ISVALID(first_bit))
    valid = rbos_require_integer(vm, &first_bit, 0, 1, &config->first_bit);
  MRBC_KW_DELETE(unit, frequency, mode, first_bit);
  if (!valid) return false;
  switch (config->frequency) {
  case 250000: case 500000: case 1000000: case 2000000: case 4000000: case 8000000:
    return true;
  default:
    mrbc_raise(vm, MRBC_CLASS(RangeError), "Unsupported SPI frequency");
    return false;
  }
}

static bool configure(mrbc_vm *vm, struct spi_settings config)
{
  if (!rbos_require_status(vm, device->spi_configure(config.frequency, config.mode, config.first_bit)))
    return false;
  settings = config;
  return true;
}

static void spi_new(mrbc_vm *vm, mrbc_value v[], int argc)
{
  if (!rbos_require_argc(vm, argc, 0, 1) || !rbos_require_type(vm, &v[0], MRBC_TT_CLASS)) return;
  if (v[0].cls != spi_class) {
    mrbc_raise(vm, MRBC_CLASS(TypeError), "Expected SPI class");
    return;
  }
  struct spi_settings config = {1000000, 0, 0};
  if (!configure_args(vm, v, argc, &config)) return;
  if (!device || !device->uptime_ms || !device->spi_configure || !device->spi_start ||
      !device->spi_poll || !device->spi_close) {
    rbos_require_status(vm, RBOS_UNSUPPORTED);
    return;
  }
  rbos_spi_service();
  if (owner_task) {
    rbos_require_status(vm, RBOS_BUSY);
    return;
  }
  mrbc_value object = mrbc_instance_new(NULL, spi_class, 0);
  if (!object.instance) {
    mrbc_raise(vm, MRBC_CLASS(NoMemoryError), "Cannot allocate SPI");
    return;
  }
  if (!configure(vm, config)) {
    mrbc_decref(&object);
    return;
  }
  owner = object;
  owner_task = mrbc_get_tcb(vm);
  rbos_return_borrowed(v, &owner);
}

static bool receiver(mrbc_vm *vm, const mrbc_value *v)
{
  if (mrbc_type(*v) == MRBC_TT_OBJECT && v->instance->cls == spi_class) return true;
  mrbc_raise(vm, MRBC_CLASS(TypeError), "Expected SPI instance");
  return false;
}

static bool access(mrbc_vm *vm, const mrbc_value *v)
{
  if (!receiver(vm, v)) return false;
  if (owner_task == mrbc_get_tcb(vm) && owner.instance == v->instance) return true;
  return rbos_require_status(vm, RBOS_BUSY);
}

static void setmode(mrbc_vm *vm, mrbc_value v[], int argc)
{
  if (!rbos_require_argc(vm, argc, 0, 1) || !access(vm, v)) return;
  struct spi_settings config = settings;
  if (!configure_args(vm, v, argc, &config)) return;
  if (active) {
    rbos_require_status(vm, RBOS_BUSY);
    return;
  }
  if (configure(vm, config)) SET_NIL_RETURN();
}

static bool append(mrbc_vm *vm, const mrbc_value *output, uint8_t *data, uint16_t *length)
{
  mrbc_vtype type = mrbc_type(*output);
  int count = type == MRBC_TT_STRING ? mrbc_string_size(output) :
              type == MRBC_TT_ARRAY ? mrbc_array_size(output) : 1;
  if (count > RBOS_SPI_CAPACITY - *length) {
    mrbc_raise(vm, MRBC_CLASS(RangeError), "SPI output exceeds capacity");
    return false;
  }
  if (type == MRBC_TT_STRING) {
    memcpy(data + *length, mrbc_string_cstr(output), (size_t)count);
  } else {
    for (int i = 0; i < count; ++i) {
      mrbc_value value = type == MRBC_TT_ARRAY ? mrbc_array_get(output, i) : *output;
      mrbc_int_t byte;
      if (!rbos_require_integer(vm, &value, 0, 255, &byte)) return false;
      data[*length + i] = (uint8_t)byte;
    }
  }
  *length += (uint16_t)count;
  return true;
}

static void start(mrbc_vm *vm, mrbc_value v[], int argc)
{
  if (!rbos_require_argc(vm, argc, 2, 2) || !MRBC_KW_END() || !access(vm, v) ||
      !rbos_require_type(vm, &v[1], MRBC_TT_ARRAY)) return;
  mrbc_int_t extra = 0;
  bool read = mrbc_type(v[2]) != MRBC_TT_NIL;
  if (read && !rbos_require_integer(vm, &v[2], 0, RBOS_SPI_CAPACITY, &extra)) return;
  if (active) {
    rbos_require_status(vm, RBOS_BUSY);
    return;
  }
  uint8_t data[RBOS_SPI_CAPACITY];
  uint16_t length = 0;
  for (int i = 0; i < mrbc_array_size(&v[1]); ++i) {
    mrbc_value output = mrbc_array_get(&v[1], i);
    if (!append(vm, &output, data, &length)) return;
  }
  if (extra > RBOS_SPI_CAPACITY - length) {
    mrbc_raise(vm, MRBC_CLASS(RangeError), "SPI transfer exceeds capacity");
    return;
  }
  uint16_t count = read ? length + extra : 0;
  if (length || count) {
    if (!rbos_require_status(vm, device->spi_start(data, length, count))) return;
    pending = true;
    started = device->uptime_ms(device->context);
  }
  reading = read;
  read_count = count;
  active = true;
  SET_NIL_RETURN();
}

static void poll(mrbc_vm *vm, mrbc_value v[], int argc)
{
  if (!rbos_require_argc(vm, argc, 0, 0) || !MRBC_KW_END() || !access(vm, v)) return;
  if (!active) {
    rbos_require_status(vm, RBOS_BUSY);
    return;
  }
  uint8_t data[RBOS_SPI_CAPACITY] = {0};
  if (pending) {
    enum rbos_status status = device->spi_poll(data, read_count);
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
    active = false;
    if (!rbos_require_status(vm, status)) return;
  }
  active = false;
  if (!reading) {
    SET_TRUE_RETURN();
    return;
  }
  mrbc_value output = mrbc_string_new(vm, data, read_count);
  if (!output.string) {
    mrbc_raise(vm, MRBC_CLASS(NoMemoryError), "Cannot allocate SPI read");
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

static void close_spi(mrbc_vm *vm, mrbc_value v[], int argc)
{
  if (!rbos_require_argc(vm, argc, 0, 0) || !MRBC_KW_END() || !receiver(vm, v)) return;
  if (owner_task && owner.instance == v->instance) {
    if (!access(vm, v)) return;
    release();
  }
  SET_NIL_RETURN();
}

void rbos_spi_define(const struct rbos_backend *backend)
{
  device = backend;
  spi_class = mrbc_define_class(NULL, "SPI", NULL);
  mrbc_value msb = mrbc_integer_value(0), lsb = mrbc_integer_value(1);
  mrbc_set_class_const(spi_class, mrbc_str_to_symid("MSB_FIRST"), &msb);
  mrbc_set_class_const(spi_class, mrbc_str_to_symid("LSB_FIRST"), &lsb);
  mrbc_define_method(NULL, spi_class, "new", spi_new);
  mrbc_define_method(NULL, spi_class, "setmode", setmode);
  mrbc_define_method(NULL, spi_class, "close", close_spi);
  mrbc_define_method(NULL, spi_class, "__start", start);
  mrbc_define_method(NULL, spi_class, "__poll", poll);
  mrbc_define_method(NULL, spi_class, "__cancel", cancel);
  if (mrbc_run_mrblib(rbos_spi_bytecode) != 1) hal_abort("SPI library load failed\n");
}
