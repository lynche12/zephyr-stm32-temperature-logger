#include "display_logic.h"

#include <stdio.h>
#include <string.h>
#include <zephyr/sys/util.h>

void trace_reset(struct trace *t)
{
	memset(t->fb, 0, sizeof(t->fb));
}

uint8_t trace_value_to_row(int16_t cdeg)
{
	int32_t v = ((int32_t)cdeg - TRACE_MIN_CDEG) * (int32_t)(TRACE_H - 1U) /
		    (TRACE_MAX_CDEG - TRACE_MIN_CDEG);

	v = CLAMP(v, 0, (int32_t)(TRACE_H - 1U));
	return (uint8_t)(TRACE_H - 1U - (uint32_t)v);
}

void trace_push(struct trace *t, const struct sample *s)
{
	uint8_t col[TRACE_PAGES] = {0};
	int16_t cdeg = sample_avg_cdeg(s);

	if (cdeg != SAMPLE_INVALID) {
		uint8_t row = trace_value_to_row(cdeg);

		col[row / 8U] = BIT(row % 8U);
	}

	for (uint32_t p = 0; p < TRACE_PAGES; p++) {
		uint8_t *line = &t->fb[p * TRACE_W];

		memmove(line, line + 1, TRACE_W - 1U);
		line[TRACE_W - 1U] = col[p];
	}
}

int16_t sample_avg_cdeg(const struct sample *s)
{
	int32_t adc = s->adc_cdeg;
	int32_t bme = s->bme_cdeg;
	int32_t sum;

	if (adc == SAMPLE_INVALID && bme == SAMPLE_INVALID) {
		return SAMPLE_INVALID;
	}
	if (adc == SAMPLE_INVALID) {
		return (int16_t)bme;
	}
	if (bme == SAMPLE_INVALID) {
		return (int16_t)adc;
	}
	sum = adc + bme;

	return (int16_t)((sum >= 0 ? sum + 1 : sum - 1) / 2);
}

void display_format_lines(char lines[TEXT_LINES][TEXT_LINE_LEN], const struct sample *s)
{
	char adc[12];
	char bme[12];
	char avg[12];

	sample_fmt_cdeg(adc, sizeof(adc), s->adc_cdeg, "--");
	sample_fmt_cdeg(bme, sizeof(bme), s->bme_cdeg, "--");
	sample_fmt_cdeg(avg, sizeof(avg), sample_avg_cdeg(s), "--");
	snprintf(lines[0], TEXT_LINE_LEN, "ADC %sC", adc);
	snprintf(lines[1], TEXT_LINE_LEN, "BME %sC", bme);
	snprintf(lines[2], TEXT_LINE_LEN, "Avg %sC", avg);
}
