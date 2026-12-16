// SPDX-License-Identifier: GPL-2.0-only
/*
 * Copyright (C) 2021 Arm Technology (China) Co., Ltd.
 * Ported to SpacemiT K3.
 */

#include <linux/module.h>
#include <linux/platform_device.h>
#include <linux/printk.h>
#include "mvx_if.h"
#include "mvx_dev.h"
#include "mvx_log_group.h"

MODULE_LICENSE("GPL");
MODULE_AUTHOR("ARMChina");
MODULE_DESCRIPTION("Arm China Linlon V5 VPU driver");

static int __init mvx_init(void)
{
	int ret;

	ret = mvx_log_group_init("amvx");
	if (ret != 0) {
		pr_err("Failed to create MVx driver logging.\n");
		return ret;
	}

	ret = mvx_dev_init();
	if (ret != 0) {
		pr_err("Failed to register MVx dev driver.\n");
		mvx_log_group_deinit();
		return ret;
	}

	return 0;
}

static void __exit mvx_exit(void)
{
	mvx_dev_exit();
	mvx_log_group_deinit();
}

module_init(mvx_init);
module_exit(mvx_exit);
