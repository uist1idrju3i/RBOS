#include "rbos/native.h"
#include "rbos/uart.h"

extern const uint8_t rbos_uart_bytecode[];
static const struct rbos_backend *device;
static mrbc_class *uart_class;
static mrbc_value owner;
static const mrbc_tcb *owner_task;
static uint32_t timeout_ms;
static bool closing;

void rbos_uart_service(void)
{
  if (mrbc_type(owner) != MRBC_TT_OBJECT) return;
  if (owner.instance->ref_count == 1 || owner_task->state == TASKSTATE_DORMANT) closing = true;
  if (closing && device->uart_close(device->context)) {
    mrbc_decref_empty(&owner);
    owner_task = NULL;
  }
}

static void uart_new(mrbc_vm *vm, mrbc_value v[], int argc)
{
  if (!rbos_require_argc(vm, argc, 0, 1) ||
      !rbos_require_type(vm, &v[0], MRBC_TT_CLASS)) return;
  if (v[0].cls != uart_class) {
    mrbc_raise(vm, MRBC_CLASS(TypeError), "Expected UART class");
    return;
  }
  MRBC_KW_ARG(baudrate, baud, timeout);
  mrbc_int_t unit = 30, speed = 9600, limit = 1000;
  bool valid = MRBC_KW_END();
  if (valid && argc && mrbc_type(v[1]) != MRBC_TT_NIL)
    valid = rbos_require_integer(vm, &v[1], 30, 30, &unit);
  if (valid && MRBC_KW_ISVALID(baudrate) && MRBC_KW_ISVALID(baud)) {
    mrbc_raise(vm, MRBC_CLASS(ArgumentError), "Specify baudrate or baud, not both");
    valid = false;
  }
  if (valid && MRBC_KW_ISVALID(baudrate)) valid = rbos_require_integer(vm, &baudrate, 1, 115200, &speed);
  if (valid && MRBC_KW_ISVALID(baud)) valid = rbos_require_integer(vm, &baud, 1, 115200, &speed);
  if (valid && MRBC_KW_ISVALID(timeout)) valid = rbos_require_integer(vm, &timeout, 0, 60000, &limit);
  MRBC_KW_DELETE(baudrate, baud, timeout);
  if (!valid) return;
  if (!rbos_uart_supported_baud((uint32_t)speed)) {
    mrbc_raise(vm, MRBC_CLASS(RangeError), "Unsupported UART baudrate");
    return;
  }
  if (!device || !device->uptime_ms || !device->uart_open || !device->uart_rx_available ||
      !device->uart_rx_take || !device->uart_tx || !device->uart_tx_status ||
      !device->uart_tx_cancel || !device->uart_close) {
    rbos_require_status(vm, RBOS_UNSUPPORTED);
    return;
  }
  rbos_uart_service();
  if (mrbc_type(owner) == MRBC_TT_OBJECT) {
    rbos_require_status(vm, RBOS_BUSY);
    return;
  }
  mrbc_value object = mrbc_instance_new(NULL, uart_class, 0);
  if (!object.instance) {
    mrbc_raise(vm, MRBC_CLASS(NoMemoryError), "Cannot allocate UART");
    return;
  }
  if (!rbos_require_status(vm, device->uart_open(device->context, (uint32_t)speed))) {
    mrbc_decref(&object);
    return;
  }
  owner = object;
  owner_task = mrbc_get_tcb(vm);
  timeout_ms = (uint32_t)limit;
  closing = false;
  rbos_return_borrowed(&v[0], &owner);
}

static bool receiver(mrbc_vm *vm, mrbc_value *v)
{
  if (mrbc_type(*v) == MRBC_TT_OBJECT && v->instance->cls == uart_class) return true;
  mrbc_raise(vm, MRBC_CLASS(TypeError), "Expected UART instance");
  return false;
}

static bool access(mrbc_vm *vm, mrbc_value *v)
{
  if (!receiver(vm, v)) return false;
  if (!closing && mrbc_type(owner) == MRBC_TT_OBJECT &&
      owner.instance == v->instance && owner_task == mrbc_get_tcb(vm)) return true;
  return rbos_require_status(vm, RBOS_BUSY);
}

