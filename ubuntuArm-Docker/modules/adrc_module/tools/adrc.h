/* SPDX-License-Identifier: MIT */
/*
 * libadrc - user-space access to the ADRCStepperMotor_ip v1.1 controller.
 *
 * Reads and writes registers through the sysfs interface of the
 * `adrccontroller` kernel driver. Values go in and out as doubles in
 * engineering units (rad, rad/s, A, V, counts...). The library converts to
 * and from each register's raw fixed-point format.
 *
 *   adrc_t *h;
 *   double iq;
 *   if (adrc_open(&h, NULL) == 0) {          // NULL = auto-detect device
 *       adrc_set(h, "gain_kpth", 1.234);     // rounded to sfix32_En20
 *       if (adrc_get(h, "iq", &iq) == 0)
 *           printf("iq = %f A\n", iq);
 *       adrc_close(h);
 *   }
 *
 * Telemetry: each adrc_get() of a telemetry name takes a NEW hardware
 * snapshot. To get several telemetry values from the SAME instant, use
 * adrc_get_many(), which takes one snapshot for all of them.
 *
 * Writing: a value is rounded to the nearest representable raw value. It is
 * rejected (not saturated) if it is outside the register's range, or if it
 * is not a whole number for an integer register. Use adrc_encode() to see the
 * exact raw value, and therefore the quantised value, before writing.
 *
 * Functions return 0 on success or a negative errno value:
 *   -ENOENT  unknown register name, or no adrccontroller device found
 *   -EACCES  register is read-only (write) or write-only (read)
 *   -ERANGE  value out of range for the register format
 *   -EINVAL  NaN/Inf, or a non-integer value for an integer register
 *   -EBUSY   rejected by the driver (e.g. preset while running)
 *   -EIO     sysfs I/O failed or returned unparsable text
 *   -ENOMEM  allocation failure
 *
 * Link with -lm.
 */
#ifndef ADRC_H
#define ADRC_H

#include <stddef.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

#define ADRC_DRIVER_SYSFS	"/sys/bus/platform/drivers/adrccontroller"
#define ADRC_ENV_SYSFS		"ADRC_SYSFS"	/* overrides auto-detection */
#define ADRC_NUM_GAINS		15

typedef struct adrc adrc_t;

/* Where a register's raw value comes from. */
typedef enum {
	ADRC_SRC_ATTR,		/* its own sysfs attribute file */
	ADRC_SRC_TELEM,		/* a word of the telemetry snapshot */
} adrc_src_t;

/* Flags */
#define ADRC_F_HEX	0x1	/* print the raw value as hex (IDs, bitfields) */
#define ADRC_F_BOOL	0x2	/* value is 0 or 1 */
#define ADRC_F_W	0x4	/* writable */
#define ADRC_F_WO	0x8	/* write-only action (cannot be read) */

typedef struct adrc_reg_info {
	const char *name;	/* lookup key, e.g. "iq", "gain_kpth" */
	const char *unit;	/* engineering unit, "" if dimensionless */
	const char *type;	/* hardware format, e.g. "sfix32_En20" */
	const char *desc;	/* one-line description */
	adrc_src_t  src;
	const char *attr;	/* ADRC_SRC_ATTR: sysfs file name */
	int         telem;	/* ADRC_SRC_TELEM: snapshot word index */
	double      scale;	/* value = raw * scale */
	int         bit;	/* >= 0: value = bit 'bit' of raw (0/1) */
	unsigned    flags;	/* ADRC_F_* */
	int64_t     raw_min;	/* valid raw range for writes */
	int64_t     raw_max;
} adrc_reg_info_t;

/* Open a device. sysfs_dir NULL: use $ADRC_SYSFS, else the first device
 * bound to the adrccontroller driver. */
int  adrc_open(adrc_t **out, const char *sysfs_dir);
void adrc_close(adrc_t *h);
const char *adrc_sysfs_dir(const adrc_t *h);

/* ---- read ---- */

/* Value in engineering units. */
int adrc_get(adrc_t *h, const char *name, double *value);

/* Raw register contents (sign-extended for signed types). */
int adrc_get_raw(adrc_t *h, const char *name, int64_t *raw);

/* Several values; all telemetry names share ONE snapshot. values or raw may
 * be NULL. */
int adrc_get_many(adrc_t *h, const char *const *names, size_t n,
		  double *values, int64_t *raw);

/* ---- write ---- */

/* Convert an engineering value to the register's raw form (no I/O).
 * The quantised value actually written is raw * info->scale. */
int adrc_encode(const char *name, double value, int64_t *raw);

/* Write a value in engineering units. */
int adrc_set(adrc_t *h, const char *name, double value);

/* Write a raw register value (range-checked). */
int adrc_set_raw(adrc_t *h, const char *name, int64_t raw);

/* Write all 15 gains, in gain_* table order (kpth first), applied together
 * by one hardware strobe. */
int adrc_set_gains(adrc_t *h, const double gains[ADRC_NUM_GAINS]);

/* ---- register table ---- */
const adrc_reg_info_t *adrc_reg_lookup(const char *name);
size_t adrc_reg_count(void);
const adrc_reg_info_t *adrc_reg_at(size_t i);

#ifdef __cplusplus
}
#endif

#endif /* ADRC_H */
