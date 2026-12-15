#include "sample_clock.h"

#include <zephyr/device.h>
#include <zephyr/devicetree.h>
#include <zephyr/drivers/counter.h>
#include <zephyr/irq.h>
#include <zephyr/kernel.h>
#include <zephyr/logging/log.h>
#include <zephyr/sys/atomic.h>

LOG_MODULE_REGISTER(sample_clock, LOG_LEVEL_INF);

#if defined(CONFIG_SAMPLE_CLOCK_COUNTER)

#define TICK_DEV DEVICE_DT_GET(DT_NODELABEL(counter6))

/* Ticks left before stopping; -1 = continuous. Written under irq_lock. */
static volatile int32_t remaining;
static volatile uint32_t missed_ticks;
static atomic_t running;
static K_SEM_DEFINE(sample_tick, 0, 1);

/* Top-value event: the timer overflows once per period, in ISR context */
static void top_expired(const struct device *dev, void *user_data);

static uint32_t period_ticks;

static void top_expired(const struct device *dev, void *user_data)
{
	ARG_UNUSED(user_data);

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

void sample_clock_start(uint32_t period_ms, int32_t count)
{
	const struct device *dev = TICK_DEV;
	struct counter_top_cfg top = {
		.callback = top_expired,
		.user_data = NULL,
		.flags = 0,
	};
	uint32_t freq;
	unsigned int key;
	int err;

	if (!device_is_ready(dev)) {
		return;
	}
	freq = counter_get_frequency(dev);
	period_ticks = (uint32_t)((uint64_t)freq * period_ms / 1000U);

	if(period_ticks == 0U || period_ticks - 1U > counter_get_max_top_value(dev)) {
		LOG_ERR("period %u ms out of range at %u Hz", period_ms, freq);
		return;
	}

	key = irq_lock();
	counter_stop(dev);
	k_sem_reset(&sample_tick);
	missed_ticks = 0U;
	remaining = count;
	atomic_set(&running, 1);

	top.ticks = period_ticks - 1U;
	err = counter_set_top_value(dev, &top);
	if (err != 0) {
		LOG_ERR("counter top set failed: %d", err);
	}
	err = counter_start(dev);
	irq_unlock(key);
	LOG_INF("counter freq %u Hz, top %u ticks", freq, period_ticks);
}

void sample_clock_stop(void)
{
	const struct device *dev = TICK_DEV;
	unsigned int key = irq_lock();

	if (device_is_ready(dev)) {
		counter_stop(dev);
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

#endif /* CONFIG_SAMPLE_CLOCK_COUNTER */
