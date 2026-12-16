// SPDX-License-Identifier: GPL-2.0-only
/*
 * Copyright (C) 2021 Arm Technology (China) Co., Ltd.
 * Ported to SpacemiT K3.
 */

#ifndef _MVX_EXT_H_
#define _MVX_EXT_H_

/****************************************************************************
 * Includes
 ****************************************************************************/

#include <linux/mutex.h>
#include <media/v4l2-dev.h>
#include <media/v4l2-device.h>

/****************************************************************************
 * Types
 ****************************************************************************/

struct device;
struct mvx_csched;
struct mvx_fw_cache;

struct mvx_ext_if {
	struct mutex lock;
	struct device *dev;
	struct mvx_fw_cache *cache;
	struct mvx_client_ops *client_ops;
	struct video_device vdev;
	struct v4l2_device v4l2_dev;
	struct dentry *dsessions;
};

/****************************************************************************
 * Exported functions
 ****************************************************************************/

/**
 * mvx_ext_if_construct() - Construct the external interface object.
 * @ext:	Pointer to interface object.
 * @dev:	Pointer to device struct.
 * @cache:	Pointer to firmware cache.
 * @client_ops:	Pointer to client client_ops.
 * @parent:	Parent debugfs directory entry.
 *
 * Return: 0 on success, else error code.
 */
int mvx_ext_if_construct(struct mvx_ext_if *ext, struct device *dev, struct mvx_fw_cache *cache,
			 struct mvx_client_ops *client_ops, struct dentry *parent);

/**
 * mvx_ext_if_destruct() - Destroy external interface instance.
 * @ext:   Pointer to interface object.
 */
void mvx_ext_if_destruct(struct mvx_ext_if *ext);

#endif /* _MVX_EXT_H_ */
