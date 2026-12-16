// SPDX-License-Identifier: GPL-2.0-only
/*
 * Copyright (C) 2021 Arm Technology (China) Co., Ltd.
 * Ported to SpacemiT K3.
 */

#include <linux/pm_runtime.h>
#include <linux/clk.h>
#include <linux/delay.h>
#include "mvx_log_group.h"
#include "mvx_dev.h"
#include "mvx_pm_runtime.h"

int mvx_pm_runtime_get_sync(struct device *dev)
{
#ifdef CONFIG_PM
	int ret;
	struct mvx_dev_ctx *ctx;
	ctx = dev_get_drvdata(dev);

	mutex_lock(&ctx->pm_mutex);
	ret = pm_runtime_get_sync(dev);
	if (ret < 0)
		MVX_LOG_PRINT(&mvx_log_dev, MVX_LOG_WARNING, "PM runtime get sync failed! ret=%d", ret);

	mutex_unlock(&ctx->pm_mutex);
	return ret;
#else  /* !CONFIG_PM  */
	return 1;
#endif /* CONFIG_PM */
}

int mvx_pm_runtime_put_sync(struct device *dev)
{
#ifdef CONFIG_PM
	int ret;
	int retry_count = 10;
	struct mvx_dev_ctx *ctx;
	ctx = dev_get_drvdata(dev);

	mutex_lock(&ctx->pm_mutex);
	ret = pm_runtime_put_sync(dev);
	if (ret < 0) {
		MVX_LOG_PRINT(&mvx_log_dev, MVX_LOG_WARNING, "PM runtime put sync failed! ret=%d", ret);
		while (ret == -EAGAIN && retry_count > 0) {
			msleep(20);
			pm_runtime_get_noresume(dev);
			ret = pm_runtime_put_sync(dev);
			MVX_LOG_PRINT(
				&mvx_log_dev, MVX_LOG_WARNING,
				"PM runtime put sync return EAGAIN. try to put sync again. ret=%d, retry_count=%d", ret,
				retry_count);
			retry_count--;
		}
	}

	mutex_unlock(&ctx->pm_mutex);
	return ret;
#else  /* !CONFIG_PM  */
	return 0;
#endif /* CONFIG_PM */
}
