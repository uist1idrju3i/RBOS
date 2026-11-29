#include <errno.h>
#include <string.h>
#include <bm/fs/bm_zms.h>
#include <bm/storage/bm_storage_backends.h>
#include <zephyr/devicetree.h>
#include <zephyr/sys/atomic.h>
#include <zephyr/sys/util.h>
#include "storage.h"

#define STORE DT_NODELABEL(rbos_product_storage)
#define START DT_REG_ADDR(STORE)
#define SIZE DT_REG_SIZE(STORE)
#define END (START + SIZE)
#define OUTSIDE(node) (END <= DT_REG_ADDR(node) || START >= DT_REG_ADDR(node) + DT_REG_SIZE(node))
#define CHECK_OUTSIDE(label) \
  BUILD_ASSERT(OUTSIDE(DT_NODELABEL(label)), "Product storage overlaps " #label)

CHECK_OUTSIDE(boot_partition);
CHECK_OUTSIDE(storage_partition);
CHECK_OUTSIDE(slot0_partition);
CHECK_OUTSIDE(slot1_partition);
CHECK_OUTSIDE(softdevice_partition);
CHECK_OUTSIDE(metadata_partition);
BUILD_ASSERT(START == 0x9c00 && SIZE == 1024, "Unexpected product storage layout");
BUILD_ASSERT(IS_ENABLED(CONFIG_BM_STORAGE_BACKEND_SD) && IS_ENABLED(CONFIG_BM_ZMS_DATA_CRC),
             "Product storage requires async SoftDevice storage and ZMS data CRC");
BUILD_ASSERT(!IS_ENABLED(CONFIG_RBOS_RETENTION_FIXTURE) && !IS_ENABLED(CONFIG_SETTINGS),
             "Test retention and settings are separate from product storage");

static struct bm_zms_fs fs;
static atomic_t state = ATOMIC_INIT(RBOS_PENDING);
static uint8_t pending[ROUND_UP(RBOS_STORAGE_RECORD_MAX, 16)] __aligned(16);

static void complete(const struct bm_zms_evt *event)
{
  atomic_set(&state, event->result < 0 ? RBOS_IO_ERROR : RBOS_OK);
}

void rbos_nrf_storage_start(void)
{
  const struct bm_zms_fs_config config = {
    .offset = START,
    .sector_size = SIZE / 2,
    .sector_count = 2,
    .evt_handler = complete,
    .storage_api = &bm_storage_sd_api,
  };
  if (bm_zms_mount(&fs, &config) < 0) atomic_set(&state, RBOS_IO_ERROR);
}

bool rbos_nrf_storage_busy(void)
{
  return atomic_get(&state) == RBOS_PENDING || bm_storage_is_busy(&fs.zms_bm_storage);
}

enum rbos_status rbos_nrf_storage_status(void *context)
{
  (void)context;
  return atomic_get(&state);
}

enum rbos_status rbos_nrf_storage_read(void *context, uint8_t key, uint8_t *record, uint8_t *size)
{
  (void)context;
  ssize_t result = bm_zms_read_hist(&fs, key, record, RBOS_STORAGE_RECORD_MAX, 0);
  if (result != -ENOENT && (result <= 0 || result > RBOS_STORAGE_RECORD_MAX)) return RBOS_IO_ERROR;
  *size = result == -ENOENT ? 0 : (uint8_t)result;
  return RBOS_OK;
}

enum rbos_status rbos_nrf_storage_write(void *context, uint8_t key, const uint8_t *record, uint8_t size)
{
  (void)context;
  if (!atomic_cas(&state, RBOS_OK, RBOS_PENDING)) return RBOS_BUSY;
  ssize_t result;
  if (size) {
    memcpy(pending, record, size);
    result = bm_zms_write(&fs, key, pending, size);
  } else {
    result = bm_zms_delete(&fs, key);
  }
  if (result < 0) {
    atomic_set(&state, RBOS_IO_ERROR);
    return RBOS_IO_ERROR;
  }
  return RBOS_OK;
}
