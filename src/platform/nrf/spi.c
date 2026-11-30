#include <string.h>
#include <bm/bm_irq.h>
#include <nrfx_spim.h>
#include <zephyr/irq.h>
#include <zephyr/kernel.h>
#include "adc_pins.h"
#include "pwm_policy.h"
#include "spi.h"
#if defined(CONFIG_RBOS_NFC)
#include "nfc.h"
#endif
#if defined(CONFIG_RBOS_UART)
#include "uart_policy.h"
#endif

#define SPI_NODE DT_NODELABEL(rbos_spi_port)
#define SPI_SCK DT_PROP(SPI_NODE, sck_pin)
#define SPI_MOSI DT_PROP(SPI_NODE, mosi_pin)
#define SPI_MISO DT_PROP(SPI_NODE, miso_pin)
#define SPI_IRQ NRFX_IRQ_NUMBER_GET(NRF_SPIM22)
#define SPI_PRIO 7
#define SPI_USES(pin) ((pin) == SPI_SCK || (pin) == SPI_MOSI || (pin) == SPI_MISO)
#define SPI_PIN_VALID(pin) ((pin) < 7 || ((pin) >= 32 && (pin) < 48) || \
                            ((pin) >= 64 && (pin) < 75))
#define SPI_STOP_TIMEOUT_US 1000u

BUILD_ASSERT(DT_NODE_HAS_STATUS_OKAY(SPI_NODE), "RBOS SPI requires a pin overlay");
BUILD_ASSERT(SPI_PIN_VALID(SPI_SCK) && SPI_PIN_VALID(SPI_MOSI) && SPI_PIN_VALID(SPI_MISO) &&
             SPI_SCK != SPI_MOSI && SPI_SCK != SPI_MISO && SPI_MOSI != SPI_MISO,
             "Invalid RBOS SPI pins");
BUILD_ASSERT(!IS_ENABLED(CONFIG_SERIAL) &&
             !IS_ENABLED(CONFIG_NRFX_TWIM22) && !IS_ENABLED(CONFIG_NRFX_TWIS22) &&
             !IS_ENABLED(CONFIG_NRFX_SPIS22) &&
             !DT_NODE_HAS_STATUS_OKAY(DT_NODELABEL(spi22)) &&
             !DT_NODE_HAS_STATUS_OKAY(DT_NODELABEL(i2c22)) &&
             !DT_NODE_HAS_STATUS_OKAY(DT_NODELABEL(uart22)) &&
             SPI_IRQ == 200 && SPI_IRQ != NRFX_IRQ_NUMBER_GET(BOARD_CONSOLE_UARTE_INST),
             "SERIAL22 may only be owned by RBOS SPI");
BUILD_ASSERT(!SPI_USES(RBOS_ADC_PIN) && !SPI_USES(RBOS_PWM_PIN) &&
             !SPI_USES(BOARD_PIN_LED_0) &&
             !SPI_USES(BOARD_CONSOLE_UARTE_PIN_TX) && !SPI_USES(BOARD_CONSOLE_UARTE_PIN_CTS),
             "SPI pin conflicts with another board function");
#if defined(CONFIG_RBOS_UART)
BUILD_ASSERT(!SPI_USES(RBOS_UART_TX) && !SPI_USES(RBOS_UART_RX), "SPI pin conflicts with UART");
#endif
#if defined(CONFIG_RBOS_NFC)
BUILD_ASSERT(!SPI_USES(RBOS_NFC_PIN_1) && !SPI_USES(RBOS_NFC_PIN_2), "SPI pin conflicts with NFC");
#endif
#if defined(CONFIG_RBOS_I2C)
BUILD_ASSERT(!SPI_USES(DT_PROP(DT_NODELABEL(rbos_i2c_port), scl_pin)) &&
             !SPI_USES(DT_PROP(DT_NODELABEL(rbos_i2c_port), sda_pin)),
             "SPI pin conflicts with I2C");
#endif
#define SPI_EXCLUDE_GPIO(node) \
  BUILD_ASSERT(!SPI_USES(DT_PROP(node, pin)), "SPI pin conflicts with GPIO/Button");
DT_FOREACH_CHILD_STATUS_OKAY(DT_NODELABEL(rbos_gpio_pins), SPI_EXCLUDE_GPIO)
SPI_EXCLUDE_GPIO(DT_ALIAS(sw0))
SPI_EXCLUDE_GPIO(DT_ALIAS(sw1))
SPI_EXCLUDE_GPIO(DT_ALIAS(sw2))
SPI_EXCLUDE_GPIO(DT_ALIAS(sw3))
#undef SPI_EXCLUDE_GPIO

static nrfx_spim_t instance = NRFX_SPIM_INSTANCE(NRF_SPIM22);
static uint8_t tx_dma[RBOS_SPI_CAPACITY] __aligned(4);
static uint8_t rx_dma[RBOS_SPI_CAPACITY] __aligned(4);
static bool opened, stop_pending;
static enum rbos_status result;

static void complete(nrfx_spim_event_t const *event, void *context)
{
  (void)context;
  result = nrf_spim_tx_amount_get(instance.p_reg) == event->xfer_desc.tx_length &&
           nrf_spim_rx_amount_get(instance.p_reg) == event->xfer_desc.rx_length ?
           RBOS_OK : RBOS_IO_ERROR;
}

ISR_DIRECT_DECLARE(rbos_spi_irq)
{
  if (!stop_pending) nrfx_spim_irq_handler(&instance);
  return 0;
}

