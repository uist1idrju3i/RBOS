#include <string.h>
#include <bm/bm_irq.h>
#include <nrfx_twim.h>
#include <zephyr/irq.h>
#include <zephyr/kernel.h>
#include "adc_pins.h"
#include "i2c.h"
#include "pwm_policy.h"
#if defined(CONFIG_RBOS_NFC)
#include "nfc.h"
#endif
#if defined(CONFIG_RBOS_UART)
#include "uart_policy.h"
#endif

#define I2C_NODE DT_NODELABEL(rbos_i2c_port)
#define I2C_SCL DT_PROP(I2C_NODE, scl_pin)
#define I2C_SDA DT_PROP(I2C_NODE, sda_pin)
#define I2C_IRQ NRFX_IRQ_NUMBER_GET(NRF_TWIM21)
#define I2C_PRIO 7
#define I2C_STOP_TIMEOUT_US 1000u
#define I2C_USES(pin) ((pin) == I2C_SCL || (pin) == I2C_SDA)
#define I2C_PIN_VALID(pin) ((pin) < 7 || ((pin) >= 32 && (pin) < 48) || \
                            ((pin) >= 64 && (pin) < 75))

BUILD_ASSERT(DT_NODE_HAS_STATUS_OKAY(I2C_NODE), "RBOS I2C requires a pin overlay");
BUILD_ASSERT(I2C_PIN_VALID(I2C_SCL) && I2C_PIN_VALID(I2C_SDA) && I2C_SCL != I2C_SDA,
             "Invalid RBOS I2C pins");
BUILD_ASSERT(!RBOS_ADC_UART_CONFLICT && !IS_ENABLED(CONFIG_SERIAL) &&
             !IS_ENABLED(CONFIG_NRFX_SPIM21) && !IS_ENABLED(CONFIG_NRFX_SPIS21) &&
             !IS_ENABLED(CONFIG_NRFX_TWIS21) &&
             !DT_NODE_HAS_STATUS_OKAY(DT_NODELABEL(spi21)) &&
             !DT_NODE_HAS_STATUS_OKAY(DT_NODELABEL(i2c21)) &&
             I2C_IRQ == 199 && I2C_IRQ != NRFX_IRQ_NUMBER_GET(BOARD_CONSOLE_UARTE_INST),
             "SERIAL21 may only be owned by RBOS I2C");
BUILD_ASSERT(!I2C_USES(RBOS_ADC_PIN) && !I2C_USES(RBOS_PWM_PIN) &&
             !I2C_USES(BOARD_PIN_LED_0) &&
             !I2C_USES(BOARD_CONSOLE_UARTE_PIN_TX) && !I2C_USES(BOARD_CONSOLE_UARTE_PIN_CTS),
             "I2C pin conflicts with another board function");
#if defined(CONFIG_RBOS_UART)
BUILD_ASSERT(!I2C_USES(RBOS_UART_TX) && !I2C_USES(RBOS_UART_RX), "I2C pin conflicts with UART");
#endif
#if defined(CONFIG_RBOS_NFC)
BUILD_ASSERT(!I2C_USES(RBOS_NFC_PIN_1) && !I2C_USES(RBOS_NFC_PIN_2), "I2C pin conflicts with NFC");
#endif
#define I2C_EXCLUDE_GPIO(node) \
  BUILD_ASSERT(!I2C_USES(DT_PROP(node, pin)), "I2C pin conflicts with GPIO/Button");
DT_FOREACH_CHILD_STATUS_OKAY(DT_NODELABEL(rbos_gpio_pins), I2C_EXCLUDE_GPIO)
I2C_EXCLUDE_GPIO(DT_ALIAS(sw0))
I2C_EXCLUDE_GPIO(DT_ALIAS(sw1))
I2C_EXCLUDE_GPIO(DT_ALIAS(sw2))
I2C_EXCLUDE_GPIO(DT_ALIAS(sw3))
#undef I2C_EXCLUDE_GPIO

static nrfx_twim_t instance = NRFX_TWIM_INSTANCE(NRF_TWIM21);
static uint8_t tx_dma[RBOS_I2C_CAPACITY] __aligned(4);
static uint8_t rx_dma[RBOS_I2C_CAPACITY] __aligned(4);
static bool opened, reading, stop_pending;
static enum rbos_status result;
static uint16_t transferred;

static void complete(nrfx_twim_event_t const *event, void *context)
{
  (void)context;
  switch (event->type) {
  case NRFX_TWIM_EVT_ADDRESS_NACK:
    transferred = 0;
    result = RBOS_OK;
    break;
  case NRFX_TWIM_EVT_DATA_NACK:
    transferred = reading ? 0 : nrf_twim_txd_amount_get(instance.p_twim);
    if (transferred) --transferred;
    result = RBOS_OK;
    break;
  case NRFX_TWIM_EVT_DONE:
    transferred = reading ? nrf_twim_rxd_amount_get(instance.p_twim)
                          : nrf_twim_txd_amount_get(instance.p_twim);
    result = RBOS_OK;
    break;
  default:
    result = RBOS_IO_ERROR;
    break;
  }
}

ISR_DIRECT_DECLARE(rbos_i2c_irq)
{
  if (!stop_pending) nrfx_twim_irq_handler(&instance);
  return 0;
}

