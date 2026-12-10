#include "sensor_bme280.h"

#include <errno.h>
#include <stdbool.h>
#include <zephyr/drivers/sensor.h>
#include <zephyr/logging/log.h>

LOG_MODULE_REGISTER(bme280, LOG_LEVEL_INF);

static const struct device *bme280_dev;
static bool initialised;

int bme280_init(const struct device *dev)
{
	if (dev == NULL) {
		return -EINVAL;
	}
	if (!device_is_ready(dev)) {
		LOG_ERR("BME280 not ready: %s", dev->name);
		return -ENODEV;
	}
	bme280_dev = dev;
	initialised = true;
	LOG_INF("BME280 initialised: %s", dev->name);
	return 0;
}

int bme280_read_celsius(double *temp_c)
{
	struct sensor_value val;
	int ret;

	if (temp_c == NULL || !initialised) {
		return -EINVAL;
	}
	ret = sensor_sample_fetch_chan(bme280_dev, SENSOR_CHAN_AMBIENT_TEMP);
	if (ret != 0) {
		LOG_ERR("BME280 fetch failed: %d", ret);
		return ret;
	}
	ret = sensor_channel_get(bme280_dev, SENSOR_CHAN_AMBIENT_TEMP, &val);
	if (ret != 0) {
		LOG_ERR("BME280 channel get failed: %d", ret);
		return ret;
	}
	*temp_c = sensor_value_to_double(&val);
	return 0;
}
