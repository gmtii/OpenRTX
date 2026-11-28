/*
 * SPDX-FileCopyrightText: Copyright 2020-2026 OpenRTX Contributors
 *
 * SPDX-License-Identifier: GPL-3.0-or-later
 */

#ifndef LSF_DSP_H
#define LSF_DSP_H

/**
 * Load the DSP firmware and start the DSP.
 *
 * @return 0 on success.
 */
int lsf_dsp_init(void);

/**
 * Stop the DSP: stalled, its clocks off. A reset of the application core
 * leaves it running otherwise, and its UART interrupts halt the next boot
 * before lsf_dsp_init() masks them.
 */
void lsf_dsp_stop(void);

#endif /* LSF_DSP_H */
