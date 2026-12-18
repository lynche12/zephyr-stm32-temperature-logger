#ifndef SAMPLE_CLOCK_H_
#define SAMPLE_CLOCK_H_

#include <stdbool.h>
#include <stdint.h>


int sample_clock_start(uint32_t period_ms, int32_t count);

void sample_clock_stop(void);

bool sample_clock_running(void);

void sample_clock_wait(void);

uint32_t sample_clock_missed(void);

#endif /* SAMPLE_CLOCK_H_ */
