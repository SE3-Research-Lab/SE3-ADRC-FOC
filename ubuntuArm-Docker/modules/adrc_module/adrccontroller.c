// SPDX-License-Identifier: GPL-2.0
/*
 * adrccontroller - Linux platform driver for ADRCStepperMotor_ip v1.1
 *
 * SE3 Research Lab, Montana State University.
 *
 * The IP is an HDL Coder generated FOC + ADRC stepper controller on the
 * KR260 PL. This driver:
 *   - checks the IP build timestamp at probe and leaves the core halted;
 *   - exposes setpoints, gains, halt/run and a coherent telemetry snapshot
 *     through sysfs (/sys/bus/platform/devices/<addr>.<node>/);
 *   - optionally drives a gate-driver enable GPIO, sequenced with ctrl_halt.
 *
 * Every value is exchanged in RAW fixed-point form (the 32-bit register
 * contents, as a signed decimal integer). Conversion to engineering units is
 * done in user space:
 *   sfix32_En16 : x = raw / 65536.0     (position rad, omega rad/s)
 *   sfix32_En20 : x = raw / 1048576.0   (currents A, voltages V, gains)
 *
 * Device tree node (example; take the real compatible string and address
 * from the DTS generated for the v1.1 bitstream):
 *
 *   adrc_stepper_0: adrc@a0010000 {
 *       compatible = "xlnx,ADRCStepperMotor-ip-1.1";
 *       reg = <0x0 0xa0010000 0x0 0x10000>;
 *       enable-gpios = <&axi_gpio_0 0 0 GPIO_ACTIVE_HIGH>;   // optional
 *   };
 */

#include <linux/bits.h>
#include <linux/delay.h>
#include <linux/device.h>
#include <linux/gpio/consumer.h>
#include <linux/io.h>
#include <linux/kernel.h>
#include <linux/mod_devicetable.h>
#include <linux/module.h>
#include <linux/mutex.h>
#include <linux/platform_device.h>
#include <linux/slab.h>
#include <linux/string.h>
#include <linux/sysfs.h>
#include <linux/version.h>

#include "adrc_regs.h"

static uint expected_timestamp = ADRC_EXPECTED_TIMESTAMP;
module_param(expected_timestamp, uint, 0444);
MODULE_PARM_DESC(expected_timestamp,
		 "Required IPCore_Timestamp value; 0 accepts any build (default 0x9BB06F0F)");

static const char * const adrc_gain_names[ADRC_NUM_GAINS] = {
	"kpth", "k1_s_bs", "beta_s_1", "beta_s_2", "gam_s_1", "gam_s_2",
	"alpha_s_1", "alpha_s_2", "k1_iqd_biq", "beta_iqd_1", "beta_iqd_2",
	"gam_iqd_1", "gam_iqd_2", "alpha_iqd_1", "alpha_iqd_2",
};

static const char * const adrc_telem_names[ADRC_NUM_TELEM] = {
	"status", "position_counts", "elec_count", "omega", "iq_ref",
	"id", "iq", "vd", "vq", "vd_applied", "vq_applied",
	"velocity_adrc_x1", "velocity_adrc_x2", "id_adrc_x1", "id_adrc_x2",
	"iq_adrc_x1", "iq_adrc_x2",
};

struct adrc_dev {
	struct device *dev;
	void __iomem *base;
	struct gpio_desc *enable_gpio;	/* optional gate-driver enable */
	struct mutex lock;		/* serialises multi-register sequences */
};

/* ------------------------------------------------------------------------ */
/* Register access. The IP drops anything narrower than 32 bits, so every     */
/* access goes through these two helpers.                                     */
/* ------------------------------------------------------------------------ */

static inline u32 adrc_rd(struct adrc_dev *a, u32 off)
{
	return readl(a->base + off);
}

static inline void adrc_wr(struct adrc_dev *a, u32 off, u32 val)
{
	writel(val, a->base + off);
}

