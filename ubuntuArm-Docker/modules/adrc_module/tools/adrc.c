// SPDX-License-Identifier: MIT
/*
 * libadrc - see adrc.h.
 *
 * Scaling follows documentation/product_guide.md (ADRCStepperMotor_ip v1.1):
 *   sfix32_En16 -> raw / 2^16,  sfix32_En20 -> raw / 2^20,
 *   position    -> counts * 2*pi / 20000,  elec angle -> counts * 2*pi / 400.
 */
#include "adrc.h"

#include <dirent.h>
#include <errno.h>
#include <fcntl.h>
#include <limits.h>
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>

#define EN16		(1.0 / 65536.0)
#define EN20		(1.0 / 1048576.0)
#define PI		3.14159265358979323846
#define RAD_PER_COUNT	(2.0 * PI / 20000.0)	/* 5000-line encoder, x4 */
#define RAD_PER_ECOUNT	(2.0 * PI / 400.0)	/* 400 counts / electrical cycle */

#define NUM_TELEM	17

struct adrc {
	char dir[PATH_MAX];
};

/* Order of the snapshot words, matching the `telemetry` sysfs file. */
static const char *const telem_names[NUM_TELEM] = {
	"status", "position_counts", "elec_count", "omega", "iq_ref",
	"id", "iq", "vd", "vq", "vd_applied", "vq_applied",
	"velocity_adrc_x1", "velocity_adrc_x2", "id_adrc_x1", "id_adrc_x2",
	"iq_adrc_x1", "iq_adrc_x2",
};

/* Raw ranges by hardware format */
#define R_S32	INT32_MIN, INT32_MAX
#define R_U32	0, UINT32_MAX
#define R_U16	0, UINT16_MAX
#define R_BOOL	0, 1

#define ATTR(n, u, t, d, a, s, f, r) \
	{ n, u, t, d, ADRC_SRC_ATTR, a, -1, s, -1, f, r }
#define TEL(n, u, t, d, i, s, f) \
	{ n, u, t, d, ADRC_SRC_TELEM, NULL, i, s, -1, f, R_S32 }
#define TBIT(n, d, b) \
	{ n, "", "bool", d, ADRC_SRC_TELEM, NULL, 0, 1.0, b, ADRC_F_BOOL, R_BOOL }
#define GAIN(n, u, d) \
	ATTR("gain_" n, u, "sfix32_En20", d, "gain_" n, EN20, ADRC_F_W, R_S32)

