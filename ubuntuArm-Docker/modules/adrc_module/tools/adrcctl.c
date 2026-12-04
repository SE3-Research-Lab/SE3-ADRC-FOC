// SPDX-License-Identifier: MIT
/*
 * adrcctl - read and write ADRCStepperMotor_ip registers in engineering units.
 *
 *   adrcctl iq id omega              read (one telemetry snapshot)
 *   adrcctl gain_kpth 1.234          write
 *   adrcctl id_ref=-0.5 halt 0 iq    mixed, processed left to right
 *   adrcctl gains g0 g1 ... g14      all 15 gains, applied together
 *   adrcctl all                      read every readable register
 *   adrcctl -l                       list registers
 */
#include "adrc.h"

#include <errno.h>
#include <getopt.h>
#include <inttypes.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static int quiet, rawonly;

static void usage(FILE *f, const char *prog)
{
	fprintf(f,
		"Usage: %s [options] ARG...\n"
		"Read and write ADRC controller registers in engineering units.\n\n"
		"Arguments, processed left to right:\n"
		"  NAME              read NAME\n"
		"  NAME VALUE        write VALUE (a number in the units shown by -l)\n"
		"  NAME=VALUE        write VALUE\n"
		"  gains V0 .. V14   write all 15 gains at once (kpth first, -l order)\n"
		"  all               read every readable register (must be alone)\n"
		"Consecutive reads share one telemetry snapshot.\n"
		"Options must come before arguments, so negative values work.\n\n"
		"Options:\n"
		"  -d DIR   sysfs device directory (default: $%s, then auto-detect)\n"
		"  -q       reads print the value only; writes print nothing\n"
		"  -r       reads print the raw register value only\n"
		"  -l       list register names, formats, units and access\n"
		"  -h       this help\n",
		prog, ADRC_ENV_SYSFS);
}

static void list_regs(void)
{
	size_t i;

	printf("%-26s %-12s %-7s %-3s %s\n", "NAME", "FORMAT", "UNIT", "ACC",
	       "DESCRIPTION");
	for (i = 0; i < adrc_reg_count(); i++) {
		const adrc_reg_info_t *r = adrc_reg_at(i);
		const char *acc = (r->flags & ADRC_F_WO) ? "W" :
				  (r->flags & ADRC_F_W) ? "RW" : "R";

		printf("%-26s %-12s %-7s %-3s %s\n", r->name, r->type,
		       *r->unit ? r->unit : "-", acc, r->desc);
	}
}

static int parse_number(const char *s, double *out)
{
	char *end;

	if (!s || !*s)
		return 0;
	errno = 0;
	*out = strtod(s, &end);
	return errno == 0 && *end == '\0';
}

static const char *err_hint(int err, int is_write)
{
	switch (err) {
	case -EACCES: return is_write ? "register is read-only"
				      : "register is write-only (give a value, e.g. NAME 1)";
	case -ERANGE: return "value out of range for the register format";
	case -EINVAL: return "invalid value (must be finite; integer registers need whole numbers)";
	case -EBUSY:  return "rejected by driver (e.g. preset only while halted)";
	default:      return strerror(-err);
	}
}

static void print_full(const adrc_reg_info_t *r, double v, int64_t raw)
{
	if (r->flags & ADRC_F_HEX)
		printf("%-26s 0x%08" PRIx32 "\n", r->name, (uint32_t)raw);
	else if (r->flags & ADRC_F_BOOL)
		printf("%-26s %d\n", r->name, v != 0.0);
	else if (r->scale == 1.0)
		printf("%-26s %14" PRId64 " %-7s\n", r->name, raw, r->unit);
	else
		printf("%-26s %14.6f %-7s (raw %" PRId64 ", %s)\n",
		       r->name, v, r->unit, raw, r->type);
}

/* Read and print a batch of names (one snapshot). */
static int do_reads(adrc_t *h, const char **names, size_t n)
{
	double vals[64];
	int64_t raws[64];
	size_t i;
	int ret;

	if (!n)
		return 0;
	ret = adrc_get_many(h, names, n, vals, raws);
	if (ret) {
		fprintf(stderr, "adrcctl: read failed: %s\n", err_hint(ret, 0));
		return ret;
	}
	for (i = 0; i < n; i++) {
		if (rawonly)
			printf("%" PRId64 "\n", raws[i]);
		else if (quiet)
			printf("%.9g\n", vals[i]);
		else
			print_full(adrc_reg_lookup(names[i]), vals[i], raws[i]);
	}
	return 0;
}

/* Write one value, then read it back to confirm (unless write-only). */
static int do_write(adrc_t *h, const char *name, double value)
{
	const adrc_reg_info_t *r = adrc_reg_lookup(name);
	int64_t raw, rb;
	int ret;

	ret = adrc_encode(name, value, &raw);
	if (!ret)
		ret = adrc_set_raw(h, name, raw);
	if (ret) {
		fprintf(stderr, "adrcctl: write %s = %g failed: %s\n",
			name, value, err_hint(ret, 1));
		return ret;
	}
	if (quiet)
		return 0;

	if (r->scale == 1.0)
		printf("%-26s <- %" PRId64 " %s\n", name, raw, r->unit);
	else
		printf("%-26s <- %.9g %s (raw %" PRId64 ", quantised %.9g)\n",
		       name, value, r->unit, raw, (double)raw * r->scale);

	if (!(r->flags & ADRC_F_WO) && adrc_get_raw(h, name, &rb) == 0 && rb != raw)
		fprintf(stderr, "adrcctl: warning: %s reads back %" PRId64
			", expected %" PRId64 "\n", name, rb, raw);
	return 0;
}