/*
 * Strobed registers (gains, telemetry) update 2-3 IP clocks after the strobe
 * write handshake. An AXI read queued right behind the strobe can be accepted
 * one clock before that and return the previous value. A dummy read in
 * between always takes long enough to close that window.
 */
static inline void adrc_strobe(struct adrc_dev *a, u32 off)
{
	adrc_wr(a, off, 1);
	(void)adrc_rd(a, ADRC_IPCORE_TIMESTAMP);
}

static bool adrc_is_halted(struct adrc_dev *a)
{
	return adrc_rd(a, ADRC_CTRL_HALT) & 1;
}

/* Stop: halt the controller first (pins low within 2 clocks), then cut the
 * gate driver. Caller holds a->lock. */
static void adrc_halt_locked(struct adrc_dev *a)
{
	adrc_wr(a, ADRC_CTRL_HALT, 1);
	(void)adrc_rd(a, ADRC_CTRL_HALT);	/* make sure the write landed */
	udelay(1);
	if (a->enable_gpio)
		gpiod_set_value_cansleep(a->enable_gpio, 0);
}

/* Run: refuse if the core is frozen, because then the safety gate cannot act.
 * Enable the gate driver, then release the halt. Caller holds a->lock. */
static int adrc_run_locked(struct adrc_dev *a)
{
	if (!(adrc_rd(a, ADRC_IPCORE_ENABLE) & 1)) {
		dev_err(a->dev, "IPCore_Enable is 0; refusing to release halt\n");
		return -EIO;
	}
	if (a->enable_gpio)
		gpiod_set_value_cansleep(a->enable_gpio, 1);
	adrc_wr(a, ADRC_CTRL_HALT, 0);
	return 0;
}

static void adrc_snapshot_locked(struct adrc_dev *a, u32 *buf)
{
	int i;

	adrc_strobe(a, ADRC_TELEM_STROBE);
	for (i = 0; i < ADRC_NUM_TELEM; i++)
		buf[i] = adrc_rd(a, ADRC_TELEM(i));
}

/* Stage all 15 gains, apply them together, and verify the active readback. */
static int adrc_load_gains_locked(struct adrc_dev *a, const s32 *g)
{
	int i;

	for (i = 0; i < ADRC_NUM_GAINS; i++)
		adrc_wr(a, ADRC_GAIN(i), (u32)g[i]);
	adrc_strobe(a, ADRC_GAINS_STROBE);

	for (i = 0; i < ADRC_NUM_GAINS; i++) {
		u32 rb = adrc_rd(a, ADRC_GAIN(i));

		if (rb != (u32)g[i]) {
			dev_err(a->dev, "gain %s readback 0x%08x != 0x%08x\n",
				adrc_gain_names[i], rb, (u32)g[i]);
			return -EIO;
		}
	}
	return 0;
}

static void adrc_read_gains_locked(struct adrc_dev *a, s32 *g)
{
	int i;

	for (i = 0; i < ADRC_NUM_GAINS; i++)
		g[i] = (s32)adrc_rd(a, ADRC_GAIN(i));
}

/* ------------------------------------------------------------------------ */
/* sysfs: identification                                                     */
/* ------------------------------------------------------------------------ */

static ssize_t timestamp_show(struct device *dev,
			      struct device_attribute *attr, char *buf)
{
	struct adrc_dev *a = dev_get_drvdata(dev);

	return sysfs_emit(buf, "0x%08x\n", adrc_rd(a, ADRC_IPCORE_TIMESTAMP));
}
static DEVICE_ATTR_RO(timestamp);

/* Read-only on purpose: clearing IPCore_Enable freezes the PWM safety gate. */
static ssize_t ipcore_enable_show(struct device *dev,
				  struct device_attribute *attr, char *buf)
{
	struct adrc_dev *a = dev_get_drvdata(dev);

