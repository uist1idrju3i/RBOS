import unittest

import test_temperature


SDK = '''
#ifndef BLE_TEST_SDK
#define BLE_TEST_SDK
#include <stdbool.h>
#include <stdint.h>
#include <errno.h>

#define CONFIG_NRF_SDH_BLE_CONN_TAG 1
#define CONFIG_RBOS_BLE_NAME_PREFIX "RBOS"
#define NRF_FICR 0
#define NRF_SUCCESS 0
#define ARG_UNUSED(x) (void)(x)
#define LOG_MODULE_REGISTER(...)
#define LOG_INF(...) (void)0
#define LOG_ERR(...) (void)0
#define BLE_ADV_DEF(name) static struct ble_adv name
#define NRF_SDH_BLE_OBSERVER(name, handler, context, priority) \
  void (*test_ble_event)(const ble_evt_t *, void *) = handler
#define BLE_GAP_CONN_SEC_MODE_SET_NO_ACCESS(p) (*(p) = 0)
#define BLE_GAP_ADV_FLAGS_LE_ONLY_GENERAL_DISC_MODE 6
#define BLE_GAP_SEC_STATUS_PAIRING_NOT_SUPP 5
#define BLE_MCUMGR_SERVICE_UUID_SUB 0xdc1d
#define BLE_CONN_HANDLE_INVALID 65535
#define BLE_HCI_REMOTE_USER_TERMINATED_CONNECTION 0x13
enum { BLE_GAP_EVT_CONNECTED, BLE_GAP_EVT_DISCONNECTED, BLE_GATTS_EVT_HVN_TX_COMPLETE,
       BLE_GATTS_EVT_WRITE, BLE_GAP_EVT_PHY_UPDATE_REQUEST, BLE_GAP_EVT_PHY_UPDATE,
       BLE_GAP_EVT_DATA_LENGTH_UPDATE_REQUEST, BLE_GAP_EVT_DATA_LENGTH_UPDATE,
       BLE_GATTS_EVT_EXCHANGE_MTU_REQUEST, BLE_GATTS_EVT_SYS_ATTR_MISSING,
       BLE_GAP_EVT_SEC_PARAMS_REQUEST, BLE_GAP_EVT_SEC_INFO_REQUEST, BLE_GATTS_EVT_TIMEOUT };
typedef struct {
  struct { unsigned evt_id; } header;
  union {
    struct { uint16_t conn_handle; } gap_evt;
    struct {
      uint16_t conn_handle;
      union {
        struct { uint8_t count; } hvn_tx_complete;
        struct { uint16_t handle; } write;
      } params;
    } gatts_evt;
  } evt;
} ble_evt_t;
typedef uint8_t ble_gap_conn_sec_mode_t;
typedef struct { uint16_t uuid; uint8_t type; } ble_uuid_t;
typedef struct { int unused; } ble_gap_adv_data_t;
struct ble_adv { ble_gap_adv_data_t adv_data; };
struct ble_adv_evt { unsigned evt_type; };
struct ble_adv_data_manufacturer { uint16_t company_identifier, len; uint8_t *data; };
struct uuid_list { const ble_uuid_t *uuid; unsigned len; };
struct ble_adv_data {
  unsigned name_type, flags;
  struct ble_adv_data_manufacturer *manufacturer_data;
  struct { struct uuid_list complete, more_available; } uuid_lists;
};
struct ble_adv_config {
  uint8_t conn_cfg_tag;
  void (*evt_handler)(struct ble_adv *, const struct ble_adv_evt *);
  struct ble_adv_data adv_data, sr_data;
};
enum { BLE_ADV_EVT_ERROR, BLE_ADV_DATA_FULL_NAME, BLE_ADV_MODE_FAST };
uint32_t nrf_ficr_deviceid_get(int, int);
int nrf_sdh_enable_request(void);
int nrf_sdh_ble_enable(uint8_t);
uint32_t sd_ble_gap_device_name_get(uint8_t *, uint16_t *);
uint32_t sd_ble_gap_device_name_set(const ble_gap_conn_sec_mode_t *, const uint8_t *, uint16_t);
uint32_t sd_ble_gap_sec_params_reply(uint16_t, uint8_t, void *, void *);
uint32_t sd_ble_gap_sec_info_reply(uint16_t, void *);
uint32_t sd_ble_gatts_sys_attr_set(uint16_t, const uint8_t *, uint16_t, uint32_t);
uint32_t sd_ble_gap_disconnect(uint16_t, uint8_t);
uint8_t ble_mcumgr_service_uuid_type(void);
uint32_t ble_adv_init(struct ble_adv *, const struct ble_adv_config *);
uint32_t ble_adv_data_update(struct ble_adv *, const struct ble_adv_data *, const struct ble_adv_data *);
uint32_t ble_adv_start(struct ble_adv *, int);
uint32_t ble_adv_stop(struct ble_adv *);
#endif
'''

