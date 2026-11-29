#include "rbos/ble.h"
#include "rbos/native.h"

static const struct rbos_backend *device;
static mrbc_class *ble_class;
static const mrbc_tcb *owner;
static bool closing;

static enum rbos_status release(void)
{
  enum rbos_status status = device->ble_close();
  if (status == RBOS_OK) {
    owner = NULL;
    closing = false;
  }
  return status;
}

void rbos_ble_service(void)
{
  if (!owner) return;
  if (owner->state == TASKSTATE_DORMANT) closing = true;
  if (closing) (void)release();
}

static bool ready(mrbc_vm *vm, const mrbc_value *receiver)
{
  if (!rbos_require_type(vm, receiver, MRBC_TT_CLASS)) return false;
  if (receiver->cls != ble_class) {
    mrbc_raise(vm, MRBC_CLASS(TypeError), "Expected BLE class");
    return false;
  }
  return (device && device->ble_advertise) || rbos_require_status(vm, RBOS_UNSUPPORTED);
}

static bool available(mrbc_vm *vm)
{
  rbos_ble_service();
  return (!closing && (!owner || owner == mrbc_get_tcb(vm))) ||
    rbos_require_status(vm, RBOS_BUSY);
}

static bool owned(mrbc_vm *vm)
{
  return available(vm) && (owner || rbos_require_status(vm, RBOS_BUSY));
}

static void advertise(mrbc_vm *vm, mrbc_value v[], int argc)
{
  if (!rbos_require_argc(vm, argc, 0, 0)) return;
  MRBC_KW_ARG(name, manufacturer_data);
  if (!MRBC_KW_END() || !MRBC_KW_MANDATORY(name)) goto done;
  if (!rbos_require_type(vm, &name, MRBC_TT_STRING)) goto done;
  const uint8_t *manufacturer = NULL;
  unsigned manufacturer_size = 0;
  if (manufacturer_data.tt != MRBC_TT_EMPTY && manufacturer_data.tt != MRBC_TT_NIL) {
    if (!rbos_require_type(vm, &manufacturer_data, MRBC_TT_STRING)) goto done;
    manufacturer = manufacturer_data.string->data;
    manufacturer_size = manufacturer_data.string->size;
  }
  unsigned size = name.string->size;
  if (!size || size > RBOS_BLE_NAME_MAX ||
      (manufacturer && (manufacturer_size < 2 ||
                        size + manufacturer_size > RBOS_BLE_NAME_WITH_MANUFACTURER_BUDGET))) {
    mrbc_raise(vm, MRBC_CLASS(RangeError), "Invalid BLE advertising size");
    goto done;
  }
  const uint8_t *data = name.string->data;
  for (unsigned i = 0; i < size; ++i) {
    if (data[i] < 0x20 || data[i] > 0x7e) {
      mrbc_raise(vm, MRBC_CLASS(ArgumentError), "BLE name must be printable ASCII");
      goto done;
    }
  }
  if (ready(vm, &v[0]) && available(vm) &&
      rbos_require_status(vm, device->ble_advertise(data, size, manufacturer, manufacturer_size))) {
    owner = mrbc_get_tcb(vm);
    SET_NIL_RETURN();
  }
done:
  MRBC_KW_DELETE(name, manufacturer_data);
}

static void set_value(mrbc_vm *vm, mrbc_value v[], int argc)
{
  if (!rbos_require_argc(vm, argc, 1, 1) || !MRBC_KW_END() ||
      !rbos_require_type(vm, &v[1], MRBC_TT_STRING)) return;
  if (v[1].string->size > RBOS_BLE_VALUE_MAX) {
    mrbc_raise(vm, MRBC_CLASS(RangeError), "BLE characteristic value is too large");
    return;
  }
  if (ready(vm, &v[0]) && owned(vm) &&
      rbos_require_status(vm, device->ble_set_value(v[1].string->data, v[1].string->size)))
    rbos_return_borrowed(&v[0], &v[1]);
}

static void notify(mrbc_vm *vm, mrbc_value v[], int argc)
{
  if (!rbos_require_argc(vm, argc, 0, 0) || !MRBC_KW_END() ||
      !ready(vm, &v[0]) || !owned(vm)) return;
  enum rbos_status status = device->ble_notify();
  if (status == RBOS_BUSY) {
    SET_FALSE_RETURN();
  } else if (rbos_require_status(vm, status)) {
    SET_TRUE_RETURN();
  }
}

static void connected(mrbc_vm *vm, mrbc_value v[], int argc)
{
  if (!rbos_require_argc(vm, argc, 0, 0) || !MRBC_KW_END() || !ready(vm, &v[0])) return;
  if (device->ble_connected()) SET_TRUE_RETURN();
  else SET_FALSE_RETURN();
}

static void subscribed(mrbc_vm *vm, mrbc_value v[], int argc)
{
  if (!rbos_require_argc(vm, argc, 0, 0) || !MRBC_KW_END() || !ready(vm, &v[0])) return;
  if (device->ble_subscribed()) SET_TRUE_RETURN();
  else SET_FALSE_RETURN();
}

static void close_ble(mrbc_vm *vm, mrbc_value v[], int argc)
{
  if (!rbos_require_argc(vm, argc, 0, 0) || !MRBC_KW_END() ||
      !ready(vm, &v[0]) || !available(vm)) return;
  if (!owner || rbos_require_status(vm, release())) SET_NIL_RETURN();
}

static void ble_new(mrbc_vm *vm, mrbc_value v[], int argc)
{
  mrbc_raise(vm, MRBC_CLASS(TypeError), "BLE cannot be instantiated");
}

void rbos_ble_define(const struct rbos_backend *backend)
{
  device = backend;
  ble_class = mrbc_define_class(NULL, "BLE", NULL);
  mrbc_define_method(NULL, ble_class, "new", ble_new);
  mrbc_define_method(NULL, ble_class, "advertise", advertise);
  mrbc_define_method(NULL, ble_class, "value=", set_value);
  mrbc_define_method(NULL, ble_class, "notify", notify);
  mrbc_define_method(NULL, ble_class, "connected?", connected);
  mrbc_define_method(NULL, ble_class, "subscribed?", subscribed);
  mrbc_define_method(NULL, ble_class, "close", close_ble);
}