	return sysfs_emit(buf, "%u\n", adrc_rd(a, ADRC_IPCORE_ENABLE) & 1);
}
static DEVICE_ATTR_RO(ipcore_enable);

/* ------------------------------------------------------------------------ */
/* sysfs: run control                                                        */
/* ------------------------------------------------------------------------ */

static ssize_t halt_show(struct device *dev,
			 struct device_attribute *attr, char *buf)
{
	struct adrc_dev *a = dev_get_drvdata(dev);

	return sysfs_emit(buf, "%u\n", adrc_is_halted(a));
}

static ssize_t halt_store(struct device *dev, struct device_attribute *attr,
			  const char *buf, size_t count)
{
	struct adrc_dev *a = dev_get_drvdata(dev);
	bool halt;
	int ret;

	ret = kstrtobool(buf, &halt);
	if (ret)
		return ret;

	mutex_lock(&a->lock);
	if (halt)
		adrc_halt_locked(a);
	else
		ret = adrc_run_locked(a);
	mutex_unlock(&a->lock);

	return ret ? ret : count;
}
static DEVICE_ATTR_RW(halt);

static ssize_t soft_reset_store(struct device *dev,
				struct device_attribute *attr,
				const char *buf, size_t count)
{
	struct adrc_dev *a = dev_get_drvdata(dev);
	bool doit;
	int ret;

	ret = kstrtobool(buf, &doit);
	if (ret)
		return ret;
	if (!doit)
		return count;

	mutex_lock(&a->lock);
	adrc_halt_locked(a);
	adrc_wr(a, ADRC_IPCORE_RESET, 1);
	udelay(1);
	/* Reset restores ctrl_halt = 1 and IPCore_Enable = 1; verify both. */
	if (!adrc_is_halted(a) || !(adrc_rd(a, ADRC_IPCORE_ENABLE) & 1)) {
		dev_err(a->dev, "core did not come out of soft reset halted\n");
		ret = -EIO;
	}
	mutex_unlock(&a->lock);

	return ret ? ret : count;
}
static DEVICE_ATTR_WO(soft_reset);

/* ------------------------------------------------------------------------ */
/* sysfs: scalar configuration (raw values)                                  */
/* ------------------------------------------------------------------------ */

static ssize_t adrc_s32_show(struct device *dev, u32 off, char *buf)
{
	struct adrc_dev *a = dev_get_drvdata(dev);

	return sysfs_emit(buf, "%d\n", (s32)adrc_rd(a, off));
}

static ssize_t adrc_s32_store(struct device *dev, u32 off,
			      const char *buf, size_t count)
{
	struct adrc_dev *a = dev_get_drvdata(dev);
	s32 v;
	int ret;

	ret = kstrtos32(buf, 0, &v);
	if (ret)
		return ret;
	mutex_lock(&a->lock);
	adrc_wr(a, off, (u32)v);
	mutex_unlock(&a->lock);
	return count;
}

static ssize_t adrc_u16_show(struct device *dev, u32 off, char *buf)
{
	struct adrc_dev *a = dev_get_drvdata(dev);

	return sysfs_emit(buf, "%u\n", adrc_rd(a, off) & 0xFFFF);
}

static ssize_t adrc_u16_store(struct device *dev, u32 off,
			      const char *buf, size_t count)
{
	struct adrc_dev *a = dev_get_drvdata(dev);
	u16 v;
	int ret;

	ret = kstrtou16(buf, 0, &v);
	if (ret)
		return ret;
	mutex_lock(&a->lock);
	adrc_wr(a, off, v);
	mutex_unlock(&a->lock);
	return count;
}

#define ADRC_RAW_ATTR(_name, _type, _off)				\
static ssize_t _name##_show(struct device *dev,				\
			    struct device_attribute *attr, char *buf)	\
{									\
	return adrc_##_type##_show(dev, _off, buf);			\
}									\
static ssize_t _name##_store(struct device *dev,			\
			     struct device_attribute *attr,		\
			     const char *buf, size_t count)		\
{									\
	return adrc_##_type##_store(dev, _off, buf, count);		\
}									\
static DEVICE_ATTR_RW(_name)

