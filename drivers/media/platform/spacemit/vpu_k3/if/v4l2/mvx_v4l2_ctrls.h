// SPDX-License-Identifier: GPL-2.0-only
/*
 * Copyright (C) 2021 Arm Technology (China) Co., Ltd.
 * Ported to SpacemiT K3.
 */

#ifndef _MVX_V4L2_CTRLS_H_
#define _MVX_V4L2_CTRLS_H_

/****************************************************************************
 * Includes
 ****************************************************************************/

#include <media/v4l2-ctrls.h>

/****************************************************************************
 * Exported functions
 ****************************************************************************/

/**
 * mvx_v4l2_ctrls_init() - Initialize V4L2 control handler.
 * @hnd:	V4L2 control handler.
 *
 * This function initializes V4L2 controls for handler @hnd.
 * Controls set to their default values.
 *
 * Return: 0 on success, error code otherwise.
 */
int mvx_v4l2_ctrls_init(struct v4l2_ctrl_handler *hnd);

/**
 * mvx_v4l2_ctrls_done() - Destroy V4L2 control handler.
 * @hnd:	V4L2 control handler.
 *
 * This function destroys V4L2 control handler.
 */
void mvx_v4l2_ctrls_done(struct v4l2_ctrl_handler *hnd);

#endif /* _MVX_V4L2_CTRLS_H_ */
