#include "sample_clock.h"

#include <errno.h>

#include <zephyr/device.h>
#include <zephyr/devicetree.h>
#include <zephyr/drivers/counter.h>
#include <zephyr/irq.h>
#include <zephyr/kernel.h>
#include <zephyr/logging/log.h>
#include <zephyr/sys/atomic.h>

LOG_MODULE_REGISTER(sample_clock, LOG_LEVEL_INF);

#define TICK_NODE DT_NODELABEL(counter6)

BUILD_ASSERT(DT_NODE_HAS_STATUS_OKAY(TICK_NODE),
	     "counter6 (TIM6) must be enabled in the overlay");

#define TICK_DEV DEVICE_DT_GET(TICK_NODE)

/* Ticks left before stopping; -1 = continuous. Written under irq_lock. */
static volatile int32_t remaining;
static volatile uint32_t missed_ticks;
static atomic_t running;
static K_SEM_DEFINE(sample_tick, 0, 1);

/* Top-value event: TIM6 overflows once per period, in ISR context */
static void top_expired(const struct device *dev, void *user_data)
{
	ARG_UNUSED(user_data);

	if (!atomic_get(&running)) {
		return;
	}
	if (remaining > 0 && --remaining == 0) {
		/* Final tick still gives the semaphore so the thread takes it */
		counter_stop(dev);
		atomic_set(&running, 0);
	}
	if (k_sem_count_get(&sample_tick) != 0U) {
		/* Previous tick not yet taken: count it as missed */
		missed_ticks++;
	}
	/* Max count 1: an untaken tick coalesces with the next one */
	k_sem_give(&sample_tick);
}

static void hw_stop(const struct device *dev)
{
	counter_stop(dev);
}

int sample_clock_start(uint32_t period_ms, int32_t count)
{
	const struct device *dev = TICK_DEV;
	struct counter_top_cfg top = {
		.callback = top_expired,
		.user_data = NULL,
		.flags = 0,
	};
	uint64_t ticks;
	unsigned int key;
	int err;

	if (!device_is_ready(dev)) {
		LOG_ERR("counter6 not ready");
		return -ENODEV;
	}

	ticks = (uint64_t)counter_get_frequency(dev) * period_ms / 1000U;
	if (ticks == 0U || ticks > counter_get_max_top_value(dev)) {
		LOG_ERR("period %u ms needs %llu ticks, max %u", period_ms,
			(unsigned long long)ticks, counter_get_max_top_value(dev));
		return -EINVAL;
	}
	top.ticks = (uint32_t)ticks;

	key = irq_lock();
	hw_stop(dev);
	k_sem_reset(&sample_tick);
	missed_ticks = 0U;
	remaining = count;
	atomic_set(&running, 1);

	err = counter_set_top_value(dev, &top);
	if (err == 0) {
		err = counter_start(dev);
	}
	if (err != 0) {
		atomic_set(&running, 0);
	}
	irq_unlock(key);

	if (err != 0) {
		LOG_ERR("counter start failed: %d", err);
	}
	return err;
}

void sample_clock_stop(void)
{
	const struct device *dev = TICK_DEV;
	unsigned int key = irq_lock();

	if (device_is_ready(dev)) {
		hw_stop(dev);
	}
	k_sem_reset(&sample_tick);
	remaining = 0;
	atomic_set(&running, 0);
	irq_unlock(key);
}

bool sample_clock_running(void)
{
	return atomic_get(&running) != 0;
}

void sample_clock_wait(void)
{
	k_sem_take(&sample_tick, K_FOREVER);
}

uint32_t sample_clock_missed(void)
{
	unsigned int key = irq_lock();
	uint32_t n = missed_ticks;

	missed_ticks = 0U;
	irq_unlock(key);
	return n;
}
