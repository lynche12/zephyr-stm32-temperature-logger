#include <zephyr/device.h>
#include <zephyr/devicetree.h>
#include <zephyr/logging/log.h>

#include "app.h"
#include "display.h"

LOG_MODULE_REGISTER(display_thread, LOG_LEVEL_WRN);

#define DISPLAY_STACK_SIZE 2048
#define DISPLAY_PRIORITY   7   /* lower than sensor (5): drawing never delays sampling */

static void display_thread(void *p1, void *p2, void *p3)
{
	struct sample s;

	ARG_UNUSED(p1);
	ARG_UNUSED(p2);
	ARG_UNUSED(p3);

	display_init(DEVICE_DT_GET(DT_NODELABEL(oled_i2c)),
		     DEVICE_DT_GET(DT_NODELABEL(oled_spi)));

	while (true) {
		k_msgq_get(&sample_data_q, &s, K_FOREVER);
		display_render(&s);
	}
}

K_THREAD_DEFINE(display_tid, DISPLAY_STACK_SIZE, display_thread, NULL, NULL, NULL,
		DISPLAY_PRIORITY, 0, 0);
