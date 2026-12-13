/* SPDX-License-Identifier: GPL-2.0-only OR MIT */
/* Copyright 2026 Alex M. Lowe <alex.lowe@canonical.com> */

#ifndef __PVR_DEVFREQ_H__
#define __PVR_DEVFREQ_H__

struct pvr_device;
struct pvr_devfreq;

int pvr_devfreq_init(struct pvr_device *pvr_dev);

void pvr_devfreq_resume(struct pvr_device *pvr_dev);
void pvr_devfreq_suspend(struct pvr_device *pvr_dev);

void pvr_devfreq_record_busy(struct pvr_device *pvr_dev);
void pvr_devfreq_record_idle(struct pvr_device *pvr_dev);

#endif /* __PVR_DEVFREQ_H__ */
