from pathlib import Path
import unittest

import test_ble_advertising
import test_temperature


ROOT = Path(__file__).resolve().parents[2]


class McumgrResetTests(unittest.TestCase):
    compile_and_run = test_temperature.TemperatureTests.compile_and_run
    headers = {
        'mcumgr_reset.h': (ROOT / 'firmware/src/mcumgr_reset.h').read_text(),
        'ble_gap.h': '''#include <stdint.h>
#define BLE_CONN_HANDLE_INVALID 65535
#define BLE_HCI_REMOTE_USER_TERMINATED_CONNECTION 0x13
#define NRF_SUCCESS 0
uint32_t sd_ble_gap_disconnect(uint16_t, uint8_t);
''',
        'bm/bluetooth/services/ble_mcumgr.h': '''
struct ble_mcumgr_config {
  struct {struct {int read, write, cccd_write;} mcumgr_char;} sec_mode;
};
#define BLE_MCUMGR_CONFIG_SEC_MODE_DEFAULT {.mcumgr_char={1,1,1}}
unsigned int ble_mcumgr_init(const struct ble_mcumgr_config *);
''',
        'zephyr/mgmt/mcumgr/mgmt/callbacks.h': '''
#include <stdint.h>
#include <stddef.h>
#include <stdbool.h>
enum mgmt_cb_return {MGMT_CB_OK, MGMT_CB_ERROR_RC};
enum {MGMT_EVT_OP_OS_MGMT_RESET=1, MGMT_ERR_EOK=0, MGMT_ERR_EUNKNOWN=1, MGMT_ERR_EBUSY=10};
struct mgmt_callback {
  enum mgmt_cb_return (*callback)(uint32_t, enum mgmt_cb_return, int32_t *,
                                 uint16_t *, bool *, void *, size_t);
  uint32_t event_id;
};
void mgmt_callback_register(struct mgmt_callback *);
''',
        'zephyr/retention/bootmode.h': '''
#include <stdint.h>
#define BOOT_MODE_TYPE_BOOTLOADER 1
int bootmode_set(uint8_t);
''',
        'zephyr/sys/reboot.h': '#define SYS_REBOOT_WARM 0\nvoid sys_reboot(int);\n',
    }
    fixture = r'''
#include <assert.h>
#include <errno.h>
#include "mcumgr_reset.h"
#include <bm/bluetooth/services/ble_mcumgr.h>
#include <zephyr/mgmt/mcumgr/mgmt/callbacks.h>
#include <zephyr/sys/reboot.h>
static struct mgmt_callback *registered;
static int init_error, boot_error, disconnect_error, boot_writes, disconnects, reboots;
static uint16_t expected_handle;
unsigned int ble_mcumgr_init(const struct ble_mcumgr_config *cfg) {
  assert(cfg->sec_mode.mcumgr_char.read==1);
  assert(cfg->sec_mode.mcumgr_char.write==1);
  assert(cfg->sec_mode.mcumgr_char.cccd_write==1);
  return init_error;
}
void mgmt_callback_register(struct mgmt_callback *cb) {registered=cb;}
int bootmode_set(uint8_t mode) {assert(mode==1); ++boot_writes; return boot_error;}
uint32_t sd_ble_gap_disconnect(uint16_t handle,uint8_t reason) {
  assert(handle==expected_handle && reason==0x13 && boot_writes>0);
  ++disconnects; return disconnect_error;
}
void sys_reboot(int type) {assert(type==SYS_REBOOT_WARM); ++reboots;}
static int request(void) {
  int32_t rc=-1; uint16_t group=0; bool abort_more=false;
  assert(registered->callback(1,MGMT_CB_OK,&rc,&group,&abort_more,NULL,0)==MGMT_CB_ERROR_RC);
  assert(abort_more); return rc;
}
'''

    def test_open_reset_handoff_notification_disconnect_and_errors(self):
        self.compile_and_run(self.headers, self.fixture + r'''
int main(void) {
  init_error=1;
  assert(rbos_mcumgr_init()==-EIO && !registered);
  init_error=0;
  assert(rbos_mcumgr_init()==0 && registered && registered->event_id==1);
  rbos_mcumgr_poll();
  assert(!disconnects && !reboots);
  assert(request()==MGMT_ERR_EBUSY && !boot_writes);
  int32_t rc=123; uint16_t group=0; bool abort_more=false;
  assert(registered->callback(0,MGMT_CB_OK,&rc,&group,&abort_more,NULL,0)==MGMT_CB_OK);
  assert(rc==123 && !abort_more && !boot_writes);
  expected_handle=7;
  rbos_mcumgr_connected(7);
  assert(registered->callback(1,MGMT_CB_ERROR_RC,&rc,&group,&abort_more,NULL,0)==MGMT_CB_ERROR_RC);
  assert(rc==123 && !abort_more && !boot_writes);
  boot_error=-1;
  assert(request()==MGMT_ERR_EUNKNOWN && boot_writes==1);
  rbos_mcumgr_notification_sent(7);
  rbos_mcumgr_poll();
  assert(!disconnects && !reboots);
  boot_error=0;
  assert(request()==0 && boot_writes==2);
  assert(request()==MGMT_ERR_EBUSY && boot_writes==2);
  rbos_mcumgr_poll();
  rbos_mcumgr_notification_sent(8);
  rbos_mcumgr_disconnected(8);
  rbos_mcumgr_poll();
  assert(!disconnects && !reboots);
  rbos_mcumgr_notification_sent(7);
  disconnect_error=1;
  rbos_mcumgr_poll();
  assert(disconnects==1 && !reboots);
  disconnect_error=0;
  rbos_mcumgr_poll();
  assert(disconnects==2 && !reboots);
  rbos_mcumgr_poll();
  assert(disconnects==2 && !reboots);
  rbos_mcumgr_disconnected(7);
  rbos_mcumgr_connected(9);
  rbos_mcumgr_poll();
  assert(reboots==1);
  rbos_mcumgr_poll();
  assert(reboots==1);
  expected_handle=9;
  assert(request()==0);
  rbos_mcumgr_disconnected(9);
  rbos_mcumgr_poll();
  assert(reboots==2 && disconnects==2);
  assert(request()==MGMT_ERR_EBUSY);
}
''', ['firmware/src/mcumgr_reset.c'])

    def test_ruby_and_reset_notification_completions(self):
        headers = test_ble_advertising.HEADERS | self.headers
        headers['ble.h'] += GATTS_SDK
        headers['zephyr/devicetree.h'] = '#define DT_REG_ADDR(node) 0\n'
        headers['zephyr/sys/util.h'] = '''
#define BUILD_ASSERT(condition) _Static_assert(condition, #condition)
#define IS_ENABLED(value) (value)
'''
        self.compile_and_run(headers, self.fixture + test_ble_advertising.ADV_FIXTURE + r'''
static uint16_t queued;
static const uint16_t value_handle = 15, cccd_handle = 16, smp_handle = 13;
uint32_t sd_ble_cfg_set(int id, const ble_cfg_t *cfg, uint32_t ram) {
  assert(cfg->conn_cfg.params.gatts_conn_cfg.hvn_tx_queue_size == 2);
  return NRF_SUCCESS;
}
uint32_t sd_ble_uuid_vs_add(const ble_uuid128_t *base, uint8_t *type) {
  *type = 4;
  return NRF_SUCCESS;
}
uint32_t sd_ble_gatts_service_add(int type, const ble_uuid_t *uuid, uint16_t *handle) {
  *handle = 14;
  return NRF_SUCCESS;
}
uint32_t sd_ble_gatts_characteristic_add(uint16_t service, const ble_gatts_char_md_t *md,
                                        const ble_gatts_attr_t *attr,
                                        ble_gatts_char_handles_t *handles) {
  *handles = (ble_gatts_char_handles_t){ .value_handle = value_handle, .cccd_handle = cccd_handle };
  return NRF_SUCCESS;
}
uint32_t sd_ble_gatts_value_get(uint16_t conn, uint16_t handle, ble_gatts_value_t *value) {
  assert(conn == expected_handle && handle == cccd_handle && value->len == 2);
  value->p_value[0] = 1;
  return NRF_SUCCESS;
}
uint32_t sd_ble_gatts_value_set(uint16_t conn, uint16_t handle, ble_gatts_value_t *value) {
  return NRF_SUCCESS;
}
uint32_t sd_ble_gatts_hvx(uint16_t conn, const ble_gatts_hvx_params_t *notify) {
  assert(conn == expected_handle && notify->handle == value_handle && !queued);
  ++queued;
  return NRF_SUCCESS;
}

extern void (*test_ble_event)(const ble_evt_t *, void *);

static void gap_event(unsigned id) {
  const ble_evt_t event = { .header.evt_id = id, .evt.gap_evt.conn_handle = expected_handle };
  test_ble_event(&event, NULL);
}

static void tx_complete(uint8_t count) {
  assert(count <= queued);
  queued -= count;
  const ble_evt_t event = {
    .header.evt_id = BLE_GATTS_EVT_HVN_TX_COMPLETE,
    .evt.gatts_evt = { .conn_handle = expected_handle, .params.hvn_tx_complete.count = count },
  };
  test_ble_event(&event, NULL);
}

static void exercise(bool batched) {
  int before_disconnect = disconnects, before_reboot = reboots;
  gap_event(BLE_GAP_EVT_CONNECTED);
  assert(rbos_nrf_ble_notify() == RBOS_OK && queued == 1);
  assert(request() == MGMT_ERR_EOK);
  ++queued;
  const ble_evt_t write = {
    .header.evt_id = BLE_GATTS_EVT_WRITE,
    .evt.gatts_evt = { .conn_handle = expected_handle, .params.write.handle = smp_handle },
  };
  test_ble_event(&write, NULL);
  rbos_mcumgr_poll();
  assert(disconnects == before_disconnect && reboots == before_reboot);

  if (!batched) {
    tx_complete(1);
    rbos_mcumgr_poll();
    assert(disconnects == before_disconnect && reboots == before_reboot);
    assert(rbos_nrf_ble_notify() == RBOS_BUSY);
  }
  tx_complete(batched ? 2 : 1);
  rbos_mcumgr_poll();
  rbos_mcumgr_poll();
  assert(disconnects == before_disconnect + 1 && reboots == before_reboot);
  gap_event(BLE_GAP_EVT_DISCONNECTED);
  rbos_mcumgr_poll();
  assert(reboots == before_reboot + 1);
}

int main(void) {
  assert(rbos_ble_init() == 0);
  expected_handle = 7;
  exercise(false);
  expected_handle = 9;
  exercise(true);
}
''', ['firmware/src/ble.c', 'firmware/src/mcumgr_reset.c', 'src/platform/nrf/ble.c'],
            (test_ble_advertising.PLATFORM_INCLUDE, '-DCONFIG_RBOS_BLE'))


