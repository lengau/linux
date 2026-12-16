// SPDX-License-Identifier: GPL-2.0-only
/*
 * Copyright (C) 2021 Arm Technology (China) Co., Ltd.
 * Ported to SpacemiT K3.
 */

#ifndef _MVX_V4L2_FOPS_H_
#define _MVX_V4L2_FOPS_H_

/*
 * Callbacks for struct v4l2_file_operations.
 *
 * Prototypes declared bellow represent callbacks required by v4l2 framework.
 * They are needed to implement certain syscalls.
 */

/**
 * mvx_v4l2_open() - Callback needed to implement the open() syscall.
 */
int mvx_v4l2_open(struct file *file);

/**
 * mvx_v4l2_release() - Callback needed to implement the release() syscall.
 */
int mvx_v4l2_release(struct file *file);

/**
 * mvx_v4l2_poll() - Callback needed to implement the poll() syscall.
 */
unsigned int mvx_v4l2_poll(struct file *file, struct poll_table_struct *wait);

/**
 * mvx_v4l2_mmap() - Callback needed to implement the mmap() syscall.
 */
int mvx_v4l2_mmap(struct file *file, struct vm_area_struct *vma);

#endif /* _MVX_V4L2_FOPS_H_ */
