#include <string.h>
#include <zephyr/ztest.h>

#include "app.h"
#include "display_logic.h"

ZTEST_SUITE(logic, NULL, NULL, NULL, NULL, NULL);

ZTEST(logic, test_fmt_cdeg)
{
	char b[16];

	sample_fmt_cdeg(b, sizeof(b), 2345, "nan");
	zassert_str_equal(b, "23.45");
	sample_fmt_cdeg(b, sizeof(b), -105, "nan");
	zassert_str_equal(b, "-1.05");
	sample_fmt_cdeg(b, sizeof(b), 5, "nan");
	zassert_str_equal(b, "0.05");
	sample_fmt_cdeg(b, sizeof(b), SAMPLE_INVALID, "nan");
	zassert_str_equal(b, "nan");
}

ZTEST(logic, test_sample_avg)
{
	struct sample s = { .adc_cdeg = 2000, .bme_cdeg = 2001 };

	/* 2000.5 rounds away from zero */
	zassert_equal(sample_avg_cdeg(&s), 2001);
	s.adc_cdeg = -2000;
	s.bme_cdeg = -2001;
	zassert_equal(sample_avg_cdeg(&s), -2001);
	s.adc_cdeg = 2312;
	s.bme_cdeg = 2290;
	zassert_equal(sample_avg_cdeg(&s), 2301);
	s.adc_cdeg = SAMPLE_INVALID;
	s.bme_cdeg = 2290;
	zassert_equal(sample_avg_cdeg(&s), 2290);
	s.adc_cdeg = 2312;
	s.bme_cdeg = SAMPLE_INVALID;
	zassert_equal(sample_avg_cdeg(&s), 2312);
	s.adc_cdeg = SAMPLE_INVALID;
	zassert_equal(sample_avg_cdeg(&s), SAMPLE_INVALID);
}

ZTEST(logic, test_format_lines)
{
	char lines[TEXT_LINES][TEXT_LINE_LEN];
	struct sample s = { .ms = 0, .adc_cdeg = 2312, .bme_cdeg = SAMPLE_INVALID };

	display_format_lines(lines, &s);
	zassert_str_equal(lines[0], "ADC 23.12C");
	zassert_str_equal(lines[1], "BME --C");
	zassert_str_equal(lines[2], "Avg 23.12C");
}

/* Both sensors at the same reading, so the averaged value is exactly cdeg */
static struct sample both(int16_t cdeg)
{
	struct sample s = { .ms = 0, .adc_cdeg = cdeg, .bme_cdeg = cdeg };

	return s;
}

static struct sample invalid_sample(void)
{
	struct sample s = { .ms = 0, .adc_cdeg = SAMPLE_INVALID, .bme_cdeg = SAMPLE_INVALID };

	return s;
}

static int lit_pixels(const uint8_t *fb, uint32_t col)
{
	int lit = 0;

	for (uint32_t p = 0; p < TRACE_PAGES; p++) {
		for (int b = 0; b < 8; b++) {
			lit += (fb[p * TRACE_W + col] >> b) & 1;
		}
	}
	return lit;
}

ZTEST(logic, test_trace_row_mapping)
{
	zassert_equal(trace_value_to_row(TRACE_MIN_CDEG), TRACE_H - 1);
	zassert_equal(trace_value_to_row(TRACE_MAX_CDEG), 0);
	/* Out of range clamps to the panel edges */
	zassert_equal(trace_value_to_row(0), TRACE_H - 1);
	zassert_equal(trace_value_to_row(9000), 0);
}

ZTEST(logic, test_trace_single_sample_at_right_edge)
{
	struct trace t;

	trace_reset(&t);
	{ struct sample x = both(TRACE_MAX_CDEG); trace_push(&t, &x); }
	/* Newest column is the rightmost, with exactly one lit pixel in the top row */
	zassert_equal(lit_pixels(t.fb, TRACE_W - 1), 1);
	zassert_equal(t.fb[TRACE_W - 1] & BIT(0), BIT(0));
	for (uint32_t x = 0; x < TRACE_W - 1; x++) {
		zassert_equal(lit_pixels(t.fb, x), 0);
	}
}

ZTEST(logic, test_trace_gap_is_blank_column)
{
	struct trace t;

	trace_reset(&t);
	{ struct sample x = both(2300); trace_push(&t, &x); }
	{ struct sample inv = invalid_sample(); trace_push(&t, &inv); }
	/* The invalid push is the newest column and must be empty */
	zassert_equal(lit_pixels(t.fb, TRACE_W - 1), 0);
	/* The previous sample has scrolled one column left and is still lit */
	zassert_equal(lit_pixels(t.fb, TRACE_W - 2), 1);
}

ZTEST(logic, test_trace_scrolls_left)
{
	struct trace t;
	uint8_t before[TRACE_FB_SIZE];

	trace_reset(&t);
	{ struct sample x = both(2300); trace_push(&t, &x); }
	memcpy(before, t.fb, sizeof(before));
	{ struct sample x = both(2400); trace_push(&t, &x); }
	for (uint32_t p = 0; p < TRACE_PAGES; p++) {
		for (uint32_t x = 0; x < TRACE_W - 1; x++) {
			zassert_equal(t.fb[p * TRACE_W + x], before[p * TRACE_W + x + 1]);
		}
	}
}

ZTEST(logic, test_trace_flat_line_one_row)
{
	struct trace t;

	trace_reset(&t);
	for (uint32_t i = 0; i < TRACE_W; i++) {
		{ struct sample x = both(2300); trace_push(&t, &x); }
	}
	/* Flat data lights exactly one pixel per column, all in the same row */
	for (uint32_t x = 0; x < TRACE_W; x++) {
		zassert_equal(lit_pixels(t.fb, x), 1);
		zassert_equal(t.fb[(trace_value_to_row(2300) / 8U) * TRACE_W + x],
			      BIT(trace_value_to_row(2300) % 8U));
	}
}

ZTEST(logic, test_trace_reset_clears)
{
	struct trace t;

	trace_reset(&t);
	{ struct sample x = both(2300); trace_push(&t, &x); }
	trace_reset(&t);
	for (uint32_t i = 0; i < TRACE_FB_SIZE; i++) {
		zassert_equal(t.fb[i], 0);
	}
}
