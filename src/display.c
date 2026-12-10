#include "display.h"

#include <errno.h>
#include <zephyr/display/cfb.h>
#include <zephyr/drivers/display.h>
#include <zephyr/logging/log.h>

#include "display_logic.h"

LOG_MODULE_REGISTER(display, LOG_LEVEL_WRN);

#define FONT_INDEX  0U
#define FONT_HEIGHT 16U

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

static int text_init(const struct device *dev)
{
	int ret;

	if (!device_is_ready(dev)) {
		return -ENODEV;
	}
	ret = cfb_framebuffer_init(dev);
	if (ret != 0) {
		return ret;
	}
	ret = display_blanking_off(dev);
	if (ret != 0) {
		return ret;
	}
	if (FONT_INDEX >= cfb_get_numof_fonts(dev)) {
		return -EINVAL;
	}
	ret = cfb_framebuffer_set_font(dev, FONT_INDEX);
	if (ret != 0) {
		return ret;
	}
	cfb_framebuffer_clear(dev, true);
	return 0;
}

int display_init(const struct device *text, const struct device *trace_panel)
{
	int ret_text;
	int ret_trace;

	trace_reset(&trace);
	ret_text = text_init(text);
	ret_trace = device_is_ready(trace_panel) ? display_blanking_off(trace_panel)
						 : -ENODEV;

	if (ret_text != 0) {
		LOG_ERR("Text panel init failed: %d", ret_text);
		return ret_text;
	}
	if (ret_trace != 0) {
		LOG_ERR("Trace panel init failed: %d", ret_trace);
		return ret_trace;
	}
	text_dev = text;
	trace_dev = trace_panel;
	return 0;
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
