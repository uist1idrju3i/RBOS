#include <string.h>
#include <hal/nrf_ficr.h>
#include <ble_gatts.h>
#include <bm/bluetooth/ble_adv.h>
#include <bm/bluetooth/services/ble_mcumgr.h>
#include <bm/softdevice_handler/nrf_sdh.h>
#include <bm/softdevice_handler/nrf_sdh_ble.h>
#include <zephyr/logging/log.h>
#include "ble_runtime.h"
#include "rbos/ble_name.h"
#include "mcumgr_reset.h"
#if defined(CONFIG_RBOS_BLE)
#include "ble_peripheral.h"
#endif

LOG_MODULE_REGISTER(rbos_ble, CONFIG_RBOS_LOG_LEVEL);
BLE_ADV_DEF(advertising);
#if defined(CONFIG_RBOS_BLE)
static char default_name[RBOS_BLE_NAME_CAPACITY];
#endif

static struct ble_adv_data smp_scan_response(ble_uuid_t *uuid)
{
	*uuid = (ble_uuid_t) {
		.uuid = BLE_MCUMGR_SERVICE_UUID_SUB,
		.type = ble_mcumgr_service_uuid_type(),
	};
	return (struct ble_adv_data) {
#if defined(CONFIG_RBOS_BLE)
		.uuid_lists.more_available = { .uuid = uuid, .len = 1 },
#else
		.uuid_lists.complete = { .uuid = uuid, .len = 1 },
#endif
	};
}

static uint32_t set_device_name(const uint8_t *name, uint16_t size)
{
	ble_gap_conn_sec_mode_t security;
	BLE_GAP_CONN_SEC_MODE_SET_NO_ACCESS(&security);
	return sd_ble_gap_device_name_set(&security, name, size);
}

#if defined(CONFIG_RBOS_BLE)
enum rbos_status rbos_nrf_ble_advertise(const uint8_t *name, uint8_t size,
				      const uint8_t *manufacturer, uint8_t manufacturer_size)
{
	uint8_t previous[RBOS_BLE_NAME_MAX];
	uint16_t previous_size = sizeof(previous);
	if (sd_ble_gap_device_name_get(previous, &previous_size) ||
	    set_device_name(name, size)) return RBOS_IO_ERROR;

	struct ble_adv_data_manufacturer data = {0};
	if (manufacturer_size) {
		data.company_identifier = manufacturer[0] | ((uint16_t)manufacturer[1] << 8);
		data.data = (uint8_t *)manufacturer + 2;
		data.len = manufacturer_size - 2;
	}
	const struct ble_adv_data adv = {
		.name_type = BLE_ADV_DATA_FULL_NAME,
		.flags = BLE_GAP_ADV_FLAGS_LE_ONLY_GENERAL_DISC_MODE,
		.manufacturer_data = manufacturer_size ? &data : NULL,
	};
	ble_uuid_t uuid;
	const struct ble_adv_data scan = smp_scan_response(&uuid);
	ble_gap_adv_data_t previous_adv = advertising.adv_data;
	if (!ble_adv_data_update(&advertising, &adv, &scan)) return RBOS_OK;

	advertising.adv_data = previous_adv;
	if (set_device_name(previous, previous_size)) LOG_ERR("Unable to restore BLE device name");
	return RBOS_IO_ERROR;
}

enum rbos_status rbos_nrf_ble_close(void)
{
	const uint8_t empty = 0;
	enum rbos_status status = rbos_nrf_ble_set_value(&empty, 0);
	if (status != RBOS_OK) return status;
	return rbos_nrf_ble_advertise((const uint8_t *)default_name, strlen(default_name), NULL, 0);
}
#endif

