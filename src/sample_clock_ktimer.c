#include "sample_clock.h"

#include <zephyr/irq.h>
#include <zephyr/kernel.h>
#include <zephyr/sys/atomic.h>

#if defined(CONFIG_SAMPLE_CLOCK_KTIMER)

/* Ticks left before stopping; -1 = continuous. Written under irq_lock. */
static volatile int32_t remaining;
static atomic_t running;
static K_SEM_DEFINE(sample_tick, 0, 1);

/* Timer expiry runs in ISR context: no blocking calls. */
static void tick_expired(struct k_timer *timer);
static K_TIMER_DEFINE(sample_timer, tick_expired, NULL);

static void tick_expired(struct k_timer *timer)
{
	ARG_UNUSED(timer);

	if (remaining > 0 && --remaining == 0) {
		/* Final tick still gives the semaphore so the thread takes it */
		k_timer_stop(&sample_timer);
		atomic_set(&running, 0);
	}
	/* Max count 1: an untaken tick coalesces with the next one */
	k_sem_give(&sample_tick);
}

void sample_clock_start(uint32_t period_ms, int32_t count)
{
	unsigned int key = irq_lock();

	k_timer_stop(&sample_timer);
	k_sem_reset(&sample_tick);
	remaining = count;
	atomic_set(&running, 1);
	k_timer_start(&sample_timer, K_MSEC(period_ms), K_MSEC(period_ms));
	irq_unlock(key);
}

void sample_clock_stop(void)
{
	unsigned int key = irq_lock();

	k_timer_stop(&sample_timer);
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
	uint32_t expiries = k_timer_status_get(&sample_timer);

	return (expiries > 0U) ? expiries - 1U : 0U;
}

#endif /* CONFIG_SAMPLE_CLOCK_KTIMER */