ADRC_RAW_ATTR(position_target, s32, ADRC_POSITION_TARGET);	/* En16 rad */
ADRC_RAW_ATTR(id_ref, s32, ADRC_ID_REF);			/* En20 A */
ADRC_RAW_ATTR(adc_offset_a, u16, ADRC_ADC_A_OFFSET);
ADRC_RAW_ATTR(adc_offset_b, u16, ADRC_ADC_B_OFFSET);

/*
 * preset: write a count value. The driver loads preset_val and pulses
 * preset_en (a level input, so it must go back to 0). Allowed only while
 * halted, because it steps the measured position under the position loop.
 */
static ssize_t preset_show(struct device *dev,
			   struct device_attribute *attr, char *buf)
{
	return adrc_s32_show(dev, ADRC_PRESET_VAL, buf);
}

static ssize_t preset_store(struct device *dev, struct device_attribute *attr,
			    const char *buf, size_t count)
{
	struct adrc_dev *a = dev_get_drvdata(dev);
	s32 v;
	int ret;

	ret = kstrtos32(buf, 0, &v);
	if (ret)
		return ret;

	mutex_lock(&a->lock);
	if (!adrc_is_halted(a)) {
		ret = -EBUSY;
	} else {
		adrc_wr(a, ADRC_PRESET_VAL, (u32)v);
		adrc_wr(a, ADRC_PRESET_EN, 1);
		(void)adrc_rd(a, ADRC_PRESET_EN);
		adrc_wr(a, ADRC_PRESET_EN, 0);
	}
	mutex_unlock(&a->lock);

	return ret ? ret : count;
}
static DEVICE_ATTR_RW(preset);

/*
 * elec_zero: write 1 to zero the electrical-angle counter (pulse). Allowed
 * while running, because rotor alignment needs current injected through the
 * closed current loop.
 */
static ssize_t elec_zero_store(struct device *dev,
			       struct device_attribute *attr,
			       const char *buf, size_t count)
{
	struct adrc_dev *a = dev_get_drvdata(dev);
	bool doit;
	int ret;

	ret = kstrtobool(buf, &doit);
	if (ret)
		return ret;
	if (!doit)
		return count;

	mutex_lock(&a->lock);
	adrc_wr(a, ADRC_ELEC_ZERO, 1);
	(void)adrc_rd(a, ADRC_ELEC_ZERO);
	adrc_wr(a, ADRC_ELEC_ZERO, 0);
	mutex_unlock(&a->lock);

	return count;
}
static DEVICE_ATTR_WO(elec_zero);

/* ------------------------------------------------------------------------ */
/* sysfs: gains                                                              */
/* ------------------------------------------------------------------------ */

/* gains: all 15 active raw En20 values, space separated, in index order.
 * Writing 15 values applies them together through the strobe. */
static ssize_t gains_show(struct device *dev,
			  struct device_attribute *attr, char *buf)
{
	struct adrc_dev *a = dev_get_drvdata(dev);
	s32 g[ADRC_NUM_GAINS];
	int i, len = 0;

	mutex_lock(&a->lock);
	adrc_read_gains_locked(a, g);
	mutex_unlock(&a->lock);

	for (i = 0; i < ADRC_NUM_GAINS; i++)
		len += sysfs_emit_at(buf, len, "%d%c", g[i],
				     i == ADRC_NUM_GAINS - 1 ? '\n' : ' ');
	return len;
}

