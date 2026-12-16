// SPDX-License-Identifier: GPL-2.0-only
/*
 * Copyright (C) 2021 Arm Technology (China) Co., Ltd.
 * Ported to SpacemiT K3.
 */

#ifndef _MVX_LOG_GROUP_H_
#define _MVX_LOG_GROUP_H_

/****************************************************************************
 * Includes
 ****************************************************************************/

#include "mvx_log.h"

/******************************************************************************
 * Prototypes
 ******************************************************************************/

extern struct mvx_log_group mvx_log_if;
extern struct mvx_log_group mvx_log_fwif_if;
extern struct mvx_log_group mvx_log_session_if;
extern struct mvx_log_group mvx_log_dev;

/****************************************************************************
 * Exported functions
 ****************************************************************************/

/**
 * mvx_log_group_init() - Initialize log module. This function must be called
 *		       before any of the log groups is used.
 * @entry_name:		The name of the directory
 *
 * Return: 0 on success, else error code.
 */
int mvx_log_group_init(const char *entry_name);

/**
 * mvx_log_group_deinit() - Destroy log module.
 */
void mvx_log_group_deinit(void);

#endif /* _MVX_LOG_GROUP_H_ */
