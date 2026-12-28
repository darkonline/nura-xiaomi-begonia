// SPDX-License-Identifier: GPL-2.0
/*
 * Bluetooth CVSD codec, Core Specification Vol 2 Part B 9.2:
 *   b(k)   = sgn(x(k) - x^(k-1))            (sgn(0) = +1)
 *   alpha  = 1 when the last J = 4 bits are equal
 *   d(k)   = min(d(k-1) + dmin, dmax)        if alpha
 *            max(beta * d(k-1), dmin)        otherwise
 *   y(k)   = sat(x^(k-1) + b(k) d(k))        [ymin, ymax]
 *   x^(k)  = h y(k)
 * h = 1 - 1/32, beta = 1 - 1/1024, dmin = 10, dmax = 1280,
 * ymin = -2^15 + 1, ymax = 2^15 - 1, at 64 kHz.
 * The 8 kHz <-> 64 kHz conversion uses one windowed-sinc low-pass.
 */
#include <math.h>
#include <string.h>

#include "cvsd.h"

#define H_NUM		31	/* h = 31/32 */
#define BETA_NUM	1023	/* beta = 1023/1024 */
#define DMIN		10
#define DMAX		1280
#define YMIN		(-32767)
#define YMAX		32767

static float fir_coef[CVSD_FIR_TAPS];
static int fir_ready;

static void fir_init(void)
{
	const double fc = 3600.0 / 64000.0;
	const int n = CVSD_FIR_TAPS;
	double sum = 0;
	int i;

	for (i = 0; i < n; i++) {
		double m = i - (n - 1) / 2.0;
		double sinc = m == 0 ? 2 * fc : sin(2 * M_PI * fc * m) / (M_PI * m);
		double w = 0.54 - 0.46 * cos(2 * M_PI * i / (n - 1));

		fir_coef[i] = (float)(sinc * w);
		sum += fir_coef[i];
	}
	for (i = 0; i < n; i++)
		fir_coef[i] /= (float)sum;	/* unity DC gain */
	fir_ready = 1;
}

void cvsd_init(struct cvsd_state *s)
{
	memset(s, 0, sizeof(*s));
	s->delta = DMIN;
	if (!fir_ready)
		fir_init();
}

static void fir_push(struct cvsd_state *s, int16_t v)
{
	s->fir[s->pos] = v;
	s->pos = (s->pos + 1) % CVSD_FIR_TAPS;
}

static float fir_out(const struct cvsd_state *s)
{
	float acc = 0;
	unsigned int i, p = s->pos;

	/* oldest sample first */
	for (i = 0; i < CVSD_FIR_TAPS; i++) {
		acc += fir_coef[i] * s->fir[p];
		p = (p + 1) % CVSD_FIR_TAPS;
	}
	return acc;
}

static int16_t sat16(float v)
{
	if (v > 32767)
		return 32767;
	if (v < -32768)
		return -32768;
	return (int16_t)lrintf(v);
}

/* one 64 kHz step: the bit for x (encoder) or the given bit (decoder) */
static int cvsd_step(struct cvsd_state *s, int bit)
{
	int32_t est = s->y * H_NUM / 32;	/* x^(k-1) */
	int32_t y;

	s->hist = ((s->hist << 1) | (bit & 1)) & 0xf;
	if (s->hist == 0 || s->hist == 0xf) {
		s->delta += DMIN;
		if (s->delta > DMAX)
			s->delta = DMAX;
	} else {
		s->delta = s->delta * BETA_NUM / 1024;
		if (s->delta < DMIN)
			s->delta = DMIN;
	}
	y = est + (bit ? s->delta : -s->delta);
	if (y > YMAX)
		y = YMAX;
	if (y < YMIN)
		y = YMIN;
	s->y = y;
	return y * H_NUM / 32;			/* x^(k) */
}

void cvsd_encode(struct cvsd_state *s, const int16_t *pcm, size_t n,
		 uint8_t *bits, int msb_first)
{
	size_t i;
	int j;

	for (i = 0; i < n; i++) {
		uint8_t byte = 0;

		for (j = 0; j < 8; j++) {
			/* zero-stuffed 8x interpolation, gain 8 */
			float x;
			int bit;

			fir_push(s, j == 0 ? pcm[i] : 0);
			x = 8 * fir_out(s);
			bit = x >= s->y * H_NUM / 32;
			cvsd_step(s, bit);
			if (bit)
				byte |= msb_first ? 0x80 >> j : 1 << j;
		}
		bits[i] = byte;
	}
}

void cvsd_decode(struct cvsd_state *s, const uint8_t *bits, size_t n,
		 int16_t *pcm, int msb_first)
{
	size_t i;
	int j;

	for (i = 0; i < n; i++) {
		for (j = 0; j < 8; j++) {
			int bit = msb_first ? bits[i] >> (7 - j) & 1 : bits[i] >> j & 1;

			fir_push(s, sat16((float)cvsd_step(s, bit)));
		}
		pcm[i] = sat16(fir_out(s));	/* decimate by 8 */
	}
}