static void read_nonblock(mrbc_vm *vm, mrbc_value v[], int argc)
{
  mrbc_int_t limit;
  if (!rbos_require_argc(vm, argc, 1, 1) || !MRBC_KW_END() ||
      !rbos_require_integer(vm, &v[1], 0, RBOS_UART_CAPACITY, &limit) || !access(vm, v)) return;
  uint16_t count = 0;
  if (limit && !rbos_require_status(vm, device->uart_rx_available(device->context, &count))) return;
  if (count > limit) count = (uint16_t)limit;
  mrbc_string *string = mrbc_alloc(vm, sizeof(*string));
  uint8_t *data = string ? mrbc_alloc(vm, count + 1u) : NULL;
  if (!data) {
    if (string) mrbc_free(vm, string);
    mrbc_raise(vm, MRBC_CLASS(NoMemoryError), "Cannot allocate UART read");
    return;
  }
  if (count) device->uart_rx_take(device->context, data, count);
  data[count] = 0;
  *string = (mrbc_string){ .size = count, .data = data };
  MRBC_INIT_OBJECT_HEADER(string, "ST");
  rbos_return_owned(v, mrbc_immediate_value(MRBC_TT_STRING, .string = string));
}

static void bytes_available(mrbc_vm *vm, mrbc_value v[], int argc)
{
  if (!rbos_require_argc(vm, argc, 0, 0) || !MRBC_KW_END() || !access(vm, v)) return;
  uint16_t count;
  if (rbos_require_status(vm, device->uart_rx_available(device->context, &count))) SET_INT_RETURN(count);
}

static void write_data(mrbc_vm *vm, mrbc_value v[], int argc)
{
  if (!rbos_require_argc(vm, argc, 1, 1) || !MRBC_KW_END() ||
      !rbos_require_type(vm, &v[1], MRBC_TT_STRING) || !access(vm, v)) return;
  int count = mrbc_string_size(&v[1]);
  if (count > RBOS_UART_CAPACITY) count = RBOS_UART_CAPACITY;
  if (count) {
    enum rbos_status status = device->uart_tx(device->context,
      (const uint8_t *)mrbc_string_cstr(&v[1]), (uint16_t)count);
    if (status == RBOS_PENDING) count = 0;
    else if (!rbos_require_status(vm, status)) return;
  }
  SET_INT_RETURN(count);
}

static void tx_status(mrbc_vm *vm, mrbc_value v[], int argc)
{
  if (!rbos_require_argc(vm, argc, 0, 0) || !MRBC_KW_END() || !access(vm, v)) return;
  enum rbos_status status = device->uart_tx_status(device->context);
  if (status == RBOS_PENDING) { SET_FALSE_RETURN(); }
  else if (rbos_require_status(vm, status)) { SET_TRUE_RETURN(); }
}

static void tx_timeout(mrbc_vm *vm, mrbc_value v[], int argc)
{
  if (!rbos_require_argc(vm, argc, 0, 0) || !MRBC_KW_END() || !access(vm, v)) return;
  device->uart_tx_cancel(device->context);
  rbos_require_status(vm, RBOS_TIMEOUT);
}

static void clock_ms(mrbc_vm *vm, mrbc_value v[], int argc)
{
  if (!rbos_require_argc(vm, argc, 0, 0) || !MRBC_KW_END() || !access(vm, v)) return;
  SET_INT_RETURN(device->uptime_ms(device->context) & 0x3fffffffu);
}

static void timeout_value(mrbc_vm *vm, mrbc_value v[], int argc)
{
  if (!rbos_require_argc(vm, argc, 0, 0) || !MRBC_KW_END() || !access(vm, v)) return;
  SET_INT_RETURN(timeout_ms);
}

static void uart_close(mrbc_vm *vm, mrbc_value v[], int argc)
{
  if (!rbos_require_argc(vm, argc, 0, 0) || !MRBC_KW_END() || !receiver(vm, v)) return;
  if (mrbc_type(owner) == MRBC_TT_OBJECT && owner.instance == v->instance) {
    if (owner_task != mrbc_get_tcb(vm) && !closing) {
      rbos_require_status(vm, RBOS_BUSY);
      return;
    }
    closing = true;
    rbos_uart_service();
  }
  SET_NIL_RETURN();
}

void rbos_uart_define(const struct rbos_backend *backend)
{
  device = backend;
  uart_class = mrbc_define_class(NULL, "UART", NULL);
  mrbc_define_method(NULL, uart_class, "new", uart_new);
  mrbc_define_method(NULL, uart_class, "read_nonblock", read_nonblock);
  mrbc_define_method(NULL, uart_class, "bytes_available", bytes_available);
  mrbc_define_method(NULL, uart_class, "write", write_data);
  mrbc_define_method(NULL, uart_class, "close", uart_close);
  mrbc_define_method(NULL, uart_class, "__tx_status", tx_status);
  mrbc_define_method(NULL, uart_class, "__tx_timeout", tx_timeout);
  mrbc_define_method(NULL, uart_class, "__clock_ms", clock_ms);
  mrbc_define_method(NULL, uart_class, "__timeout_ms", timeout_value);
  if (mrbc_run_mrblib(rbos_uart_bytecode) != 1) hal_abort("UART library load failed\n");
}
