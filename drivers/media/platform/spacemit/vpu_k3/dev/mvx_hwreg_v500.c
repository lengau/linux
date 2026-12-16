// SPDX-License-Identifier: GPL-2.0-only
/*
 * Copyright (C) 2021 Arm Technology (China) Co., Ltd.
 * Ported to SpacemiT K3.
 */

/****************************************************************************
 * Includes
 ****************************************************************************/

#include "mvx_bitops.h"
#include "mvx_hwreg_v500.h"

/****************************************************************************
 * Exported functions
 ****************************************************************************/

void mvx_hwreg_get_formats_v500(enum mvx_direction direction, uint64_t *formats)
{
	if (direction == MVX_DIR_INPUT) {
		mvx_set_bit(MVX_FORMAT_H263, formats);
		mvx_set_bit(MVX_FORMAT_H264, formats);
		mvx_set_bit(MVX_FORMAT_MPEG2, formats);
		mvx_set_bit(MVX_FORMAT_MPEG4, formats);
		mvx_set_bit(MVX_FORMAT_RV, formats);
		mvx_set_bit(MVX_FORMAT_VC1, formats);
		mvx_set_bit(MVX_FORMAT_VP8, formats);
		mvx_set_bit(MVX_FORMAT_YUV420_I420, formats);
		mvx_set_bit(MVX_FORMAT_YUV420_NV12, formats);
	} else {
		mvx_set_bit(MVX_FORMAT_H264, formats);
		mvx_set_bit(MVX_FORMAT_HEVC, formats);
		mvx_set_bit(MVX_FORMAT_VP8, formats);
		mvx_set_bit(MVX_FORMAT_YUV420_AFBC_8, formats);
		mvx_set_bit(MVX_FORMAT_YUV422_AFBC_8, formats);
		mvx_set_bit(MVX_FORMAT_YUV420_I420, formats);
		mvx_set_bit(MVX_FORMAT_YUV420_NV12, formats);
	}
}
