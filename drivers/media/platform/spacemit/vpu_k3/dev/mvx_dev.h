// SPDX-License-Identifier: GPL-2.0-only
/*
 * Copyright (C) 2021 Arm Technology (China) Co., Ltd.
 * Ported to SpacemiT K3.
 */

#ifndef _MVX_DEV_H_
#define _MVX_DEV_H_

#include <linux/reset.h>
#include "mvx_hwreg.h"
#include "mvx_scheduler.h"

/**
 * struct mvx_dev_ctx - Private context for the MVx dev device.
 */
struct mvx_dev_ctx {
	struct device *dev;
	struct mvx_if_ops *if_ops;
	struct mvx_client_ops client_ops;
	struct mvx_hwreg hwreg;
	struct mvx_sched scheduler;
	unsigned int irq;
	struct workqueue_struct *work_queue;
	struct work_struct work;
	unsigned long irqve;
	struct dentry *dentry;
	struct clk *clock;
	struct mutex pm_mutex;
	uint32_t fuses;
	uint32_t ncores;
	enum mvx_hw_id hw_id;
	uint32_t hw_revision;
	uint32_t hw_patch;
	struct reset_control *rst;
	struct regmap *apmu;
	bool backto_active;
};

/****************************************************************************
 * Exported functions
 ****************************************************************************/

/**
 * mvx_dev_init() - Initialize the dev device.
 */
int mvx_dev_init(void);

/**
 * mvx_dev_exit() - Remove and exit the dev device.
 */
void mvx_dev_exit(void);

#endif /* _MVX_DEV_H_ */