static const adrc_reg_info_t regs[] = {
	/* --- identification / control --- */
	ATTR("timestamp", "", "uint32", "IP build ID (yymmddHHMM)",
	     "timestamp", 1.0, ADRC_F_HEX, R_U32),
	ATTR("ipcore_enable", "", "bool", "HDL Coder clock enable (read-only, keep at 1)",
	     "ipcore_enable", 1.0, ADRC_F_BOOL, R_BOOL),
	ATTR("halt", "", "bool", "ctrl_halt: 1 = halt (bridge off), 0 = run",
	     "halt", 1.0, ADRC_F_BOOL | ADRC_F_W, R_BOOL),
	ATTR("soft_reset", "", "bool", "Write 1: soft-reset the core (all config lost)",
	     "soft_reset", 1.0, ADRC_F_BOOL | ADRC_F_W | ADRC_F_WO, R_BOOL),
	ATTR("elec_zero", "", "bool", "Write 1: zero the electrical-angle counter",
	     "elec_zero", 1.0, ADRC_F_BOOL | ADRC_F_W | ADRC_F_WO, R_BOOL),

	/* --- configuration --- */
	ATTR("position_target", "rad", "sfix32_En16", "Mechanical position setpoint",
	     "position_target", EN16, ADRC_F_W, R_S32),
	ATTR("id_ref", "A", "sfix32_En20", "d-axis current reference (HW clamp +-2.4 A)",
	     "id_ref", EN20, ADRC_F_W, R_S32),
	ATTR("adc_offset_a", "code", "uint16", "Phase-A ADC zero-current code",
	     "adc_offset_a", 1.0, ADRC_F_W, R_U16),
	ATTR("adc_offset_b", "code", "uint16", "Phase-B ADC zero-current code",
	     "adc_offset_b", 1.0, ADRC_F_W, R_U16),
	ATTR("preset_val", "counts", "int32", "Encoder preset; write applies it (halted only)",
	     "preset", 1.0, ADRC_F_W, R_S32),

	/* --- gains (read: active set; write: stage + strobe + verify) --- */
	GAIN("kpth", "1/s", "Position P-gain (rad error -> rad/s)"),
	GAIN("k1_s_bs", "", "Velocity ADRC K1_s_bs"),
	GAIN("beta_s_1", "", "Velocity ADRC beta_s_1"),
	GAIN("beta_s_2", "", "Velocity ADRC beta_s_2"),
	GAIN("gam_s_1", "", "Velocity ADRC gam_s_1"),
	GAIN("gam_s_2", "", "Velocity ADRC gam_s_2"),
	GAIN("alpha_s_1", "", "Velocity ADRC alpha_s_1"),
	GAIN("alpha_s_2", "", "Velocity ADRC alpha_s_2"),
	GAIN("k1_iqd_biq", "", "Current ADRC k1_iqd_biq (d and q)"),
	GAIN("beta_iqd_1", "", "Current ADRC beta_iqd_1"),
	GAIN("beta_iqd_2", "", "Current ADRC beta_iqd_2"),
	GAIN("gam_iqd_1", "", "Current ADRC gam_iqd_1"),
	GAIN("gam_iqd_2", "", "Current ADRC gam_iqd_2"),
	GAIN("alpha_iqd_1", "", "Current ADRC alpha_iqd_1"),
	GAIN("alpha_iqd_2", "", "Current ADRC alpha_iqd_2"),

	/* --- telemetry (snapshot, read-only) --- */
	TEL("status", "", "bitfield", "Status word", 0, 1.0, ADRC_F_HEX),
	TBIT("status.halted", "Status bit 0: ctrl_halt", 0),
	TBIT("status.position_saturated", "Status bit 1: velocity command clamped", 1),
	TBIT("status.iq_ref_saturated", "Status bit 2: iq_ref clamped", 2),
	TBIT("status.vd_saturated", "Status bit 3: d current ADRC output clamped", 3),
	TBIT("status.vq_saturated", "Status bit 4: q current ADRC output clamped", 4),
	TEL("position_counts", "counts", "int32", "Encoder position (20000/rev)", 1, 1.0, 0),
	TEL("position", "rad", "int32", "Encoder position as mechanical angle", 1, RAD_PER_COUNT, 0),
	TEL("elec_count", "counts", "int32", "Electrical angle counter (0..399)", 2, 1.0, 0),
	TEL("elec_angle", "rad", "int32", "Electrical angle", 2, RAD_PER_ECOUNT, 0),
	TEL("omega", "rad/s", "sfix32_En16", "Measured mechanical speed", 3, EN16, 0),
	TEL("iq_ref", "A", "sfix32_En20", "q-current reference (post clamp)", 4, EN20, 0),
	TEL("id", "A", "sfix32_En20", "Measured d-axis current", 5, EN20, 0),
	TEL("iq", "A", "sfix32_En20", "Measured q-axis current", 6, EN20, 0),
	TEL("vd", "V", "sfix32_En20", "d-axis voltage command (after halt zeroing)", 7, EN20, 0),
	TEL("vq", "V", "sfix32_En20", "q-axis voltage command (after halt zeroing)", 8, EN20, 0),
	TEL("vd_applied", "V", "sfix32_En20", "d-axis voltage realised by PWM", 9, EN20, 0),
	TEL("vq_applied", "V", "sfix32_En20", "q-axis voltage realised by PWM", 10, EN20, 0),
	TEL("velocity_adrc_x1", "A", "sfix32_En16", "Velocity ADRC controller state x1 (iq units)", 11, EN16, 0),
	TEL("velocity_adrc_x2", "A", "sfix32_En16", "Velocity ADRC controller state x2 (iq units)", 12, EN16, 0),
	TEL("id_adrc_x1", "V", "sfix32_En20", "d current ADRC controller state x1 (vd units)", 13, EN20, 0),
	TEL("id_adrc_x2", "V", "sfix32_En20", "d current ADRC controller state x2 (vd units)", 14, EN20, 0),
	TEL("iq_adrc_x1", "V", "sfix32_En20", "q current ADRC controller state x1 (vq units)", 15, EN20, 0),
	TEL("iq_adrc_x2", "V", "sfix32_En20", "q current ADRC controller state x2 (vq units)", 16, EN20, 0),
};

#define NUM_REGS (sizeof(regs) / sizeof(regs[0]))

size_t adrc_reg_count(void)
{
	return NUM_REGS;
}

const adrc_reg_info_t *adrc_reg_at(size_t i)
{
	return i < NUM_REGS ? &regs[i] : NULL;
}

const adrc_reg_info_t *adrc_reg_lookup(const char *name)
{
	size_t i;

	if (!name)
		return NULL;
	for (i = 0; i < NUM_REGS; i++)
		if (strcmp(regs[i].name, name) == 0)
			return &regs[i];
	return NULL;
}

/* ------------------------------------------------------------------------ */
/* sysfs I/O                                                                 */
/* ------------------------------------------------------------------------ */

static int make_path(const adrc_t *h, const char *file, char *path, size_t len)
{
	if (snprintf(path, len, "%s/%s", h->dir, file) >= (int)len)
		return -ENAMETOOLONG;
	return 0;
}

