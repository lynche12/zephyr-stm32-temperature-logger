#include "display.h"

#include <errno.h>
#include <string.h>
#include <zephyr/display/cfb.h>
#include <zephyr/drivers/display.h>
#include <zephyr/logging/log.h>

#include "display_logic.h"

LOG_MODULE_REGISTER(display, LOG_LEVEL_WRN);

#define FONT_INDEX  0U
#define FONT_HEIGHT 16U

#define WAIT_LINE0 "Waiting to"
#define WAIT_LINE1 "sample"

static const struct device *text_dev;
static const struct device *trace_dev;
static struct trace trace;

static void report_once(bool *reported, const char *what, int err)
{
	if (!*reported) {
		LOG_ERR("%s failed: %d", what, err);
		*reported = true;
	}
}

/* Draw one line horizontally centred at row y */
static void draw_centered(const struct device *dev, const char *text,
			  int16_t x_res, uint8_t font_w, int16_t y)
{
	int16_t x = (x_res - (int16_t)(strlen(text) * font_w)) / 2;

	cfb_print(dev, text, (x < 0) ? 0 : x, y);
}

/* Blank the panel and show the waiting message. With keep_active the cfb
 * framebuffer stays set up for display_render(); otherwise it is released so
 * the next panel can use it.
 */
static int splash(const struct device *dev, bool keep_active)
{
	uint8_t font_w = 0;
	uint8_t font_h = 0;
	int16_t x_res;
	int16_t y0;
	int ret;

	if (!device_is_ready(dev)) {
		return -ENODEV;
	}
	ret = display_blanking_off(dev);
	if (ret == 0) {
		ret = cfb_framebuffer_init(dev);
	}
	if (ret == 0) {
		ret = cfb_framebuffer_set_font(dev, FONT_INDEX);
	}
	if (ret == 0) {
		cfb_get_font_size(dev, FONT_INDEX, &font_w, &font_h);
		x_res = cfb_get_display_parameter(dev, CFB_DISPLAY_WIDTH);
		y0 = (cfb_get_display_parameter(dev, CFB_DISPLAY_HEIGHT) -
		      (int16_t)(2U * font_h)) / 2;
		draw_centered(dev, WAIT_LINE0, x_res, font_w, y0);
		draw_centered(dev, WAIT_LINE1, x_res, font_w, y0 + font_h);
		ret = cfb_framebuffer_finalize(dev);
	}
	if (ret != 0 || !keep_active) {
		cfb_framebuffer_deinit(dev);
	}
	return ret;
}

int display_init(const struct device *text, const struct device *trace_panel)
{
	/* cfb has one global buffer, so the trace panel is done first and released */
	int ret_trace = splash(trace_panel, false);
	int ret_text = splash(text, true);

	trace_reset(&trace);
	trace_dev = (ret_trace == 0) ? trace_panel : NULL;
	text_dev = (ret_text == 0) ? text : NULL;

	if (ret_trace != 0) {
		LOG_ERR("Trace panel init failed: %d", ret_trace);
	}
	if (ret_text != 0) {
		LOG_ERR("Text panel init failed: %d", ret_text);
	}
	return (ret_text != 0) ? ret_text : ret_trace;
}

void display_render(const struct sample *s)
{
	static bool text_reported;
	static bool trace_reported;
	char lines[TEXT_LINES][TEXT_LINE_LEN];
	struct display_buffer_descriptor desc = {
		.buf_size = sizeof(trace.fb),
		.width = TRACE_W,
		.height = TRACE_H,
		.pitch = TRACE_W,
	};
	int ret;

	trace_push(&trace, s);
	if (trace_dev != NULL) {
		ret = display_write(trace_dev, 0, 0, &desc, trace.fb);
		if (ret != 0) {
			report_once(&trace_reported, "Trace write", ret);
		}
	}

	if (text_dev != NULL) {
		display_format_lines(lines, s);
		cfb_framebuffer_clear(text_dev, false);
		for (uint16_t i = 0; i < TEXT_LINES; i++) {
			ret = cfb_print(text_dev, lines[i], 0, i * FONT_HEIGHT);
			if (ret != 0) {
				report_once(&text_reported, "Text print", ret);
				break;
			}
		}
		ret = cfb_framebuffer_finalize(text_dev);
		if (ret != 0) {
			report_once(&text_reported, "Text update", ret);
		}
	}
}
