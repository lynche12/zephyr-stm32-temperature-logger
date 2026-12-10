#ifndef APP_H_
#define APP_H_

#include <stdint.h>
#include <stdio.h>
#include <zephyr/kernel.h>
#include <zephyr/sys/atomic.h>

#define SAMPLE_INVALID INT16_MIN 

struct sample {
	uint32_t ms;
	int16_t adc_cdeg;    /* thermistor via MCP3008 */
	int16_t bme_cdeg;    /* BME280 */
};

extern struct k_msgq sample_data_q;  /* sensor thread -> display thread */
extern struct k_msgq sample_log_q;   /* sensor thread -> console thread (UART stream) */

static inline int sample_fmt_cdeg(char *buf, size_t len, int16_t v,
				  const char *invalid)
{
	if (v == SAMPLE_INVALID) {
		return snprintf(buf, len, "%s", invalid);
	}
	int a = (v < 0) ? -(int)v : (int)v;

	return snprintf(buf, len, "%s%d.%02d", (v < 0) ? "-" : "", a / 100,
			a % 100);
}

#endif /* APP_H_ */