static int read_text(const adrc_t *h, const char *file, char *buf, size_t len)
{
	char path[PATH_MAX];
	ssize_t n;
	int fd, ret;

	ret = make_path(h, file, path, sizeof(path));
	if (ret)
		return ret;
	fd = open(path, O_RDONLY | O_CLOEXEC);
	if (fd < 0)
		return -errno;
	n = read(fd, buf, len - 1);	/* sysfs returns the whole file at once */
	ret = n < 0 ? -errno : 0;
	close(fd);
	if (ret)
		return ret;
	buf[n] = '\0';
	return 0;
}

/* sysfs reports a store() error as the write() errno, so use write(2) and
 * not stdio, which would hide it until fclose(). */
static int write_text(const adrc_t *h, const char *file, const char *text)
{
	char path[PATH_MAX];
	size_t len = strlen(text);
	ssize_t n;
	int fd, ret;

	ret = make_path(h, file, path, sizeof(path));
	if (ret)
		return ret;
	fd = open(path, O_WRONLY | O_CLOEXEC);
	if (fd < 0)
		return -errno;
	n = write(fd, text, len);
	if (n < 0)
		ret = -errno;
	else if ((size_t)n != len)
		ret = -EIO;
	close(fd);
	return ret;
}

static int parse_int(const char *s, int64_t *out)
{
	char *end;
	long long v;

	errno = 0;
	v = strtoll(s, &end, 0);
	if (errno || end == s)
		return -EIO;
	*out = v;
	return 0;
}

static int read_attr(const adrc_t *h, const char *attr, int64_t *raw)
{
	char buf[64];
	int ret = read_text(h, attr, buf, sizeof(buf));

	return ret ? ret : parse_int(buf, raw);
}

/* One read of the `telemetry` file = one hardware snapshot. */
static int read_snapshot(const adrc_t *h, int64_t t[NUM_TELEM])
{
	char buf[2048];
	char *line, *save = NULL;
	unsigned found = 0;
	int i, ret;

	ret = read_text(h, "telemetry", buf, sizeof(buf));
	if (ret)
		return ret;

	for (line = strtok_r(buf, "\n", &save); line;
	     line = strtok_r(NULL, "\n", &save)) {
		char *sp = strchr(line, ' ');

		if (!sp)
			return -EIO;
		*sp = '\0';
		for (i = 0; i < NUM_TELEM; i++) {
			if (strcmp(line, telem_names[i]) == 0) {
				if (parse_int(sp + 1, &t[i]))
					return -EIO;
				found |= 1u << i;
				break;
			}
		}
	}
	return found == (1u << NUM_TELEM) - 1 ? 0 : -EIO;
}

static double to_value(const adrc_reg_info_t *r, int64_t raw)
{
	if (r->bit >= 0)
		return (double)((raw >> r->bit) & 1);
	return (double)raw * r->scale;
}

/* ------------------------------------------------------------------------ */
/* open / close                                                              */
/* ------------------------------------------------------------------------ */

static int is_device_dir(const char *dir)
{
	char path[PATH_MAX];

	if (snprintf(path, sizeof(path), "%s/timestamp", dir) >= (int)sizeof(path))
		return 0;
	return access(path, R_OK) == 0;
}

static int find_device(char *out, size_t len)
{
	DIR *d = opendir(ADRC_DRIVER_SYSFS);
	struct dirent *e;
	int ret = -ENOENT;

	if (!d)
		return -ENOENT;
	while ((e = readdir(d)) != NULL) {
		char path[PATH_MAX];

		/* Bound devices appear as "<address>.<node>" symlinks. */
		if (e->d_name[0] == '.' || !strchr(e->d_name, '.'))
			continue;
		if (snprintf(path, sizeof(path), "%s/%s", ADRC_DRIVER_SYSFS,
			     e->d_name) >= (int)sizeof(path))
			continue;
		if (is_device_dir(path)) {
			if (!realpath(path, out))
				snprintf(out, len, "%s", path);
			ret = 0;
			break;
		}
	}
	closedir(d);
	return ret;
}

int adrc_open(adrc_t **out, const char *sysfs_dir)
{
	adrc_t *h;
	int ret = 0;

	if (!out)
		return -EINVAL;
	*out = NULL;

	h = calloc(1, sizeof(*h));
	if (!h)
		return -ENOMEM;

	if (!sysfs_dir)
		sysfs_dir = getenv(ADRC_ENV_SYSFS);
	if (sysfs_dir && *sysfs_dir) {
		if (snprintf(h->dir, sizeof(h->dir), "%s", sysfs_dir) >= (int)sizeof(h->dir))
			ret = -ENAMETOOLONG;
		else if (!is_device_dir(h->dir))
			ret = -ENOENT;
	} else {
		ret = find_device(h->dir, sizeof(h->dir));
	}

	if (ret) {
		free(h);
		return ret;
	}
	*out = h;
	return 0;
}

