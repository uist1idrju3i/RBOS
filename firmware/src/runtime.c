#include <string.h>
#include <bm/bm_scheduler.h>
#include <zephyr/kernel.h>
#include <zephyr/logging/log.h>
#include <zephyr/logging/log_ctrl.h>
#include "runtime.h"
#include "mcumgr_reset.h"
#include "rbos/native.h"
#include "rbos/bindings.h"
#if defined(CONFIG_RBOS_I2C)
#include "i2c.h"
#endif
#if defined(CONFIG_RBOS_SPI)
#include "spi.h"
#endif
#if defined(CONFIG_RBOS_SATURATION_FIXTURE) || defined(CONFIG_RBOS_RETENTION_FIXTURE)
#include "rbos_fixture.h"
#endif

LOG_MODULE_REGISTER(rbos_runtime, CONFIG_RBOS_LOG_LEVEL);
K_THREAD_STACK_DECLARE(z_main_stack, CONFIG_MAIN_STACK_SIZE);
K_KERNEL_STACK_ARRAY_DECLARE(z_interrupt_stacks, CONFIG_MP_MAX_NUM_CPUS, CONFIG_ISR_STACK_SIZE);
static uint8_t *main_painted_end;
static unsigned int pool_max;
static unsigned int idle_count;
static unsigned int supervisor_count;
static unsigned int drain_max_us;
static int64_t last_stats;
static struct rbos_event_queue event_queue;

bool rbos_event_post(const struct rbos_event *event)
{
	unsigned int key = irq_lock();
	bool accepted = rbos_event_queue_push(&event_queue, event);
	irq_unlock(key);
	return accepted;
}

bool rbos_event_take(struct rbos_event *event)
{
#if defined(CONFIG_RBOS_SATURATION_FIXTURE)
	if (rbos_fixture_holds_events()) return false;
#endif
	unsigned int key = irq_lock();
	bool available = rbos_event_queue_pop(&event_queue, event);
	irq_unlock(key);
	return available;
}

void rbos_event_snapshot(struct rbos_event_stats *stats)
{
	unsigned int key = irq_lock();
	*stats = (struct rbos_event_stats){ event_queue.size, event_queue.overflow, event_queue.coalesced };
	irq_unlock(key);
}

void rbos_stack_paint(void)
{
	uintptr_t sp = __get_PSP();
	uint8_t *base = (uint8_t *)K_THREAD_STACK_BUFFER(z_main_stack);
	/* Leave the current frame and compiler spills untouched. */
	if (sp > (uintptr_t)base + 256) {
		main_painted_end = (uint8_t *)(sp - 256);
		memset(base, 0xaa, main_painted_end - base);
	}
}

static unsigned int stack_used(const uint8_t *base, size_t size, const uint8_t *end)
{
	const uint8_t *p = base;
	while (p < end && *p == 0xaa) ++p;
	return size - (p - base);
}

void rbos_maintenance(bool idle)
{
	if (idle) ++idle_count;
	else ++supervisor_count;
	uint32_t drain_start = k_cycle_get_32();
	bm_scheduler_process();
	rbos_mcumgr_poll();
#if defined(CONFIG_RBOS_SATURATION_FIXTURE)
	rbos_fixture_poll();
#endif
#if defined(CONFIG_RBOS_RETENTION_FIXTURE)
	rbos_retention_poll();
#endif
	rbos_bindings_service();
#if defined(CONFIG_RBOS_I2C)
	rbos_nrf_i2c_service();
#endif
#if defined(CONFIG_RBOS_SPI)
	rbos_nrf_spi_service();
#endif
	uint32_t drain_us = k_cyc_to_us_floor32(k_cycle_get_32() - drain_start);
	if (drain_us > drain_max_us) drain_max_us = drain_us;
	for (int i = 0; i < 4; ++i) {
		if (!log_process()) break;
	}
	struct MRBC_ALLOC_STATISTICS pool;
	mrbc_alloc_statistics(&pool);
	if (pool.used > pool_max) pool_max = pool.used;
	int64_t now = k_uptime_get();
	if (now - last_stats < CONFIG_RBOS_STATS_INTERVAL_MS) return;
	last_stats = now;
	struct rbos_tick_stats ticks;
	rbos_tick_take_interval(&ticks);
	const uint8_t *main_base = (uint8_t *)K_THREAD_STACK_BUFFER(z_main_stack);
	const uint8_t *isr_base = (uint8_t *)K_KERNEL_STACK_BUFFER(z_interrupt_stacks[0]);
	unsigned int main_used = stack_used(main_base, CONFIG_MAIN_STACK_SIZE,
		main_painted_end ? main_painted_end : main_base);
	unsigned int isr_used = stack_used(isr_base, CONFIG_ISR_STACK_SIZE,
		isr_base + CONFIG_ISR_STACK_SIZE);
	unsigned int key = irq_lock();
	uint32_t pending = event_queue.size;
	uint32_t overflow = event_queue.overflow;
	uint32_t coalesced = event_queue.coalesced;
	irq_unlock(key);
	LOG_INF("stats tick_us=%u..%u catchups=%u ticks=%u pool=%u/%u main=%u isr=%u idle=%u supervisor=%u drain_us=%u event_pending=%u event_overflow=%u event_coalesced=%u",
		ticks.min_us, ticks.max_us, ticks.catchups, ticks.count, pool_max, pool.total,
		main_used, isr_used, idle_count, supervisor_count, drain_max_us,
		pending, overflow, coalesced);
	drain_max_us = 0;
}