static ssize_t gains_store(struct device *dev, struct device_attribute *attr,
			   const char *buf, size_t count)
{
	struct adrc_dev *a = dev_get_drvdata(dev);
	s32 g[ADRC_NUM_GAINS];
	char *copy, *cur, *tok;
	int n = 0, ret = 0;

	copy = kstrndup(buf, count, GFP_KERNEL);
	if (!copy)
		return -ENOMEM;

	cur = strim(copy);
	while ((tok = strsep(&cur, " \t\n,")) != NULL) {
		if (!*tok)
			continue;
		if (n == ADRC_NUM_GAINS) {
			ret = -EINVAL;
			break;
		}
		ret = kstrtos32(tok, 0, &g[n++]);
		if (ret)
			break;
	}
	kfree(copy);
	if (ret)
		return ret;
	if (n != ADRC_NUM_GAINS)
		return -EINVAL;

	mutex_lock(&a->lock);
	ret = adrc_load_gains_locked(a, g);
	mutex_unlock(&a->lock);

	return ret ? ret : count;
}
static DEVICE_ATTR_RW(gains);

/* gain_<name>: a single gain. A write re-stages the whole active set with one
 * element changed, then strobes, so any stale staging content is discarded. */
static ssize_t gain_one_show(struct device *dev,
			     struct device_attribute *attr, char *buf)
{
	struct dev_ext_attribute *ea = container_of(attr, struct dev_ext_attribute, attr);
	struct adrc_dev *a = dev_get_drvdata(dev);
	unsigned int idx = (uintptr_t)ea->var;

	return sysfs_emit(buf, "%d\n", (s32)adrc_rd(a, ADRC_GAIN(idx)));
}

static ssize_t gain_one_store(struct device *dev,
			      struct device_attribute *attr,
			      const char *buf, size_t count)
{
	struct dev_ext_attribute *ea = container_of(attr, struct dev_ext_attribute, attr);
	struct adrc_dev *a = dev_get_drvdata(dev);
	unsigned int idx = (uintptr_t)ea->var;
	s32 g[ADRC_NUM_GAINS];
	s32 v;
	int ret;

	ret = kstrtos32(buf, 0, &v);
	if (ret)
		return ret;

	mutex_lock(&a->lock);
	adrc_read_gains_locked(a, g);
	g[idx] = v;
	ret = adrc_load_gains_locked(a, g);
	mutex_unlock(&a->lock);

	return ret ? ret : count;
}

#define ADRC_GAIN_ATTR(_name, _idx)					\
static struct dev_ext_attribute dev_attr_gain_##_name = {		\
	__ATTR(gain_##_name, 0644, gain_one_show, gain_one_store),	\
	(void *)(uintptr_t)(_idx)					\
}

ADRC_GAIN_ATTR(kpth, ADRC_G_KPTH);
ADRC_GAIN_ATTR(k1_s_bs, ADRC_G_K1_S_BS);
ADRC_GAIN_ATTR(beta_s_1, ADRC_G_BETA_S_1);
ADRC_GAIN_ATTR(beta_s_2, ADRC_G_BETA_S_2);
ADRC_GAIN_ATTR(gam_s_1, ADRC_G_GAM_S_1);
ADRC_GAIN_ATTR(gam_s_2, ADRC_G_GAM_S_2);
ADRC_GAIN_ATTR(alpha_s_1, ADRC_G_ALPHA_S_1);
ADRC_GAIN_ATTR(alpha_s_2, ADRC_G_ALPHA_S_2);
ADRC_GAIN_ATTR(k1_iqd_biq, ADRC_G_K1_IQD_BIQ);
ADRC_GAIN_ATTR(beta_iqd_1, ADRC_G_BETA_IQD_1);
ADRC_GAIN_ATTR(beta_iqd_2, ADRC_G_BETA_IQD_2);
ADRC_GAIN_ATTR(gam_iqd_1, ADRC_G_GAM_IQD_1);
ADRC_GAIN_ATTR(gam_iqd_2, ADRC_G_GAM_IQD_2);
ADRC_GAIN_ATTR(alpha_iqd_1, ADRC_G_ALPHA_IQD_1);
ADRC_GAIN_ATTR(alpha_iqd_2, ADRC_G_ALPHA_IQD_2);