static void on_ble_event(const ble_evt_t *evt, void *context)
{
	ARG_UNUSED(context);
#if defined(CONFIG_RBOS_BLE)
	if (!rbos_nrf_ble_event(evt)) return;
#endif
	uint32_t result = NRF_SUCCESS;
	switch (evt->header.evt_id) {
	case BLE_GAP_EVT_CONNECTED:
		LOG_INF("BLE connected");
		rbos_mcumgr_connected(evt->evt.gap_evt.conn_handle);
		break;
	case BLE_GAP_EVT_DISCONNECTED:
		LOG_INF("BLE disconnected reason=0x%02x", evt->evt.gap_evt.params.disconnected.reason);
		rbos_mcumgr_disconnected(evt->evt.gap_evt.conn_handle);
		break;
	case BLE_GATTS_EVT_HVN_TX_COMPLETE:
		rbos_mcumgr_notification_sent(evt->evt.gatts_evt.conn_handle);
		break;
	case BLE_GAP_EVT_PHY_UPDATE_REQUEST:
		LOG_INF("BLE PHY request tx=0x%02x rx=0x%02x",
			evt->evt.gap_evt.params.phy_update_request.peer_preferred_phys.tx_phys,
			evt->evt.gap_evt.params.phy_update_request.peer_preferred_phys.rx_phys);
		break;
	case BLE_GAP_EVT_PHY_UPDATE:
		LOG_INF("BLE PHY update status=0x%02x", evt->evt.gap_evt.params.phy_update.status);
		break;
	case BLE_GAP_EVT_DATA_LENGTH_UPDATE_REQUEST:
		LOG_INF("BLE data length request tx=%u rx=%u",
			evt->evt.gap_evt.params.data_length_update_request.peer_params.max_tx_octets,
			evt->evt.gap_evt.params.data_length_update_request.peer_params.max_rx_octets);
		break;
	case BLE_GAP_EVT_DATA_LENGTH_UPDATE:
		LOG_INF("BLE data length updated tx=%u rx=%u",
			evt->evt.gap_evt.params.data_length_update.effective_params.max_tx_octets,
			evt->evt.gap_evt.params.data_length_update.effective_params.max_rx_octets);
		break;
	case BLE_GATTS_EVT_EXCHANGE_MTU_REQUEST:
		LOG_INF("BLE ATT MTU request rx=%u", evt->evt.gatts_evt.params.exchange_mtu_request.client_rx_mtu);
		break;
	case BLE_GATTS_EVT_SYS_ATTR_MISSING:
		LOG_INF("BLE system attributes missing");
		result = sd_ble_gatts_sys_attr_set(evt->evt.gatts_evt.conn_handle, NULL, 0, 0);
		break;
	case BLE_GAP_EVT_SEC_PARAMS_REQUEST:
		LOG_INF("BLE security parameters requested; pairing unsupported");
		result = sd_ble_gap_sec_params_reply(evt->evt.gap_evt.conn_handle,
			BLE_GAP_SEC_STATUS_PAIRING_NOT_SUPP, NULL, NULL);
		break;
	case BLE_GAP_EVT_SEC_INFO_REQUEST:
		LOG_INF("BLE security information requested; no stored bond");
		result = sd_ble_gap_sec_info_reply(evt->evt.gap_evt.conn_handle, NULL);
		break;
	case BLE_GATTS_EVT_TIMEOUT:
		LOG_INF("BLE GATTS timeout source=%u", evt->evt.gatts_evt.params.timeout.src);
		break;
	default:
		break;
	}
	if (result) LOG_ERR("BLE reply event=0x%04x error=%#x", evt->header.evt_id, result);
}
NRF_SDH_BLE_OBSERVER(rbos_ble, on_ble_event, NULL, USER_LOW);

static void on_adv_event(struct ble_adv *adv, const struct ble_adv_evt *evt)
{
	ARG_UNUSED(adv);
	if (evt->evt_type == BLE_ADV_EVT_ERROR) LOG_ERR("Advertising error %#x", evt->error.reason);
}

uint32_t rbos_ble_stop_advertising(void)
{
	return ble_adv_stop(&advertising);
}

int rbos_ble_init(void)
{
	int err = nrf_sdh_enable_request();
	if (err) return err;
#if defined(CONFIG_RBOS_BLE)
	uint32_t cfg_result = rbos_nrf_ble_configure();
	if (cfg_result) {
		LOG_ERR("BLE notification queue configuration failed: %#x", cfg_result);
		return -EIO;
	}
#endif
	err = nrf_sdh_ble_enable(CONFIG_NRF_SDH_BLE_CONN_TAG);
	if (err) return err;
	uint8_t device_id[8];
	char name[RBOS_BLE_NAME_CAPACITY];
	rbos_ble_device_id_bytes(nrf_ficr_deviceid_get(NRF_FICR, 0),
	                         nrf_ficr_deviceid_get(NRF_FICR, 1), device_id);
	err = rbos_ble_name_generate(name, sizeof(name), CONFIG_RBOS_BLE_NAME_PREFIX, device_id);
	if (err) return err;
	uint32_t result = set_device_name((const uint8_t *)name, strlen(name));
	if (result) return -EIO;
	err = rbos_mcumgr_init();
	if (err) return err;
#if defined(CONFIG_RBOS_BLE)
	strcpy(default_name, name);
	result = rbos_nrf_ble_add();
	if (result) {
		LOG_ERR("Ruby GATT service registration failed: %#x", result);
		return -EIO;
	}
#endif
	ble_uuid_t uuid;
	struct ble_adv_config config = {
		.conn_cfg_tag = CONFIG_NRF_SDH_BLE_CONN_TAG,
		.evt_handler = on_adv_event,
		.adv_data = {
			.name_type = BLE_ADV_DATA_FULL_NAME,
			.flags = BLE_GAP_ADV_FLAGS_LE_ONLY_GENERAL_DISC_MODE,
		},
		.sr_data = smp_scan_response(&uuid),
	};
	result = ble_adv_init(&advertising, &config);
	if (result) return -EIO;
	result = ble_adv_start(&advertising, BLE_ADV_MODE_FAST);
	return result ? -EIO : 0;
}
