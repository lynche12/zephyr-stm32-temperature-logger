#include <math.h>
#include <zephyr/logging/log.h>

#include "app.h"
#include "sample_clock.h"
#include "sensor_bme280.h"
#include "sensor_thermistor.h"

LOG_MODULE_REGISTER(sensor_thread, LOG_LEVEL_WRN);

#define SENSOR_STACK_SIZE 2048
#define SENSOR_PRIORITY   5   /* highest of the application threads */

K_MSGQ_DEFINE(sample_data_q, sizeof(struct sample), 16, 4);
K_MSGQ_DEFINE(sample_log_q, sizeof(struct sample), 8, 4);

/* Drop the oldest entry if the consumer is behind */
static void push_drop_oldest(struct k_msgq *q, const struct sample *s)
{
	struct sample old;

	if (k_msgq_put(q, s, K_NO_WAIT) != 0) {
		k_msgq_get(q, &old, K_NO_WAIT);
		k_msgq_put(q, s, K_NO_WAIT);
	}
}

static void take_sample(void)
{
	double adc = 0.0;
	double bme = 0.0;
	int ra = thermistor_read_celsius(&adc);
	int rb = bme280_read_celsius(&bme);
	struct sample s = {
		.ms = k_uptime_get_32(),
		.adc_cdeg = (ra == 0) ? (int16_t)lround(adc * 100.0) : SAMPLE_INVALID,
		.bme_cdeg = (rb == 0) ? (int16_t)lround(bme * 100.0) : SAMPLE_INVALID,
	};

	push_drop_oldest(&sample_data_q, &s);
	push_drop_oldest(&sample_log_q, &s);
}

static void sensor_thread(void *p1, void *p2, void *p3)
{
	ARG_UNUSED(p1);
	ARG_UNUSED(p2);
	ARG_UNUSED(p3);

	if (bme280_init(DEVICE_DT_GET(DT_NODELABEL(bme280))) != 0) {
		LOG_ERR("BME280 initialisation failed");
	}

	while (true) {
		sample_clock_wait();
		if (sample_clock_missed() > 0U) {
			LOG_WRN("missed tick(s)");
		}
		take_sample();
	}
}

K_THREAD_DEFINE(sensor_tid, SENSOR_STACK_SIZE, sensor_thread, NULL, NULL, NULL,
		SENSOR_PRIORITY, 0, 0);