/* ------------------------------------------------------------------------ */
/* sysfs: telemetry                                                          */
/* ------------------------------------------------------------------------ */

/* telemetry: one coherent snapshot per read, "name value" per line. status is
 * printed in hex. The other values are raw signed integers (see adrc_regs.h
 * for the scaling of each one). */
static ssize_t telemetry_show(struct device *dev,
			      struct device_attribute *attr, char *buf)
{
	struct adrc_dev *a = dev_get_drvdata(dev);
	u32 t[ADRC_NUM_TELEM];
	int i, len;

	mutex_lock(&a->lock);
	adrc_snapshot_locked(a, t);
	mutex_unlock(&a->lock);

	len = sysfs_emit(buf, "%s 0x%08x\n", adrc_telem_names[0], t[0]);
	for (i = 1; i < ADRC_NUM_TELEM; i++)
		len += sysfs_emit_at(buf, len, "%s %d\n",
				     adrc_telem_names[i], (s32)t[i]);
	return len;
}
static DEVICE_ATTR_RO(telemetry);

/* status: decoded status word from a fresh snapshot. */
static ssize_t status_show(struct device *dev,
			   struct device_attribute *attr, char *buf)
{
	struct adrc_dev *a = dev_get_drvdata(dev);
	u32 s;

	mutex_lock(&a->lock);
	adrc_strobe(a, ADRC_TELEM_STROBE);
	s = adrc_rd(a, ADRC_TELEM(ADRC_T_STATUS));
	mutex_unlock(&a->lock);

	return sysfs_emit(buf,
			  "halted %u\nposition_saturated %u\niq_ref_saturated %u\n"
			  "vd_saturated %u\nvq_saturated %u\n",
			  !!(s & ADRC_STATUS_HALTED),
			  !!(s & ADRC_STATUS_POS_SAT),
			  !!(s & ADRC_STATUS_IQ_REF_SAT),
			  !!(s & ADRC_STATUS_VD_SAT),
			  !!(s & ADRC_STATUS_VQ_SAT));
}
static DEVICE_ATTR_RO(status);

static struct attribute *adrc_attrs[] = {
	&dev_attr_timestamp.attr,
	&dev_attr_ipcore_enable.attr,
	&dev_attr_halt.attr,
	&dev_attr_soft_reset.attr,
	&dev_attr_position_target.attr,
	&dev_attr_id_ref.attr,
	&dev_attr_adc_offset_a.attr,
	&dev_attr_adc_offset_b.attr,
	&dev_attr_preset.attr,
	&dev_attr_elec_zero.attr,
	&dev_attr_gains.attr,
	&dev_attr_gain_kpth.attr.attr,
	&dev_attr_gain_k1_s_bs.attr.attr,
	&dev_attr_gain_beta_s_1.attr.attr,
	&dev_attr_gain_beta_s_2.attr.attr,
	&dev_attr_gain_gam_s_1.attr.attr,
	&dev_attr_gain_gam_s_2.attr.attr,
	&dev_attr_gain_alpha_s_1.attr.attr,
	&dev_attr_gain_alpha_s_2.attr.attr,
	&dev_attr_gain_k1_iqd_biq.attr.attr,
	&dev_attr_gain_beta_iqd_1.attr.attr,
	&dev_attr_gain_beta_iqd_2.attr.attr,
	&dev_attr_gain_gam_iqd_1.attr.attr,
	&dev_attr_gain_gam_iqd_2.attr.attr,
	&dev_attr_gain_alpha_iqd_1.attr.attr,
	&dev_attr_gain_alpha_iqd_2.attr.attr,
	&dev_attr_telemetry.attr,
	&dev_attr_status.attr,
	NULL
};
ATTRIBUTE_GROUPS(adrc);

/* ------------------------------------------------------------------------ */
/* platform driver                                                           */
/* ------------------------------------------------------------------------ */