static void uninit(void)
{
  nrfx_spim_uninit(&instance);
  nrf_spim_event_clear(instance.p_reg, NRF_SPIM_EVENT_END);
  nrf_spim_event_clear(instance.p_reg, NRF_SPIM_EVENT_STARTED);
  nrf_spim_event_clear(instance.p_reg, NRF_SPIM_EVENT_STOPPED);
  NVIC_ClearPendingIRQ((IRQn_Type)SPI_IRQ);
}

void rbos_nrf_spi_service(void)
{
  unsigned int key = irq_lock();
  if (stop_pending && nrf_spim_event_check(instance.p_reg, NRF_SPIM_EVENT_STOPPED)) {
    uninit();
    stop_pending = false;
  }
  irq_unlock(key);
}

enum rbos_status rbos_nrf_spi_configure(uint32_t frequency, uint8_t mode, bool lsb_first)
{
  if (mode > 3) return RBOS_UNSUPPORTED;
  if (!nrf_gpio_pin_present_check(SPI_SCK) || !nrf_gpio_pin_present_check(SPI_MOSI) ||
      !nrf_gpio_pin_present_check(SPI_MISO)) return RBOS_INVALID_PIN;
  rbos_nrf_spi_service();
  if (stop_pending) return RBOS_IO_ERROR;
  nrfx_spim_config_t config =
    NRFX_SPIM_DEFAULT_CONFIG(SPI_SCK, SPI_MOSI, SPI_MISO, NRF_SPIM_PIN_NOT_CONNECTED);
  const nrf_spim_mode_t modes[] = { NRF_SPIM_MODE_0, NRF_SPIM_MODE_1,
                                  NRF_SPIM_MODE_2, NRF_SPIM_MODE_3 };
  config.frequency = frequency;
  config.mode = modes[mode];
  config.bit_order = lsb_first ? NRF_SPIM_BIT_ORDER_LSB_FIRST : NRF_SPIM_BIT_ORDER_MSB_FIRST;
  config.orc = 0;
  config.irq_priority = SPI_PRIO;
  if (opened) {
    if (rbos_nrf_spi_busy()) return RBOS_BUSY;
    return nrfx_spim_reconfigure(&instance, &config) ? RBOS_IO_ERROR : RBOS_OK;
  }
  BM_IRQ_DIRECT_CONNECT(SPI_IRQ, SPI_PRIO, rbos_spi_irq, 0);
  if (nrfx_spim_init(&instance, &config, complete, NULL)) return RBOS_IO_ERROR;
  result = RBOS_OK;
  opened = true;
  return RBOS_OK;
}

enum rbos_status rbos_nrf_spi_start(const uint8_t *tx, uint16_t tx_count, uint16_t rx_count)
{
  if (!opened || tx_count > sizeof(tx_dma) || rx_count > sizeof(rx_dma) ||
      (tx_count && !tx) || (!tx_count && !rx_count)) return RBOS_IO_ERROR;
  unsigned int key = irq_lock();
  if (result == RBOS_PENDING) { irq_unlock(key); return RBOS_BUSY; }
  if (tx_count) memcpy(tx_dma, tx, tx_count);
  nrfx_spim_xfer_desc_t transfer = NRFX_SPIM_XFER_TRX(tx_dma, tx_count, rx_dma, rx_count);
  nrf_spim_event_clear(instance.p_reg, NRF_SPIM_EVENT_STOPPED);
  result = nrfx_spim_xfer(&instance, &transfer, 0) ? RBOS_IO_ERROR : RBOS_PENDING;
  enum rbos_status status = result == RBOS_PENDING ? RBOS_OK : result;
  irq_unlock(key);
  return status;
}

enum rbos_status rbos_nrf_spi_poll(uint8_t *rx, uint16_t rx_count)
{
  if (!opened || rx_count > sizeof(rx_dma) || (rx_count && !rx)) return RBOS_IO_ERROR;
  unsigned int key = irq_lock();
  enum rbos_status status = result;
  if (status == RBOS_OK && rx_count) memcpy(rx, rx_dma, rx_count);
  irq_unlock(key);
  return status;
}

bool rbos_nrf_spi_busy(void)
{
  unsigned int key = irq_lock();
  bool busy = (opened && result == RBOS_PENDING) ||
    (stop_pending && !nrf_spim_event_check(instance.p_reg, NRF_SPIM_EVENT_STOPPED));
  irq_unlock(key);
  return busy;
}

void rbos_nrf_spi_close(void)
{
  if (!opened) return;
  unsigned int key = irq_lock();
  if (result == RBOS_PENDING) {
    if (nrf_spim_event_check(instance.p_reg, NRF_SPIM_EVENT_END))
      nrfx_spim_irq_handler(&instance);
    if (result == RBOS_PENDING) {
      nrf_spim_task_trigger(instance.p_reg, NRF_SPIM_TASK_STOP);
      for (unsigned int elapsed = 0; elapsed < SPI_STOP_TIMEOUT_US &&
           !nrf_spim_event_check(instance.p_reg, NRF_SPIM_EVENT_STOPPED); ++elapsed)
        k_busy_wait(1);
      stop_pending = !nrf_spim_event_check(instance.p_reg, NRF_SPIM_EVENT_STOPPED);
    }
  }
  if (stop_pending) {
    nrf_spim_int_disable(instance.p_reg, NRF_SPIM_ALL_INTS_MASK);
    NVIC_ClearPendingIRQ((IRQn_Type)SPI_IRQ);
  } else {
    uninit();
  }
  opened = false;
  irq_unlock(key);
}
