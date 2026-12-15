#ifndef SAMPLE_CLOCK_H_
#define SAMPLE_CLOCK_H_

#include <stdbool.h>
#include <stdint.h>

/* Periodic sample clock driven by the dedicated TIM6 counter (counter6).
 * Each tick gives a semaphore that the sensor thread waits on. Start and
 * stop may be called from any thread.
 */

/* Start ticking every period_ms. count = -1 for continuous, >0 for a fixed
 * number of ticks. Restarts the clock if already running.
 * Returns 0 on success, negative errno if the timing source is unavailable.
 */
int sample_clock_start(uint32_t period_ms, int32_t count);

/* Stop ticking and discard any pending tick */
void sample_clock_stop(void);

/* True while ticks are still being produced */
bool sample_clock_running(void);

/* Block until the next tick */
void sample_clock_wait(void);

/* Ticks that expired without being waited for since the last call */
uint32_t sample_clock_missed(void);

#endif /* SAMPLE_CLOCK_H_ */
