// SPDX-License-Identifier: GPL-2.0-only
/*
 * Copyright (C) 2021 Arm Technology (China) Co., Ltd.
 * Ported to SpacemiT K3.
 */

#ifndef _MVX_HWREG_V52_V76_H_
#define _MVX_HWREG_V52_V76_H_

/****************************************************************************
 * Includes
 ****************************************************************************/

#include "mvx_hwreg.h"
#include "mvx_if.h"

/****************************************************************************
 * Exported functions
 ****************************************************************************/

void mvx_hwreg_get_formats_v52_v76(enum mvx_direction direction, uint64_t *formats);

#endif /* _MVX_HWREG_V52_V76_H_ */
