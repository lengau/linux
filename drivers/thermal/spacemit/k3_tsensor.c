// SPDX-License-Identifier: GPL-2.0-only
/*
 * Thermal sensor driver for SpacemiT K3 SoC
 *
 * Copyright (C) 2026 Jiayu Du <duge1256@gmail.com>
 */
#include <linux/bitfield.h>
#include <linux/clk.h>
#include <linux/delay.h>
#include <linux/err.h>
#include <linux/io.h>
#include <linux/limits.h>
#include <linux/module.h>
#include <linux/mutex.h>
#include <linux/nvmem-consumer.h>
#include <linux/of.h>
#include <linux/platform_device.h>
#include <linux/reset.h>
#include <linux/slab.h>
#include <linux/thermal.h>

#include "../thermal_hwmon.h"

#define K3_TSENSOR_CFG_REG		0x00
#define K3_TSENSOR_CFG_ENABLE		BIT(0)
#define K3_TSENSOR_CFG_DIV		GENMASK(3, 2)
#define K3_TSENSOR_CFG_DIV_4		0
#define K3_TSENSOR_CFG_VREF		GENMASK(14, 7)

#define K3_TSENSOR_SELECT_REG		0x04
#define K3_TSENSOR_INT_EN_REG		0x08
#define K3_TSENSOR_INT_CLR_REG		0x10
#define K3_TSENSOR_INT_MASK_ALL		GENMASK(31, 0)

#define K3_TSENSOR_DATA_REG		0x18
#define K3_TSENSOR_DATA_MASK		GENMASK(11, 0)

#define MAX_SENSOR_NUMBER		8
#define K3_TSENSOR_UNUSED_CHANNEL	1
#define K3_TSENSOR_SETTLE_MIN_US	1000
#define K3_TSENSOR_SETTLE_MAX_US	2000
#define TEMPERATURE_OFFSET_C		274
#define TEMP_RAW_PER_C			8
#define CALIB_VREF_MIN			8
#define CALIB_VREF_DEFAULT		0xd8

struct k3_tsensor_channel {
	struct k3_tsensor *ts;
	int id;
};

struct k3_tsensor {
	void __iomem *base;
	/* Protects channel selection and sample reads. */
	struct mutex lock;
	struct k3_tsensor_channel ch[MAX_SENSOR_NUMBER];
};

static int k3_tsensor_read_calibration(struct device *dev, u8 *trim)
{
	u32 val;
	int ret;

	ret = nvmem_cell_read_variable_le_u32(dev, "soc_rtemp_trim", &val);
	if (ret == -ENOENT) {
		*trim = CALIB_VREF_DEFAULT;
		dev_warn(dev, "No temperature calibration cell, using default\n");
		return 0;
	}
	if (ret)
		return ret;

	if (val < CALIB_VREF_MIN || val > U8_MAX) {
		ret = nvmem_cell_read_variable_le_u32(dev, "soc_rtemp_trim1", &val);
		if (ret == -ENOENT)
			val = CALIB_VREF_DEFAULT;
		else if (ret)
			return ret;
	}

	if (val < CALIB_VREF_MIN || val > U8_MAX) {
		dev_warn(dev, "Invalid temperature calibration (%u), using default\n", val);
		val = CALIB_VREF_DEFAULT;
	}

	*trim = val;

	return 0;
}

static void k3_tsensor_init(struct k3_tsensor *ts, u8 trim)
{
	u32 val;

	/* Disable all interrupts (write 1 to mask) */
	writel(K3_TSENSOR_INT_MASK_ALL, ts->base + K3_TSENSOR_INT_EN_REG);
	writel(K3_TSENSOR_INT_MASK_ALL, ts->base + K3_TSENSOR_INT_CLR_REG);

	val = readl(ts->base + K3_TSENSOR_CFG_REG);
	val &= ~(K3_TSENSOR_CFG_ENABLE | K3_TSENSOR_CFG_DIV | K3_TSENSOR_CFG_VREF);
	val |= FIELD_PREP(K3_TSENSOR_CFG_DIV, K3_TSENSOR_CFG_DIV_4) |
	       FIELD_PREP(K3_TSENSOR_CFG_VREF, trim);
	writel(val, ts->base + K3_TSENSOR_CFG_REG);

	val |= K3_TSENSOR_CFG_ENABLE;
	writel(val, ts->base + K3_TSENSOR_CFG_REG);
}

