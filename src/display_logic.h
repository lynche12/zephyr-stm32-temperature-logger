#ifndef DISPLAY_LOGIC_H_
#define DISPLAY_LOGIC_H_

#include <stdint.h>
#include "app.h"

#define TEXT_LINES     3U
#define TEXT_LINE_LEN  24U

#define TRACE_W        128U
#define TRACE_H        32U
#define TRACE_PAGES    (TRACE_H / 8U)
#define TRACE_FB_SIZE  (TRACE_W * TRACE_PAGES)

/* Fixed visible range, hundredths of a degree. Readings outside it clip to the edge. */
#define TRACE_MIN_CDEG  2000
#define TRACE_MAX_CDEG  2600

struct trace {
	uint8_t fb[TRACE_FB_SIZE];
};

void trace_reset(struct trace *t);

void trace_push(struct trace *t, const struct sample *s);

uint8_t trace_value_to_row(int16_t cdeg);

int16_t sample_avg_cdeg(const struct sample *s);

void display_format_lines(char lines[TEXT_LINES][TEXT_LINE_LEN], const struct sample *s);

#endif /* DISPLAY_LOGIC_H_ */
