// SPDX-License-Identifier: GPL-2.0
/*
 * Copyright (C) 2025 by Aurelien Jarno
 */

#include <linux/bits.h>
#include <linux/platform_device.h>
#include <linux/regmap.h>
#include <linux/i2c.h>
#include <linux/preempt.h>
#include <linux/reboot.h>

/* Power Control Register 2 */
#define PWR_CTRL2		0x7e
#define PWR_CTRL2_SHUTDOWN	BIT(2)	/* Shutdown request */
#define PWR_CTRL2_RST		BIT(1)	/* Reset request */

static int spacemit_p1_set_pwr_ctrl2(struct sys_off_data *data, u8 bit)
{
	struct i2c_client *client = to_i2c_client(data->dev->parent);
	struct i2c_adapter *adap = client->adapter;
	u8 reg = PWR_CTRL2;
	u8 val = 0;
	struct i2c_msg msgs[2] = {
		{ .addr = client->addr, .flags = 0, .len = 1, .buf = &reg },
		{ .addr = client->addr, .flags = I2C_M_RD, .len = 1, .buf = &val },
	};
	u8 buf[2];
	struct i2c_msg wr_msg = {
		.addr = client->addr, .flags = 0, .len = 2, .buf = buf,
	};
	int ret;

	/*
	 * Restart/poweroff handlers run under RCU/atomic context; use
	 * xfer_atomic (PIO) directly instead of sleeping regmap_set_bits().
	 */
	preempt_disable();
	if (adap->algo->xfer_atomic) {
		ret = adap->algo->xfer_atomic(adap, msgs, 2);
		if (ret == 2) {
			buf[0] = PWR_CTRL2;
			buf[1] = val | bit;
			ret = adap->algo->xfer_atomic(adap, &wr_msg, 1);
		}
	} else {
		ret = -EOPNOTSUPP;
	}
	preempt_enable();

	return ret < 0 ? ret : 0;
}

static int spacemit_p1_pwroff_handler(struct sys_off_data *data)
{
	int ret;

	/* Put the PMIC into shutdown state */
	ret = spacemit_p1_set_pwr_ctrl2(data, PWR_CTRL2_SHUTDOWN);
	if (ret) {
		dev_err(data->dev, "shutdown failed: %d\n", ret);
		return notifier_from_errno(ret);
	}

	return NOTIFY_DONE;
}

static int spacemit_p1_restart_handler(struct sys_off_data *data)
{
	int ret;

	/* Put the PMIC into reset state */
	ret = spacemit_p1_set_pwr_ctrl2(data, PWR_CTRL2_RST);
	if (ret) {
		dev_err(data->dev, "restart failed: %d\n", ret);
		return notifier_from_errno(ret);
	}

	return NOTIFY_DONE;
}

static int spacemit_p1_reboot_probe(struct platform_device *pdev)
{
	struct device *dev = &pdev->dev;
	struct regmap *regmap;
	int ret;

	regmap = dev_get_regmap(dev->parent, NULL);
	if (!regmap)
		return -ENODEV;

	ret = devm_register_power_off_handler(dev, &spacemit_p1_pwroff_handler,
					      regmap);
	if (ret)
		return dev_err_probe(dev, ret,
				     "Failed to register power off handler\n");

	ret = devm_register_restart_handler(dev, spacemit_p1_restart_handler,
					    regmap);
	if (ret)
		return dev_err_probe(dev, ret,
				     "Failed to register restart handler\n");

	return 0;
}

static const struct platform_device_id spacemit_p1_reboot_id_table[] = {
	{ .name = "spacemit-p1-reboot" },
	{ /* sentinel */ }
};
MODULE_DEVICE_TABLE(platform, spacemit_p1_reboot_id_table);

static struct platform_driver spacemit_p1_reboot_driver = {
	.driver = {
		.name = "spacemit-p1-reboot",
	},
	.probe = spacemit_p1_reboot_probe,
	.id_table = spacemit_p1_reboot_id_table,
};
module_platform_driver(spacemit_p1_reboot_driver);

MODULE_DESCRIPTION("SpacemiT P1 reboot/poweroff driver");
MODULE_LICENSE("GPL");
