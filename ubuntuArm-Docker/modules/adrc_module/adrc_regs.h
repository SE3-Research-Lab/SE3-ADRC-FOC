/* SPDX-License-Identifier: GPL-2.0 */
/*
 * Register map for ADRCStepperMotor_ip v1.1 (HDL Coder, build 2612031247).
 *
 * Source of truth: src/hdl/adrc_hdl_prj/ipcore/ADRCStepperMotor_ip_v1_1/
 *                  include/ADRCStepperMotor_ip_addr.h
 * Behaviour:       documentation/product_guide.md
 *
 * Hardware rules the driver relies on:
 *  - Only full 32-bit writes (WSTRB = 0xF) are accepted. Narrower writes are
 *    dropped silently, so always use writel().
 *  - Gain words are staged and only applied by a write of 1 to ADRC_GAINS_STROBE.
 *    Reading a gain word returns the ACTIVE value, not the staged one.
 *  - Telemetry is a write-triggered snapshot: write 1 to ADRC_TELEM_STROBE,
 *    then read ADRC_TELEM(0..16).
 *  - CTRL_HALT resets to 1 (halted). IPCORE_ENABLE must stay at 1, because
 *    clearing it freezes the PWM safety gate.
 */
#ifndef ADRC_REGS_H
#define ADRC_REGS_H

#define ADRC_EXPECTED_TIMESTAMP	0x9BB06F0Fu	/* 2612031247 */

/* IP core control */
#define ADRC_IPCORE_RESET	0x000	/* W: bit0 = 1 soft-resets the whole core */
#define ADRC_IPCORE_ENABLE	0x004	/* RW: clock enable, keep at 1 */
#define ADRC_IPCORE_TIMESTAMP	0x008	/* R: build ID */

/* Scalar configuration (applied on the next clock) */
#define ADRC_POSITION_TARGET	0x100	/* sfix32_En16, rad */
#define ADRC_ID_REF		0x104	/* sfix32_En20, A (HW clamp +-2.4 A) */
#define ADRC_ADC_A_OFFSET	0x108	/* uint16 */
#define ADRC_ADC_B_OFFSET	0x10C	/* uint16 */
#define ADRC_PRESET_VAL		0x110	/* int32, encoder counts */
#define ADRC_PRESET_EN		0x114	/* bit0, level: holds position at preset */
#define ADRC_ELEC_ZERO		0x118	/* bit0, level: holds elec angle at 0 */
#define ADRC_ANGLE_OVERRIDE	0x11C	/* reserved for V2, no effect */
#define ADRC_OVERRIDE_EN	0x120	/* reserved for V2, no effect */
#define ADRC_POS_FREEZE		0x124	/* reserved for V2, no effect */
#define ADRC_CTRL_HALT		0x128	/* bit0: 1 = halted (reset value), 0 = run */

/* Gain vector: 15 x sfix32_En20, staged, then applied by the strobe */
#define ADRC_NUM_GAINS		15
#define ADRC_GAIN(n)		(0x200 + 4 * (n))
#define ADRC_GAINS_STROBE	0x240

enum adrc_gain_idx {
	ADRC_G_KPTH = 0,
	ADRC_G_K1_S_BS,
	ADRC_G_BETA_S_1,
	ADRC_G_BETA_S_2,
	ADRC_G_GAM_S_1,
	ADRC_G_GAM_S_2,
	ADRC_G_ALPHA_S_1,
	ADRC_G_ALPHA_S_2,
	ADRC_G_K1_IQD_BIQ,
	ADRC_G_BETA_IQD_1,
	ADRC_G_BETA_IQD_2,
	ADRC_G_GAM_IQD_1,
	ADRC_G_GAM_IQD_2,
	ADRC_G_ALPHA_IQD_1,
	ADRC_G_ALPHA_IQD_2,
};

/* Telemetry snapshot: 17 x 32-bit words, write-strobed */
#define ADRC_NUM_TELEM		17
#define ADRC_TELEM(n)		(0x300 + 4 * (n))
#define ADRC_TELEM_STROBE	0x380

enum adrc_telem_idx {
	ADRC_T_STATUS = 0,		/* bitfield, see ADRC_STATUS_* */
	ADRC_T_POSITION_COUNTS,		/* int32 counts (20000/rev) */
	ADRC_T_ELEC_COUNT,		/* int32 0..399 */
	ADRC_T_OMEGA,			/* sfix32_En16 rad/s */
	ADRC_T_IQ_REF,			/* sfix32_En20 A, post clamp */
	ADRC_T_ID,			/* sfix32_En20 A */
	ADRC_T_IQ,			/* sfix32_En20 A */
	ADRC_T_VD,			/* sfix32_En20 V, after halt zeroing */
	ADRC_T_VQ,			/* sfix32_En20 V, after halt zeroing */
	ADRC_T_VD_APPLIED,		/* sfix32_En20 V, PWM-quantised */
	ADRC_T_VQ_APPLIED,		/* sfix32_En20 V, PWM-quantised */
	ADRC_T_VEL_X1,			/* sfix32_En16 A, controller state */
	ADRC_T_VEL_X2,			/* sfix32_En16 A, controller state */
	ADRC_T_ID_X1,			/* sfix32_En20 V, controller state */
	ADRC_T_ID_X2,			/* sfix32_En20 V, controller state */
	ADRC_T_IQ_X1,			/* sfix32_En20 V, controller state */
	ADRC_T_IQ_X2,			/* sfix32_En20 V, controller state */
};

#define ADRC_STATUS_HALTED		BIT(0)
#define ADRC_STATUS_POS_SAT		BIT(1)
#define ADRC_STATUS_IQ_REF_SAT		BIT(2)
#define ADRC_STATUS_VD_SAT		BIT(3)
#define ADRC_STATUS_VQ_SAT		BIT(4)

#endif /* ADRC_REGS_H */