HEADERS = {name: '#include <ble.h>\n' for name in (
    'ble_gatts.h', 'hal/nrf_ficr.h', 'bm/bluetooth/ble_adv.h',
    'bm/bluetooth/services/ble_mcumgr.h', 'bm/softdevice_handler/nrf_sdh.h',
    'bm/softdevice_handler/nrf_sdh_ble.h', 'zephyr/logging/log.h',
)}
HEADERS['ble.h'] = SDK
PLATFORM_INCLUDE = '-I' + str(test_temperature.ROOT / 'src/platform/nrf')
ADV_FIXTURE = r'''
#include <assert.h>
#include <string.h>
#include <ble.h>
#include "rbos/ble_name.h"
#include "ble_peripheral.h"

static unsigned scan_count;
static void check_scan_response(const struct ble_adv_data *scan) {
#if CONFIG_RBOS_BLE
  const struct uuid_list *list = &scan->uuid_lists.more_available;
  assert(!scan->uuid_lists.complete.len);
#else
  const struct uuid_list *list = &scan->uuid_lists.complete;
  assert(!scan->uuid_lists.more_available.len);
#endif
  assert(list->len == 1);
  assert(list->uuid->uuid == BLE_MCUMGR_SERVICE_UUID_SUB);
  assert(list->uuid->type == ble_mcumgr_service_uuid_type());
  ++scan_count;
}
uint8_t ble_mcumgr_service_uuid_type(void) { return 2; }
uint32_t ble_adv_init(struct ble_adv *adv, const struct ble_adv_config *cfg) {
  check_scan_response(&cfg->sr_data);
  return 0;
}
uint32_t ble_adv_data_update(struct ble_adv *adv, const struct ble_adv_data *data,
                             const struct ble_adv_data *scan) {
  check_scan_response(scan);
  return 0;
}
uint32_t ble_adv_start(struct ble_adv *adv, int mode) { return 0; }
uint32_t ble_adv_stop(struct ble_adv *adv) { return 0; }
uint32_t nrf_ficr_deviceid_get(int index, int word) { return 0; }
int nrf_sdh_enable_request(void) { return 0; }
int nrf_sdh_ble_enable(uint8_t tag) { return 0; }
int rbos_ble_name_generate(char *name, size_t cap, const char *prefix, const uint8_t id[8]) {
  strcpy(name, "RBOS_0000");
  return 0;
}
void rbos_ble_device_id_bytes(uint32_t low, uint32_t high, uint8_t bytes[8]) { memset(bytes, 0, 8); }
uint32_t sd_ble_gap_device_name_get(uint8_t *name, uint16_t *size) { *size = 0; return 0; }
uint32_t sd_ble_gap_device_name_set(const ble_gap_conn_sec_mode_t *sec, const uint8_t *name,
                                     uint16_t size) { return 0; }
uint32_t sd_ble_gap_sec_params_reply(uint16_t handle, uint8_t status, void *a, void *b) { return 0; }
uint32_t sd_ble_gap_sec_info_reply(uint16_t handle, void *key) { return 0; }
uint32_t sd_ble_gatts_sys_attr_set(uint16_t handle, const uint8_t *data, uint16_t size,
                                   uint32_t flags) { return 0; }
int rbos_ble_init(void);
'''


class BleAdvertisingTests(unittest.TestCase):
    compile_and_run = test_temperature.TemperatureTests.compile_and_run

    def test_smp_uuid_at_startup_update_and_close(self):
        for enabled in (False, True):
            with self.subTest(enabled=enabled):
                self.compile_and_run(HEADERS, ADV_FIXTURE + r'''
int rbos_mcumgr_init(void) { return 0; }
void rbos_mcumgr_connected(uint16_t handle) {}
void rbos_mcumgr_disconnected(uint16_t handle) {}
void rbos_mcumgr_notification_sent(uint16_t handle) {}
uint32_t rbos_nrf_ble_configure(void) { return 0; }
uint32_t rbos_nrf_ble_add(void) { return 0; }
bool rbos_nrf_ble_event(const ble_evt_t *event) { return true; }
enum rbos_status rbos_nrf_ble_set_value(const uint8_t *data, uint8_t size) { return RBOS_OK; }
int main(void) {
  assert(rbos_ble_init() == 0 && scan_count == 1);
#if CONFIG_RBOS_BLE
  assert(rbos_nrf_ble_advertise((const uint8_t *)"New", 3, NULL, 0) == RBOS_OK);
  assert(scan_count == 2);
  assert(rbos_nrf_ble_close() == RBOS_OK && scan_count == 3);
#endif
}
''', ['firmware/src/ble.c'], (PLATFORM_INCLUDE, '-DCONFIG_RBOS_BLE') if enabled
                                             else (PLATFORM_INCLUDE,))