GATTS_SDK = '''
#ifndef BLE_TEST_GATTS
#define BLE_TEST_GATTS
#define CONFIG_NRF_SDH_DISPATCH_MODEL_SCHED 1
#define CONFIG_NRF_SDH_BLE_TOTAL_LINK_COUNT 1
#define BLE_GATT_ATT_MTU_DEFAULT 23
#define BLE_GAP_CONN_SEC_MODE_SET_OPEN(p) (*(p) = 1)
enum { BLE_CONN_CFG_GATTS, BLE_GATTS_SRVC_TYPE_PRIMARY, BLE_GATTS_VLOC_STACK,
       BLE_GATT_HVX_NOTIFICATION, NRF_ERROR_RESOURCES, NRF_ERROR_BUSY,
       NRF_ERROR_INVALID_STATE, BLE_ERROR_INVALID_CONN_HANDLE, BLE_ERROR_GATTS_SYS_ATTR_MISSING };
typedef struct {
  struct {
    uint8_t conn_cfg_tag;
    struct { struct { uint8_t hvn_tx_queue_size; } gatts_conn_cfg; } params;
  } conn_cfg;
} ble_cfg_t;
typedef struct { uint8_t uuid128[16]; } ble_uuid128_t;
typedef struct { uint16_t value_handle, cccd_handle; } ble_gatts_char_handles_t;
typedef struct {
  uint8_t vloc, vlen;
  ble_gap_conn_sec_mode_t read_perm, write_perm;
} ble_gatts_attr_md_t;
typedef struct {
  struct { uint8_t read, notify; } char_props;
  ble_gatts_attr_md_t *p_cccd_md;
} ble_gatts_char_md_t;
typedef struct {
  ble_uuid_t *p_uuid;
  ble_gatts_attr_md_t *p_attr_md;
  uint16_t max_len;
} ble_gatts_attr_t;
typedef struct { uint16_t len; uint8_t *p_value; } ble_gatts_value_t;
typedef struct { uint16_t handle; uint8_t type; uint16_t *p_len; } ble_gatts_hvx_params_t;
uint32_t sd_ble_cfg_set(int, const ble_cfg_t *, uint32_t);
uint32_t sd_ble_uuid_vs_add(const ble_uuid128_t *, uint8_t *);
uint32_t sd_ble_gatts_service_add(int, const ble_uuid_t *, uint16_t *);
uint32_t sd_ble_gatts_characteristic_add(uint16_t, const ble_gatts_char_md_t *,
                                        const ble_gatts_attr_t *, ble_gatts_char_handles_t *);
uint32_t sd_ble_gatts_value_get(uint16_t, uint16_t, ble_gatts_value_t *);
uint32_t sd_ble_gatts_value_set(uint16_t, uint16_t, ble_gatts_value_t *);
uint32_t sd_ble_gatts_hvx(uint16_t, const ble_gatts_hvx_params_t *);
#endif
'''