static int do_gains(adrc_t *h, char **argv, int argc)
{
	double g[ADRC_NUM_GAINS];
	int i, ret;

	if (argc < ADRC_NUM_GAINS) {
		fprintf(stderr, "adrcctl: gains needs %d values\n", ADRC_NUM_GAINS);
		return -EINVAL;
	}
	for (i = 0; i < ADRC_NUM_GAINS; i++) {
		if (!parse_number(argv[i], &g[i])) {
			fprintf(stderr, "adrcctl: gains: '%s' is not a number\n", argv[i]);
			return -EINVAL;
		}
	}
	ret = adrc_set_gains(h, g);
	if (ret) {
		fprintf(stderr, "adrcctl: write gains failed: %s\n", err_hint(ret, 1));
		return ret;
	}
	if (!quiet)
		printf("%-26s <- %d values applied\n", "gains", ADRC_NUM_GAINS);
	return 0;
}

int main(int argc, char **argv)
{
	const char *dir = NULL;
	const char *batch[64];
	size_t nb = 0;
	adrc_t *h;
	int opt, ret = 0, i;

	/* '+' stops at the first non-option, so "-0.5" is a value, not a flag. */
	while ((opt = getopt(argc, argv, "+d:qrlh")) != -1) {
		switch (opt) {
		case 'd': dir = optarg; break;
		case 'q': quiet = 1; break;
		case 'r': rawonly = 1; break;
		case 'l': list_regs(); return 0;
		case 'h': usage(stdout, argv[0]); return 0;
		default:  usage(stderr, argv[0]); return 2;
		}
	}
	if (optind >= argc) {
		usage(stderr, argv[0]);
		return 2;
	}

	ret = adrc_open(&h, dir);
	if (ret) {
		fprintf(stderr, "adrcctl: cannot open device%s%s: %s\n",
			dir ? " " : "", dir ? dir : "", strerror(-ret));
		if (ret == -ENOENT && !dir)
			fprintf(stderr, "adrcctl: is the adrccontroller driver bound? (%s)\n",
				ADRC_DRIVER_SYSFS);
		return 1;
	}

	if (argc - optind == 1 && strcmp(argv[optind], "all") == 0) {
		for (size_t k = 0; k < adrc_reg_count() && nb < 64; k++)
			if (!(adrc_reg_at(k)->flags & ADRC_F_WO))
				batch[nb++] = adrc_reg_at(k)->name;
		ret = do_reads(h, batch, nb);
		adrc_close(h);
		return ret ? 1 : 0;
	}

	for (i = optind; i < argc && !ret; i++) {
		char name[64];
		const char *arg = argv[i], *eq = strchr(arg, '=');
		double v;

		if (strcmp(arg, "gains") == 0) {
			ret = do_reads(h, batch, nb);
			nb = 0;
			if (!ret)
				ret = do_gains(h, argv + i + 1, argc - i - 1);
			i += ADRC_NUM_GAINS;
			continue;
		}

		if (eq) {				/* NAME=VALUE */
			size_t len = (size_t)(eq - arg);

			if (len >= sizeof(name)) {
				ret = -ENOENT;
				break;
			}
			memcpy(name, arg, len);
			name[len] = '\0';
			if (!adrc_reg_lookup(name)) {
				fprintf(stderr, "adrcctl: unknown register '%s' (try -l)\n", name);
				ret = -ENOENT;
				break;
			}
			if (!parse_number(eq + 1, &v)) {
				fprintf(stderr, "adrcctl: '%s' is not a number\n", eq + 1);
				ret = -EINVAL;
				break;
			}
			ret = do_reads(h, batch, nb);
			nb = 0;
			if (!ret)
				ret = do_write(h, name, v);
			continue;
		}

		if (!adrc_reg_lookup(arg)) {
			fprintf(stderr, "adrcctl: unknown register '%s' (try -l)\n", arg);
			ret = -ENOENT;
			break;
		}

		if (i + 1 < argc && parse_number(argv[i + 1], &v)) {	/* NAME VALUE */
			ret = do_reads(h, batch, nb);
			nb = 0;
			if (!ret)
				ret = do_write(h, arg, v);
			i++;
			continue;
		}

		if (nb == 64) {				/* NAME: batch the read */
			ret = do_reads(h, batch, nb);
			nb = 0;
		}
		batch[nb++] = arg;
	}
	if (!ret)
		ret = do_reads(h, batch, nb);

	adrc_close(h);
	if (ret == -ENOENT || ret == -EINVAL)
		return 2;
	return ret ? 1 : 0;
}
