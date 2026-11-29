#include <zephyr/devicetree.h>
#include <zephyr/sys/util.h>
#include "ble_peripheral.h"

BUILD_ASSERT(IS_ENABLED(CONFIG_NRF_SDH_DISPATCH_MODEL_SCHED));
BUILD_ASSERT(CONFIG_NRF_SDH_BLE_TOTAL_LINK_COUNT == 1);
BUILD_ASSERT(RBOS_BLE_VALUE_MAX <= BLE_GATT_ATT_MTU_DEFAULT - 3);

static ble_gatts_char_handles_t characteristic;
static uint16_t connection = BLE_CONN_HANDLE_INVALID;
static bool management;
static bool ruby_pending;

uint32_t rbos_nrf_ble_configure(void)
{
  const ble_cfg_t cfg = {
    .conn_cfg = {
      .conn_cfg_tag = CONFIG_NRF_SDH_BLE_CONN_TAG,
      .params.gatts_conn_cfg.hvn_tx_queue_size = 2,
    },
  };
  return sd_ble_cfg_set(BLE_CONN_CFG_GATTS, &cfg, DT_REG_ADDR(DT_CHOSEN(zephyr_sram)));
}

uint32_t rbos_nrf_ble_add(void)
{
  const ble_uuid128_t base = {
    .uuid128 = {0x25, 0x70, 0x70, 0xe2, 0xcf, 0x45, 0xde, 0xb3,
                0x7a, 0x4d, 0x9d, 0x84, 0, 0, 0x43, 0xf6},
  };
  ble_uuid_t uuid = { .uuid = 1 };
  uint32_t result = sd_ble_uuid_vs_add(&base, &uuid.type);
  if (result) return result;
  uint16_t service;
  result = sd_ble_gatts_service_add(BLE_GATTS_SRVC_TYPE_PRIMARY, &uuid, &service);
  if (result) return result;

  ble_gatts_attr_md_t cccd = { .vloc = BLE_GATTS_VLOC_STACK };
  BLE_GAP_CONN_SEC_MODE_SET_OPEN(&cccd.read_perm);
  BLE_GAP_CONN_SEC_MODE_SET_OPEN(&cccd.write_perm);
  const ble_gatts_char_md_t properties = {
    .char_props = { .read = 1, .notify = 1 },
    .p_cccd_md = &cccd,
  };
  ble_gatts_attr_md_t permissions = { .vloc = BLE_GATTS_VLOC_STACK, .vlen = 1 };
  BLE_GAP_CONN_SEC_MODE_SET_OPEN(&permissions.read_perm);
  BLE_GAP_CONN_SEC_MODE_SET_NO_ACCESS(&permissions.write_perm);
  const ble_gatts_attr_t value = {
    .p_uuid = &uuid, .p_attr_md = &permissions, .max_len = RBOS_BLE_VALUE_MAX,
  };
  uuid.uuid = 2;
  return sd_ble_gatts_characteristic_add(service, &properties, &value, &characteristic);
}

bool rbos_nrf_ble_event(const ble_evt_t *event)
{
  switch (event->header.evt_id) {
  case BLE_GAP_EVT_CONNECTED:
    connection = event->evt.gap_evt.conn_handle;
    management = ruby_pending = false;
    break;
  case BLE_GAP_EVT_DISCONNECTED:
    connection = BLE_CONN_HANDLE_INVALID;
    management = ruby_pending = false;
    break;
  case BLE_GATTS_EVT_WRITE:
    if (event->evt.gatts_evt.params.write.handle != characteristic.cccd_handle)
      management = true;
    break;
  case BLE_GATTS_EVT_HVN_TX_COMPLETE:
    if (ruby_pending && event->evt.gatts_evt.conn_handle == connection) {
      ruby_pending = false;
      return event->evt.gatts_evt.params.hvn_tx_complete.count > 1;
    }
    break;
  default:
    break;
  }
  return true;
}

bool rbos_nrf_ble_connected(void)
{
  return connection != BLE_CONN_HANDLE_INVALID;
}

bool rbos_nrf_ble_subscribed(void)
{
  if (!rbos_nrf_ble_connected()) return false;
  uint8_t data[2] = {0};
  ble_gatts_value_t cccd = { .len = sizeof(data), .p_value = data };
  return sd_ble_gatts_value_get(connection, characteristic.cccd_handle, &cccd) == NRF_SUCCESS &&
    cccd.len == sizeof(data) && (data[0] & 1);
}

enum rbos_status rbos_nrf_ble_set_value(const uint8_t *data, uint8_t size)
{
  ble_gatts_value_t value = { .len = size, .p_value = (uint8_t *)data };
  return sd_ble_gatts_value_set(BLE_CONN_HANDLE_INVALID, characteristic.value_handle, &value) ?
    RBOS_IO_ERROR : RBOS_OK;
}

enum rbos_status rbos_nrf_ble_notify(void)
{
  if (management || ruby_pending || !rbos_nrf_ble_subscribed()) return RBOS_BUSY;
  uint16_t size = 0;
  const ble_gatts_hvx_params_t notify = {
    .handle = characteristic.value_handle, .type = BLE_GATT_HVX_NOTIFICATION,
    .p_len = &size,
  };
  uint32_t result = sd_ble_gatts_hvx(connection, &notify);
  switch (result) {
  case NRF_SUCCESS:
    ruby_pending = true;
    return RBOS_OK;
  case NRF_ERROR_RESOURCES:
  case NRF_ERROR_BUSY:
  case NRF_ERROR_INVALID_STATE:
  case BLE_ERROR_INVALID_CONN_HANDLE:
  case BLE_ERROR_GATTS_SYS_ATTR_MISSING:
    return RBOS_BUSY;
  default:
    return RBOS_IO_ERROR;
  }
}