static void uninit(void)
{
  NRF_TWIM_Type *reg = instance.p_twim;
  nrfx_twim_uninit(&instance);
  (void)nrf_twim_errorsrc_get_and_clear(reg);
  nrf_twim_event_clear(reg, NRF_TWIM_EVENT_STOPPED);
  nrf_twim_event_clear(reg, NRF_TWIM_EVENT_ERROR);
  nrf_twim_event_clear(reg, NRF_TWIM_EVENT_SUSPENDED);
  nrf_twim_event_clear(reg, NRF_TWIM_EVENT_RXSTARTED);
  nrf_twim_event_clear(reg, NRF_TWIM_EVENT_TXSTARTED);
  nrf_twim_event_clear(reg, NRF_TWIM_EVENT_LASTRX);
  nrf_twim_event_clear(reg, NRF_TWIM_EVENT_LASTTX);
  NVIC_ClearPendingIRQ((IRQn_Type)I2C_IRQ);
  stop_pending = false;
}

void rbos_nrf_i2c_service(void)
{
  unsigned int key = irq_lock();
  if (stop_pending && nrf_twim_event_check(instance.p_twim, NRF_TWIM_EVENT_STOPPED))
    uninit();
  irq_unlock(key);
}

enum rbos_status rbos_nrf_i2c_open(uint32_t frequency)
{
  nrfx_twim_config_t config = NRFX_TWIM_DEFAULT_CONFIG(I2C_SCL, I2C_SDA);
  if (frequency != 100000 && frequency != 400000) return RBOS_UNSUPPORTED;
  if (opened) return RBOS_BUSY;
  if (!nrf_gpio_pin_present_check(I2C_SCL) || !nrf_gpio_pin_present_check(I2C_SDA))
    return RBOS_INVALID_PIN;
  rbos_nrf_i2c_service();
  if (stop_pending) return RBOS_IO_ERROR;
  if (frequency == 400000) config.frequency = NRF_TWIM_FREQ_400K;
  config.interrupt_priority = I2C_PRIO;
  BM_IRQ_DIRECT_CONNECT(I2C_IRQ, I2C_PRIO, rbos_i2c_irq, 0);
  if (nrfx_twim_init(&instance, &config, complete, NULL)) return RBOS_IO_ERROR;
  nrfx_twim_enable(&instance);
  result = RBOS_OK;
  opened = true;
  return RBOS_OK;
}

enum rbos_status rbos_nrf_i2c_start(uint8_t address, const uint8_t *tx, uint16_t tx_count,
                                   uint16_t rx_count)
{
  if (!opened || address > 127 || tx_count > sizeof(tx_dma) || rx_count > sizeof(rx_dma) ||
      (tx_count && !tx) || (!tx_count && !rx_count)) return RBOS_IO_ERROR;
  unsigned int key = irq_lock();
  if (result == RBOS_PENDING) { irq_unlock(key); return RBOS_BUSY; }
  if (tx_count) memcpy(tx_dma, tx, tx_count);
  nrfx_twim_xfer_desc_t transfer = tx_count && rx_count ?
    (nrfx_twim_xfer_desc_t)NRFX_TWIM_XFER_DESC_TXRX(address, tx_dma, tx_count, rx_dma, rx_count) :
    tx_count ? (nrfx_twim_xfer_desc_t)NRFX_TWIM_XFER_DESC_TX(address, tx_dma, tx_count) :
               (nrfx_twim_xfer_desc_t)NRFX_TWIM_XFER_DESC_RX(address, rx_dma, rx_count);
  transferred = 0;
  reading = rx_count != 0;
  result = nrfx_twim_xfer(&instance, &transfer, 0) ? RBOS_IO_ERROR : RBOS_PENDING;
  enum rbos_status status = result == RBOS_PENDING ? RBOS_OK : result;
  irq_unlock(key);
  return status;
}

enum rbos_status rbos_nrf_i2c_poll(uint8_t *rx, uint16_t *count)
{
  if (!opened) return RBOS_IO_ERROR;
  unsigned int key = irq_lock();
  enum rbos_status status = result;
  if (status == RBOS_OK) {
    if (rx && reading) memcpy(rx, rx_dma, transferred);
    *count = transferred;
  }
  irq_unlock(key);
  return status;
}

bool rbos_nrf_i2c_busy(void)
{
  unsigned int key = irq_lock();
  bool busy = (opened && result == RBOS_PENDING) ||
    (stop_pending && !nrf_twim_event_check(instance.p_twim, NRF_TWIM_EVENT_STOPPED));
  irq_unlock(key);
  return busy;
}

void rbos_nrf_i2c_close(void)
{
  if (!opened) return;
  unsigned int key = irq_lock();
  if (result == RBOS_PENDING &&
      !nrf_twim_event_check(instance.p_twim, NRF_TWIM_EVENT_STOPPED)) {
    nrf_twim_shorts_set(instance.p_twim, 0);
    nrf_twim_task_trigger(instance.p_twim, NRF_TWIM_TASK_RESUME);
    nrf_twim_task_trigger(instance.p_twim, NRF_TWIM_TASK_STOP);
    for (unsigned int elapsed = 0; elapsed < I2C_STOP_TIMEOUT_US &&
         !nrf_twim_event_check(instance.p_twim, NRF_TWIM_EVENT_STOPPED); ++elapsed)
      k_busy_wait(1);
    stop_pending = !nrf_twim_event_check(instance.p_twim, NRF_TWIM_EVENT_STOPPED);
  }
  if (stop_pending) {
    nrf_twim_int_disable(instance.p_twim, NRF_TWIM_ALL_INTS_MASK);
    NVIC_ClearPendingIRQ((IRQn_Type)I2C_IRQ);
  } else {
    uninit();
  }
  opened = false;
  irq_unlock(key);
}
