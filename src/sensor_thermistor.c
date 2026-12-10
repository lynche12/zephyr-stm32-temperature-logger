#include "sensor_thermistor.h"
#include <zephyr/device.h>
#include <zephyr/devicetree.h>
#include <zephyr/drivers/adc.h>
#include <zephyr/kernel.h>
#include <zephyr/logging/log.h>
#include <zephyr/sys/util.h>
#include <math.h>

LOG_MODULE_REGISTER(thermistor, LOG_LEVEL_INF);

#define THERM_CHANNEL     5U
#define ADC_RESOLUTION    10U
#define ADC_MAX_COUNTS    ((1U << ADC_RESOLUTION) - 1U)
#define SAMPLES           8U
#define SERIES_R_OHM      10000.0   /* fixed resistor on the 3V3 side */
#define NOMINAL_R_OHM     10000.0   /* thermistor resistance at 25 C */
#define NOMINAL_T_K       298.15    /* 25 C in kelvin */
#define BETA              3950.0    /* beta coefficient from datasheet */
#define KELVIN_OFFSET     273.15

static const struct device *adc_dev = DEVICE_DT_GET(DT_NODELABEL(mcp3008));

static const struct adc_channel_cfg chan_cfg = {
	.gain = ADC_GAIN_1,
	.reference = ADC_REF_EXTERNAL0,
	.acquisition_time = ADC_ACQ_TIME_DEFAULT,
	.channel_id = THERM_CHANNEL,
	.differential = 0,
};

static int thermistor_init(void)
{
	static bool initialised;
	int ret;
	if (initialised) {
		return 0;
	}
	if (!device_is_ready(adc_dev)) {
		LOG_ERR("MCP3008 ADC not ready");
		return -ENODEV;
	}
	ret = adc_channel_setup(adc_dev, &chan_cfg);
	if (ret < 0) {
		LOG_ERR("adc_channel_setup failed: %d", ret);
		return ret;
	}
	initialised = true;
	return 0;
}

static int read_average_raw(uint16_t *raw_out)
{
	uint16_t buf;
	uint32_t sum = 0;
	int ret;
	struct adc_sequence seq = {
		.channels = BIT(THERM_CHANNEL),
		.buffer = &buf,
		.buffer_size = sizeof(buf),
		.resolution = ADC_RESOLUTION,
	};
	for (uint8_t i = 0; i < SAMPLES; i++) {
		ret = adc_read(adc_dev, &seq);
		if (ret < 0) {
			LOG_ERR("adc_read failed: %d", ret);
			return ret;
		}
		sum += buf;
	}

	*raw_out = (uint16_t)(sum / SAMPLES);
    LOG_INF("raw=%u", *raw_out);
	return 0;
}

int thermistor_read_celsius(double *temp_c)
{
	uint16_t raw;
	double r_therm;
	double inv_t;
	int ret;
	if (temp_c == NULL) {
		return -EINVAL;
	}
	ret = thermistor_init();
	if (ret < 0) {
		return ret;
	}
	ret = read_average_raw(&raw);
	if (ret < 0) {
		return ret;
	}

	if (raw == 0 || raw >= ADC_MAX_COUNTS) {
		return -ERANGE;
	}
	
	r_therm = SERIES_R_OHM * (double)raw / (double)(ADC_MAX_COUNTS - raw);
	inv_t = (1.0 / NOMINAL_T_K) + (log(r_therm / NOMINAL_R_OHM) / BETA);
	*temp_c = (1.0 / inv_t) - KELVIN_OFFSET;
	return 0;
}