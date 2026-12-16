// SPDX-License-Identifier: GPL-2.0-only
/*
 * Copyright (C) 2021 Arm Technology (China) Co., Ltd.
 * Ported to SpacemiT K3.
 */

#ifndef _MVX_PM_RUNTIME_H_
#define _MVX_PM_RUNTIME_H_

/****************************************************************************
 * Types
 ****************************************************************************/

struct device;

/****************************************************************************
 * Exported functions
 ****************************************************************************/

/**
 * mvx_pm_runtime_get_sync() - The same function as pm_runtime_get_sync(), but
 *			       with the addon that it prints a log line when
 *			       error happens.
 * @dev:	Pointer to device.
 *
 * Return: 0 on success, 1 if already 'active', else error code.
 */
int mvx_pm_runtime_get_sync(struct device *dev);

/**
 * mvx_pm_runtime_put_sync() - The same function as pm_runtime_put_sync(), but
 *			       with the addon that it prints a log line when
 *			       error happens.
 *			       It will not return error if CONFIG_PM is
 *			       undefined.
 * @dev:	Pointer to device.
 *
 * Return: 0 on success, 1 if already 'suspended', else error code.
 */
int mvx_pm_runtime_put_sync(struct device *dev);

#endif /* _MVX_PM_RUNTIME_H_ */
