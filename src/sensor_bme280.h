#ifndef SENSOR_BME280_H_
#define SENSOR_BME280_H_

#include <zephyr/device.h>

int bme280_init(const struct device *dev);
int bme280_read_celsius(double *temp_c);

#endif /* SENSOR_BME280_H_ */
