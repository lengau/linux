// SPDX-License-Identifier: GPL-2.0-only
/*
 * Copyright (C) 2021 Arm Technology (China) Co., Ltd.
 * Ported to SpacemiT K3.
 */

/****************************************************************************
 * Includes
 ****************************************************************************/

#include <linux/io.h>
#include "mvx_bitops.h"
#include "mvx_hwreg_v52_v76.h"

/****************************************************************************
 * Exported functions
 ****************************************************************************/

void mvx_hwreg_get_formats_v52_v76(enum mvx_direction direction, uint64_t *formats)
{
	if (direction == MVX_DIR_INPUT) {
		mvx_set_bit(MVX_FORMAT_AVS, formats);
		mvx_set_bit(MVX_FORMAT_AVS2, formats);
		mvx_set_bit(MVX_FORMAT_H263, formats);
		mvx_set_bit(MVX_FORMAT_H264, formats);
		mvx_set_bit(MVX_FORMAT_HEVC, formats);
		mvx_set_bit(MVX_FORMAT_JPEG, formats);
		mvx_set_bit(MVX_FORMAT_MPEG2, formats);
		mvx_set_bit(MVX_FORMAT_MPEG4, formats);
		mvx_set_bit(MVX_FORMAT_RV, formats);
		mvx_set_bit(MVX_FORMAT_VC1, formats);
		mvx_set_bit(MVX_FORMAT_VP8, formats);
		mvx_set_bit(MVX_FORMAT_VP9, formats);
		mvx_set_bit(MVX_FORMAT_YUV420_AFBC_8, formats);
		mvx_set_bit(MVX_FORMAT_YUV420_AFBC_10, formats);
		mvx_set_bit(MVX_FORMAT_YUV422_AFBC_8, formats);
		mvx_set_bit(MVX_FORMAT_YUV422_AFBC_10, formats);
		mvx_set_bit(MVX_FORMAT_YUV420_I420, formats);
		mvx_set_bit(MVX_FORMAT_YUV420_NV12, formats);
		mvx_set_bit(MVX_FORMAT_YUV420_NV21, formats);
		mvx_set_bit(MVX_FORMAT_YUV420_P010, formats);
		mvx_set_bit(MVX_FORMAT_YUV420_Y0L2, formats);
		mvx_set_bit(MVX_FORMAT_YUV420_AQB1, formats);
		mvx_set_bit(MVX_FORMAT_YUV422_YUY2, formats);
		mvx_set_bit(MVX_FORMAT_YUV422_UYVY, formats);
		mvx_set_bit(MVX_FORMAT_YUV422_Y210, formats);
		mvx_set_bit(MVX_FORMAT_RGBA_8888, formats);
		mvx_set_bit(MVX_FORMAT_BGRA_8888, formats);
		mvx_set_bit(MVX_FORMAT_ARGB_8888, formats);
		mvx_set_bit(MVX_FORMAT_ABGR_8888, formats);
	} else {
		mvx_set_bit(MVX_FORMAT_H264, formats);
		mvx_set_bit(MVX_FORMAT_HEVC, formats);
		mvx_set_bit(MVX_FORMAT_JPEG, formats);
		mvx_set_bit(MVX_FORMAT_VP8, formats);
		mvx_set_bit(MVX_FORMAT_VP9, formats);
		mvx_set_bit(MVX_FORMAT_YUV420_AFBC_8, formats);
		mvx_set_bit(MVX_FORMAT_YUV420_AFBC_10, formats);
		mvx_set_bit(MVX_FORMAT_YUV422_AFBC_8, formats);
		mvx_set_bit(MVX_FORMAT_YUV422_AFBC_10, formats);
		mvx_set_bit(MVX_FORMAT_YUV420_I420, formats);
		mvx_set_bit(MVX_FORMAT_YUV420_NV12, formats);
		mvx_set_bit(MVX_FORMAT_YUV420_NV21, formats);
		mvx_set_bit(MVX_FORMAT_YUV420_P010, formats);
		mvx_set_bit(MVX_FORMAT_YUV420_Y0L2, formats);
		mvx_set_bit(MVX_FORMAT_YUV420_AQB1, formats);
		mvx_set_bit(MVX_FORMAT_YUV422_YUY2, formats);
		mvx_set_bit(MVX_FORMAT_YUV422_UYVY, formats);
		mvx_set_bit(MVX_FORMAT_YUV422_Y210, formats);
	}
}