static int k3_tsensor_get_temp(struct thermal_zone_device *tz, int *temp)
{
	struct k3_tsensor_channel *ch = thermal_zone_device_priv(tz);
	struct k3_tsensor *ts = ch->ts;
	u32 val;

	mutex_lock(&ts->lock);
	writel(ch->id, ts->base + K3_TSENSOR_SELECT_REG);
	usleep_range(K3_TSENSOR_SETTLE_MIN_US, K3_TSENSOR_SETTLE_MAX_US);
	val = readl(ts->base + K3_TSENSOR_DATA_REG);
	mutex_unlock(&ts->lock);

	*temp = FIELD_GET(K3_TSENSOR_DATA_MASK, val);
	*temp *= 1000;
	*temp /= TEMP_RAW_PER_C;
	*temp -= TEMPERATURE_OFFSET_C * 1000;

	return 0;
}

static const struct thermal_zone_device_ops k3_tsensor_ops = {
	.get_temp = k3_tsensor_get_temp,
};

static void k3_tsensor_shutdown(struct k3_tsensor *ts)
{
	u32 val;

	/* Disable all interrupts */
	writel(K3_TSENSOR_INT_MASK_ALL, ts->base + K3_TSENSOR_INT_EN_REG);

	val = readl(ts->base + K3_TSENSOR_CFG_REG);
	val &= ~K3_TSENSOR_CFG_ENABLE;
	writel(val, ts->base + K3_TSENSOR_CFG_REG);
}

static void k3_tsensor_shutdown_action(void *data)
{
	k3_tsensor_shutdown(data);
}

static int k3_tsensor_probe(struct platform_device *pdev)
{
	struct device *dev = &pdev->dev;
	struct k3_tsensor *ts;
	struct reset_control *reset;
	struct thermal_zone_device *tzd;
	struct clk *clk;
	u8 trim;
	int i, ret;

	ts = devm_kzalloc(dev, sizeof(*ts), GFP_KERNEL);
	if (!ts)
		return -ENOMEM;

	ts->base = devm_platform_ioremap_resource(pdev, 0);
	if (IS_ERR(ts->base))
		return PTR_ERR(ts->base);

	ret = k3_tsensor_read_calibration(dev, &trim);
	if (ret)
		return dev_err_probe(dev, ret, "Failed to read calibration\n");

	ret = devm_mutex_init(dev, &ts->lock);
	if (ret)
		return ret;

	reset = devm_reset_control_get_exclusive_deasserted(dev, NULL);
	if (IS_ERR(reset))
		return dev_err_probe(dev, PTR_ERR(reset), "Failed to get/deassert reset control\n");

	clk = devm_clk_get_enabled(dev, "core");
	if (IS_ERR(clk))
		return dev_err_probe(dev, PTR_ERR(clk), "Failed to get core clock\n");

	clk = devm_clk_get_enabled(dev, "bus");
	if (IS_ERR(clk))
		return dev_err_probe(dev, PTR_ERR(clk), "Failed to get bus clock\n");

	k3_tsensor_init(ts, trim);

	/* Unregister polling zones before stopping sampling */
	ret = devm_add_action_or_reset(dev, k3_tsensor_shutdown_action, ts);
	if (ret)
		return ret;

	for (i = 0; i < MAX_SENSOR_NUMBER; ++i) {
		if (i == K3_TSENSOR_UNUSED_CHANNEL)
			continue;

		ts->ch[i].id = i;
		ts->ch[i].ts = ts;
		tzd = devm_thermal_of_zone_register(dev, i, ts->ch + i, &k3_tsensor_ops);
		if (IS_ERR(tzd)) {
			ret = PTR_ERR(tzd);
			if (ret == -ENODEV)
				continue;

			return ret;
		}

		ret = devm_thermal_add_hwmon_sysfs(dev, tzd);
		if (ret)
			dev_warn(dev, "Failed to add hwmon sysfs attributes\n");
	}

	return 0;
}

static const struct of_device_id k3_tsensor_dt_ids[] = {
	{ .compatible = "spacemit,k3-tsensor" },
	{ }
};

MODULE_DEVICE_TABLE(of, k3_tsensor_dt_ids);

static struct platform_driver k3_tsensor_driver = {
	.driver = {
		.name		= "k3_tsensor",
		.of_match_table = k3_tsensor_dt_ids,
	},
	.probe	= k3_tsensor_probe,
};
module_platform_driver(k3_tsensor_driver);

MODULE_DESCRIPTION("SpacemiT K3 Thermal Sensor Driver");
MODULE_AUTHOR("Jiayu Du <duge1256@gmail.com>");
MODULE_LICENSE("GPL");