static int adrc_probe(struct platform_device *pdev)
{
	struct device *dev = &pdev->dev;
	struct adrc_dev *a;
	u32 ts;

	a = devm_kzalloc(dev, sizeof(*a), GFP_KERNEL);
	if (!a)
		return -ENOMEM;
	a->dev = dev;
	mutex_init(&a->lock);

	a->base = devm_platform_ioremap_resource(pdev, 0);
	if (IS_ERR(a->base))
		return dev_err_probe(dev, PTR_ERR(a->base),
				     "failed to map registers\n");

	/* Optional gate-driver enable; held low (bridge off) from here on. */
	a->enable_gpio = devm_gpiod_get_optional(dev, "enable", GPIOD_OUT_LOW);
	if (IS_ERR(a->enable_gpio))
		return dev_err_probe(dev, PTR_ERR(a->enable_gpio),
				     "failed to get enable GPIO\n");

	ts = adrc_rd(a, ADRC_IPCORE_TIMESTAMP);
	if (expected_timestamp && ts != expected_timestamp)
		return dev_err_probe(dev, -ENODEV,
				     "IP timestamp 0x%08x != expected 0x%08x (wrong bitstream?)\n",
				     ts, expected_timestamp);

	/*
	 * Force a safe state no matter what ran before: halt first, then make
	 * sure the core is not frozen, so the safety gate actually drives the
	 * pins low.
	 */
	adrc_wr(a, ADRC_CTRL_HALT, 1);
	adrc_wr(a, ADRC_IPCORE_ENABLE, 1);
	if (!adrc_is_halted(a))
		return dev_err_probe(dev, -EIO, "ctrl_halt did not read back as 1\n");

	platform_set_drvdata(pdev, a);

	dev_info(dev, "ADRCStepperMotor_ip build 0x%08x, halted%s\n", ts,
		 a->enable_gpio ? ", gate-driver enable GPIO present" :
				  ", no enable GPIO");
	return 0;
}

static void adrc_remove(struct platform_device *pdev)
{
	struct adrc_dev *a = platform_get_drvdata(pdev);

	mutex_lock(&a->lock);
	adrc_halt_locked(a);
	mutex_unlock(&a->lock);
	dev_info(&pdev->dev, "halted and removed\n");
}

static void adrc_shutdown(struct platform_device *pdev)
{
	struct adrc_dev *a = platform_get_drvdata(pdev);

	if (!a)
		return;
	mutex_lock(&a->lock);
	adrc_halt_locked(a);
	mutex_unlock(&a->lock);
}

static const struct of_device_id adrc_of_match[] = {
	/* Expected DTG-generated string for VLNV SE3ResearchLab:ip:ADRCStepperMotor_ip:1.1.
	 * Verify against the generated pl.dtsi and edit if it differs. */
	{ .compatible = "xlnx,ADRCStepperMotor-ip-1.1" },
	/* Project-owned string for hand-written overlays. */
	{ .compatible = "se3,adrc-stepper-1.1" },
	{ /* sentinel */ }
};
MODULE_DEVICE_TABLE(of, adrc_of_match);

static struct platform_driver adrc_driver = {
	.driver = {
		.name		= "adrccontroller",
		.of_match_table	= adrc_of_match,
		.dev_groups	= adrc_groups,
	},
	.probe		= adrc_probe,
#if LINUX_VERSION_CODE >= KERNEL_VERSION(6, 11, 0)
	.remove		= adrc_remove,
#else
	.remove_new	= adrc_remove,
#endif
	.shutdown	= adrc_shutdown,
};
module_platform_driver(adrc_driver);

MODULE_LICENSE("GPL");
MODULE_AUTHOR("SE3 Research Lab, Montana State University");
MODULE_DESCRIPTION("ADRCStepperMotor_ip v1.1 FOC/ADRC stepper controller driver for KR260 PL");
