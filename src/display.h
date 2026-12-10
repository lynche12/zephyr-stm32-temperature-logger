#ifndef DISPLAY_H_
#define DISPLAY_H_

#include <zephyr/device.h>

#include "app.h"


int display_init(const struct device *text_dev, const struct device *trace_dev);

void display_render(const struct sample *s);

#endif /* DISPLAY_H_ */
