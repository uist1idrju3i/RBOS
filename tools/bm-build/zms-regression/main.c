#include <errno.h>
#include <string.h>
#include <zephyr/kernel.h>
#include <zephyr/ztest.h>
#include <bm/fs/bm_zms.h>
#include <bm/storage/bm_storage_backends.h>

#define SECTOR_SIZE 512U
#define ATE_SIZE 16U
static uint8_t memory[SECTOR_SIZE * 2];
K_SEM_DEFINE(event_sem, 0, 1);
static struct bm_zms_fs fs;
static int event_result;

static void event_handler(const struct bm_zms_evt *event)
{
	event_result = event->result;
	k_sem_give(&event_sem);
}

static void complete(void)
{
	zassert_ok(k_sem_take(&event_sem, K_MSEC(100)));
	zassert_ok(event_result);
}

static void fill_log(void)
{
	const struct bm_zms_fs_config config = {
		.offset = (off_t)memory, .sector_size = SECTOR_SIZE,
		.sector_count = 2, .evt_handler = event_handler,
		.storage_api = &bm_storage_native_sim_api,
	};
	uint8_t external[20] = {1};
	uint8_t fill[2] = {1};

	memset(memory, 0xff, sizeof(memory));
	memset(&fs, 0, sizeof(fs));
	zassert_ok(bm_zms_mount(&fs, &config));
	complete();
	zassert_equal(bm_zms_write(&fs, 1, external, sizeof(external)), sizeof(external));
	complete();
	for (unsigned int i = 0; i < 70; i++) {
		if ((fs.ate_wra >> 32) == 1 && fs.ate_wra < fs.data_wra + ATE_SIZE) {
			return;
		}
		fill[1]++;
		zassert_equal(bm_zms_write(&fs, 2, fill, sizeof(fill)), sizeof(fill));
		complete();
	}
	zassert_unreachable("Sector did not fill");
}

ZTEST(rbos_zms, pending_write_keeps_application_length)
{
	uint8_t data[3] = {1, 0x5a, 0x5b}, output[32];

	fill_log();
	zassert_equal(bm_zms_write(&fs, 2, data, sizeof(data)), sizeof(data));
	complete();
	zassert_equal(bm_zms_read_hist(&fs, 2, output, sizeof(output), 0), sizeof(data));
	zassert_mem_equal(output, data, sizeof(data));
}

ZTEST(rbos_zms, pending_delete_keeps_zero_length)
{
	uint8_t output[32];

	fill_log();
	zassert_ok(bm_zms_delete(&fs, 2));
	complete();
	zassert_ok(bm_zms_delete(&fs, 1));
	complete();
	zassert_equal(bm_zms_read_hist(&fs, 1, output, sizeof(output), 0), -ENOENT);
}

ZTEST_SUITE(rbos_zms, NULL, NULL, NULL, NULL, NULL);
