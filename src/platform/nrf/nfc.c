#include <nfc_t2t_lib.h>
#include <nrf_error.h>
#include <nrf_sd_def.h>
#include <nrf_sdm.h>
#include <nrfx.h>
#include <zephyr/devicetree.h>
#include <zephyr/sys/util.h>
#include "rbos/nfc.h"
#include "nfc.h"

BUILD_ASSERT(IS_ENABLED(CONFIG_BM_NFC_PLATFORM) && IS_ENABLED(CONFIG_NRFX_NFCT) &&
             IS_ENABLED(CONFIG_SOFTDEVICE_S115));
BUILD_ASSERT(CONFIG_BM_NFCT_IRQ_PRIORITY > 4 && CONFIG_BM_NFCT_IRQ_PRIORITY <= 7,
             "NFCT must be able to call S115 for HFCLK");
BUILD_ASSERT(RBOS_NFC_NDEF_MAX <= NFC_T2T_MAX_PAYLOAD_SIZE);
BUILD_ASSERT(NRFX_NFCT_CONFIG_TIMER_INSTANCE_ID == 24 &&
             !(SD_TIMER2X_INSTANCES_USED & BIT(4)) &&
             !DT_NODE_EXISTS(DT_NODELABEL(timer24)) &&
             !DT_NODE_EXISTS(DT_NODELABEL(nfct)),
             "BM NFC must have exclusive use of NFCT and TIMER24");

static bool configured;
static bool active;

static void event(void *context, nfc_t2t_event_t kind, const uint8_t *data, size_t size)
{
  (void)context;
  (void)kind;
  (void)data;
  (void)size;
}

enum rbos_status rbos_nrf_nfc_start(void *context, const uint8_t *ndef, uint16_t size)
{
  (void)context;
  if (active) return RBOS_BUSY;
  uint8_t enabled;
  if (!ndef || !size || sd_softdevice_is_enabled(&enabled) != NRF_SUCCESS || !enabled)
    return RBOS_IO_ERROR;
  if (!configured) {
    if (nfc_t2t_setup(event, NULL)) return RBOS_IO_ERROR;
    configured = true;
  }
  if (nfc_t2t_payload_set(ndef, size)) return RBOS_IO_ERROR;
  if (nfc_t2t_emulation_start()) {
    (void)nfc_t2t_payload_set(NULL, 0);
    return RBOS_IO_ERROR;
  }
  active = true;
  return RBOS_OK;
}

enum rbos_status rbos_nrf_nfc_stop(void *context)
{
  (void)context;
  if (!active) return RBOS_OK;
  if (nfc_t2t_emulation_stop()) return RBOS_IO_ERROR;
  active = false;
  (void)nfc_t2t_payload_set(NULL, 0);
  return RBOS_OK;
}

bool rbos_nrf_nfc_active(void)
{
  return active;
}