void adrc_close(adrc_t *h)
{
	free(h);
}

const char *adrc_sysfs_dir(const adrc_t *h)
{
	return h ? h->dir : NULL;
}

/* ------------------------------------------------------------------------ */
/* read                                                                      */
/* ------------------------------------------------------------------------ */

int adrc_get_many(adrc_t *h, const char *const *names, size_t n,
		  double *values, int64_t *raw)
{
	int64_t snap[NUM_TELEM];
	int have_snap = 0;
	size_t i;
	int ret;

	if (!h || (!names && n))
		return -EINVAL;

	/* Validate every name first, so a typo fails before any I/O. */
	for (i = 0; i < n; i++) {
		const adrc_reg_info_t *r = adrc_reg_lookup(names[i]);

		if (!r)
			return -ENOENT;
		if (r->flags & ADRC_F_WO)
			return -EACCES;
	}

	for (i = 0; i < n; i++) {
		const adrc_reg_info_t *r = adrc_reg_lookup(names[i]);
		int64_t v;

		if (r->src == ADRC_SRC_TELEM) {
			if (!have_snap) {
				ret = read_snapshot(h, snap);
				if (ret)
					return ret;
				have_snap = 1;
			}
			v = snap[r->telem];
		} else {
			ret = read_attr(h, r->attr, &v);
			if (ret)
				return ret;
		}
		if (raw)
			raw[i] = v;
		if (values)
			values[i] = to_value(r, v);
	}
	return 0;
}

int adrc_get(adrc_t *h, const char *name, double *value)
{
	return adrc_get_many(h, &name, 1, value, NULL);
}

int adrc_get_raw(adrc_t *h, const char *name, int64_t *raw)
{
	return adrc_get_many(h, &name, 1, NULL, raw);
}

/* ------------------------------------------------------------------------ */
/* write                                                                     */
/* ------------------------------------------------------------------------ */

static int encode(const adrc_reg_info_t *r, double value, int64_t *raw)
{
	double x;

	if (!(r->flags & ADRC_F_W))
		return -EACCES;
	if (!isfinite(value))
		return -EINVAL;

	x = value / r->scale;
	/* Integer formats (counts, ADC codes, bools) must be given exactly. */
	if (r->scale == 1.0 && fabs(x - round(x)) > 1e-9)
		return -EINVAL;
	x = round(x);			/* nearest representable, ties away from 0 */
	if (x < (double)r->raw_min || x > (double)r->raw_max)
		return -ERANGE;
	*raw = (int64_t)x;
	return 0;
}

int adrc_encode(const char *name, double value, int64_t *raw)
{
	const adrc_reg_info_t *r = adrc_reg_lookup(name);

	if (!r)
		return -ENOENT;
	if (!raw)
		return -EINVAL;
	return encode(r, value, raw);
}

int adrc_set_raw(adrc_t *h, const char *name, int64_t raw)
{
	const adrc_reg_info_t *r = adrc_reg_lookup(name);
	char buf[32];

	if (!h)
		return -EINVAL;
	if (!r)
		return -ENOENT;
	if (!(r->flags & ADRC_F_W))
		return -EACCES;
	if (raw < r->raw_min || raw > r->raw_max)
		return -ERANGE;

	snprintf(buf, sizeof(buf), "%lld\n", (long long)raw);
	return write_text(h, r->attr, buf);
}

int adrc_set(adrc_t *h, const char *name, double value)
{
	const adrc_reg_info_t *r = adrc_reg_lookup(name);
	int64_t raw;
	int ret;

	if (!h)
		return -EINVAL;
	if (!r)
		return -ENOENT;
	ret = encode(r, value, &raw);
	return ret ? ret : adrc_set_raw(h, name, raw);
}

int adrc_set_gains(adrc_t *h, const double gains[ADRC_NUM_GAINS])
{
	char buf[ADRC_NUM_GAINS * 13 + 2];
	size_t len = 0;
	int i, ret;

	if (!h || !gains)
		return -EINVAL;

	for (i = 0; i < ADRC_NUM_GAINS; i++) {
		/* Gains occupy a contiguous run of the table starting at gain_kpth. */
		const adrc_reg_info_t *r = adrc_reg_lookup("gain_kpth") + i;
		int64_t raw;

		ret = encode(r, gains[i], &raw);
		if (ret)
			return ret;
		len += (size_t)snprintf(buf + len, sizeof(buf) - len, "%lld%c",
					(long long)raw,
					i == ADRC_NUM_GAINS - 1 ? '\n' : ' ');
	}
	return write_text(h, "gains", buf);
}
