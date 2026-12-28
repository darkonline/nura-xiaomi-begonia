/* SPDX-License-Identifier: GPL-2.0 */
/*
 * Bluetooth CVSD (Core Specification Vol 2 Part B 9.2): 64 kbit/s,
 * one bit per 64 kHz sample, with an 8 kHz linear PCM side (8x FIR
 * interpolation before the encoder, 8x FIR decimation after the decoder).
 */
#ifndef CVSD_H
#define CVSD_H

#include <stdint.h>
#include <stddef.h>

#define CVSD_FIR_TAPS	96	/* 64 kHz low-pass, cut-off 3.6 kHz */

struct cvsd_state {
	int32_t y;		/* accumulator y(k) */
	int32_t delta;		/* step size */
	unsigned int hist;	/* last J bits */
	int16_t fir[CVSD_FIR_TAPS];	/* 64 kHz history for the filter */
	unsigned int pos;
};

void cvsd_init(struct cvsd_state *s);
/* 8 kHz PCM -> CVSD bits: n samples give n bytes (8 bits each, LSB first) */
void cvsd_encode(struct cvsd_state *s, const int16_t *pcm, size_t n,
		 uint8_t *bits, int msb_first);
/* CVSD bits -> 8 kHz PCM: n bytes give n samples */
void cvsd_decode(struct cvsd_state *s, const uint8_t *bits, size_t n,
		 int16_t *pcm, int msb_first);

#endif
