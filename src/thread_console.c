#include <errno.h>
#include <stdlib.h>
#include <zephyr/kernel.h>
#include <zephyr/shell/shell.h>
#include <zephyr/sys/util.h>

#include "app.h"
#include "sample_clock.h"

#define DEFAULT_RATE_HZ 1
#define MAX_RATE_HZ     10
#define CONSOLE_STACK_SIZE 2048  /* shell_fprintf formatting runs on this stack */
#define CONSOLE_PRIORITY   6     /* between sensor (5) and display (7) */

static const struct shell *stream_sh;

static void console_thread(void *p1, void *p2, void *p3)
{
	struct sample s;

	ARG_UNUSED(p1);
	ARG_UNUSED(p2);
	ARG_UNUSED(p3);

	while (true) {
		k_msgq_get(&sample_log_q, &s, K_FOREVER);

		const struct shell *sh = stream_sh;
		char adc[12];
		char bme[12];

		if (sh == NULL) {
			continue;
		}
		sample_fmt_cdeg(adc, sizeof(adc), s.adc_cdeg, "nan");
		sample_fmt_cdeg(bme, sizeof(bme), s.bme_cdeg, "nan");
		shell_fprintf(sh, SHELL_NORMAL,
			      "T: %u\nADC: %s\nBME: %s\n\n",
			      s.ms, adc, bme);
	}
}

K_THREAD_DEFINE(console_tid, CONSOLE_STACK_SIZE, console_thread, NULL, NULL, NULL,
		CONSOLE_PRIORITY, 0, 0);

static void stop_sampling(const struct shell *sh)
{
	sample_clock_stop();
	shell_set_bypass(sh, NULL, NULL);
	shell_print(sh, "stopped");
}

/* Ctrl-C or 'q' stops sampling */
static void bypass_cb(const struct shell *sh, uint8_t *data, size_t len, void *user_data)
{
	ARG_UNUSED(user_data);

	if (!sample_clock_running()) {
		shell_set_bypass(sh, NULL, NULL);
		return;
	}
	for (size_t i = 0; i < len; i++) {
		if (data[i] == 0x03 || data[i] == 'q') {
			stop_sampling(sh);
			return;
		}
	}
}

static int cmd_start(const struct shell *sh, size_t argc, char **argv)
{
	long hz = (argc > 1) ? strtol(argv[1], NULL, 0) : DEFAULT_RATE_HZ;
	long count = (argc > 2) ? strtol(argv[2], NULL, 0) : -1;

	if (hz < 1 || hz > MAX_RATE_HZ) {
		shell_error(sh, "rate must be 1..%d Hz", MAX_RATE_HZ);
		return -EINVAL;
	}
	if (count == 0 || count < -1) {
		shell_error(sh, "count must be -1 (continuous) or 1 or more");
		return -EINVAL;
	}

	if (sample_clock_start(1000U / (uint32_t)hz, (int32_t)count) != 0) {
		shell_error(sh, "sample clock unavailable");
		return -EIO;
	}
	
	stream_sh = sh;
	shell_print(sh, "sampling %ld Hz, %s (Ctrl-C or q to stop)",
		    hz, count < 0 ? "continuous" : "limited");
	shell_set_bypass(sh, bypass_cb, NULL);
	return 0;
}

static int cmd_stop(const struct shell *sh, size_t argc, char **argv)
{
	ARG_UNUSED(argc);
	ARG_UNUSED(argv);

	stop_sampling(sh);
	return 0;
}

SHELL_STATIC_SUBCMD_SET_CREATE(sample_cmds,
	SHELL_CMD_ARG(start, NULL, "start [rate_hz=1] [count=-1]", cmd_start, 1, 2),
	SHELL_CMD(stop, NULL, "stop sampling", cmd_stop),
	SHELL_SUBCMD_SET_END);
SHELL_CMD_REGISTER(sample, &sample_cmds, "temperature sampling", NULL);
