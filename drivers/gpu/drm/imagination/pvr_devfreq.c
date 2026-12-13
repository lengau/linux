// SPDX-License-Identifier: GPL-2.0-only OR MIT
/* Copyright 2026 Alex M. Lowe <alex.lowe@canonical.com> */

#include <linux/clk.h>
#include <linux/devfreq.h>
#include <linux/platform_device.h>
#include <linux/pm_opp.h>

#include <drm/drm_managed.h>
#include <drm/drm_print.h>

#include "pvr_devfreq.h"
#include "pvr_device.h"

/**
 * struct pvr_devfreq - GPU frequency scaling state
 */
struct pvr_devfreq {
	/** @devfreq: devfreq device. */
	struct devfreq *devfreq;

	/** @profile: Per-device devfreq profile. */
	struct devfreq_dev_profile profile;

	/** @gov_data: simple_ondemand governor data. */
	struct devfreq_simple_ondemand_data gov_data;

	/** @busy_time: Accumulated busy time since the last polling interval. */
	ktime_t busy_time;

	/** @idle_time: Accumulated idle time since the last polling interval. */
	ktime_t idle_time;

	/** @time_last_update: Time of the last utilization update. */
	ktime_t time_last_update;

	/** @last_busy_state: True if the GPU was busy at the last update. */
	bool last_busy_state;

	/**
	 * @lock: Protects busy_time, idle_time, time_last_update and
	 * last_busy_state, which are updated from the queue-lock context
	 * and read from the devfreq polling thread.
	 */
	spinlock_t lock;
};

static void pvr_devfreq_update_utilization(struct pvr_devfreq *pdevfreq)
{
	ktime_t now, last;

	now = ktime_get();
	last = pdevfreq->time_last_update;

	if (pdevfreq->last_busy_state)
		pdevfreq->busy_time += ktime_sub(now, last);
	else
		pdevfreq->idle_time += ktime_sub(now, last);

	pdevfreq->time_last_update = now;
}

static int pvr_devfreq_target(struct device *dev, unsigned long *freq, u32 flags)
{
	/*
	 * FIXME: the firmware snapshots the core clock rate when its runtime
	 * configuration is built and uses it for internal tick calculations
	 * and timestamp correlation. Scaling the clock here does not update
	 * that snapshot, so firmware timer math keeps assuming the rate that
	 * was in effect when the FW structures were created. The proper fix
	 * is to send ROGUE_FWIF_KCCB_CMD_CORECLKSPEEDCHANGE (and update
	 * runtime_cfg->core_clock_speed) whenever the rate changes.
	 */
	struct dev_pm_opp *opp;
	int err;

	opp = devfreq_recommended_opp(dev, freq, flags);
	if (IS_ERR(opp))
		return PTR_ERR(opp);
	dev_pm_opp_put(opp);

	err = dev_pm_opp_set_rate(dev, *freq);

	return err;
}

static void pvr_devfreq_reset(struct pvr_devfreq *pdevfreq)
{
	pdevfreq->busy_time = 0;
	pdevfreq->idle_time = 0;
	pdevfreq->time_last_update = ktime_get();
}

static int pvr_devfreq_get_dev_status(struct device *dev,
				      struct devfreq_dev_status *status)
{
	struct pvr_device *pvr_dev = dev_get_drvdata(dev);
	struct pvr_devfreq *pdevfreq = pvr_dev->devfreq;
	unsigned long irqflags;

	status->current_frequency = clk_get_rate(pvr_dev->core_clk);

	spin_lock_irqsave(&pdevfreq->lock, irqflags);

	pvr_devfreq_update_utilization(pdevfreq);

	status->total_time = ktime_to_ns(ktime_add(pdevfreq->busy_time,
						   pdevfreq->idle_time));
	status->busy_time = ktime_to_ns(pdevfreq->busy_time);

	pvr_devfreq_reset(pdevfreq);

	spin_unlock_irqrestore(&pdevfreq->lock, irqflags);

	return 0;
}

static int pvr_devfreq_get_cur_freq(struct device *dev, unsigned long *freq)
{
	struct pvr_device *pvr_dev = dev_get_drvdata(dev);

	*freq = clk_get_rate(pvr_dev->core_clk);

	return 0;
}

static const struct devfreq_dev_profile pvr_devfreq_profile_template = {
	.timer = DEVFREQ_TIMER_DELAYED,
	.polling_ms = 50, /* ~3 frames at 60 Hz */
	.target = pvr_devfreq_target,
	.get_dev_status = pvr_devfreq_get_dev_status,
	.get_cur_freq = pvr_devfreq_get_cur_freq,
	/* Let the devfreq core register and unregister the thermal cooling
	 * device (with its Energy Model) alongside the devfreq device.
	 */
	.is_cooling_device = true,
};

int pvr_devfreq_init(struct pvr_device *pvr_dev)
{
	struct device *dev = pvr_dev->base.dev;
	struct pvr_devfreq *pdevfreq;
	struct dev_pm_opp *opp;
	unsigned long cur_freq;
	int ret;

	/* The K3 GPU has no dedicated regulator: it shares the SoC core rail
	 * and its power is managed through the PMU power domain. Frequency-only
	 * OPPs from the device tree are therefore sufficient.
	 */
	ret = devm_pm_opp_set_clkname(dev, "core");
	if (ret)
		return ret;

	ret = devm_pm_opp_of_add_table(dev);
	if (ret) {
		/* Boards without an "operating-points-v2" property in DT get
		 * -ENODEV here. Keep the GPU usable at its boot-assigned
		 * clock rate instead of failing the probe, like
		 * panfrost_devfreq_init() does.
		 */
		if (ret == -ENODEV)
			return 0;

		drm_err(&pvr_dev->base,
			"Couldn't add OPP table: %d\n", ret);
		return ret;
	}

	pdevfreq = drmm_kzalloc(&pvr_dev->base, sizeof(*pdevfreq), GFP_KERNEL);
	if (!pdevfreq)
		return -ENOMEM;

	pvr_dev->devfreq = pdevfreq;

	spin_lock_init(&pdevfreq->lock);

	pvr_devfreq_reset(pdevfreq);

	cur_freq = clk_get_rate(pvr_dev->core_clk);

	opp = devfreq_recommended_opp(dev, &cur_freq, 0);
	if (IS_ERR(opp))
		return PTR_ERR(opp);

	pdevfreq->profile = pvr_devfreq_profile_template;
	pdevfreq->profile.initial_freq = cur_freq;

	/* Apply the recommended OPP so the device starts at a rate listed in
	 * the OPP table rather than the boot-assigned clock rate.
	 */
	ret = dev_pm_opp_set_opp(dev, opp);
	dev_pm_opp_put(opp);
	if (ret) {
		drm_err(&pvr_dev->base, "Couldn't set recommended OPP: %d\n", ret);
		return ret;
	}

	/*
	 * Default thresholds for the simple_ondemand governor. Same values as
	 * panthor; chosen from experiment.
	 */
	pdevfreq->gov_data.upthreshold = 45;
	pdevfreq->gov_data.downdifferential = 5;

	pdevfreq->devfreq = devm_devfreq_add_device(dev, &pdevfreq->profile,
						    DEVFREQ_GOV_SIMPLE_ONDEMAND,
						    &pdevfreq->gov_data);
	if (IS_ERR(pdevfreq->devfreq)) {
		ret = PTR_ERR(pdevfreq->devfreq);
		drm_err(&pvr_dev->base, "Couldn't initialize GPU devfreq: %d\n", ret);
		pdevfreq->devfreq = NULL;
		return ret;
	}

	/* The GPU is still runtime-suspended at this point: pvr_device_init()
	 * calls pm_runtime_resume_and_get() right after us, which would
	 * otherwise unbalance devfreq's suspend_count permanently. Keep the
	 * polling stopped until the GPU is actually powered on, like
	 * msm_devfreq_init() does.
	 */
	WARN_ON(devfreq_suspend_device(pdevfreq->devfreq));

	return 0;
}

void pvr_devfreq_resume(struct pvr_device *pvr_dev)
{
	struct pvr_devfreq *pdevfreq = pvr_dev->devfreq;
	unsigned long irqflags;

	if (!pdevfreq || !pdevfreq->devfreq)
		return;

	spin_lock_irqsave(&pdevfreq->lock, irqflags);

	pvr_devfreq_reset(pdevfreq);
	pdevfreq->last_busy_state = false;

	spin_unlock_irqrestore(&pdevfreq->lock, irqflags);

	WARN_ON(devfreq_resume_device(pdevfreq->devfreq));
}

void pvr_devfreq_suspend(struct pvr_device *pvr_dev)
{
	struct pvr_devfreq *pdevfreq = pvr_dev->devfreq;

	if (!pdevfreq || !pdevfreq->devfreq)
		return;

	WARN_ON(devfreq_suspend_device(pdevfreq->devfreq));
}

void pvr_devfreq_record_busy(struct pvr_device *pvr_dev)
{
	struct pvr_devfreq *pdevfreq = pvr_dev->devfreq;
	unsigned long irqflags;

	if (!pdevfreq || !pdevfreq->devfreq)
		return;

	spin_lock_irqsave(&pdevfreq->lock, irqflags);

	pvr_devfreq_update_utilization(pdevfreq);
	pdevfreq->last_busy_state = true;

	spin_unlock_irqrestore(&pdevfreq->lock, irqflags);
}

void pvr_devfreq_record_idle(struct pvr_device *pvr_dev)
{
	struct pvr_devfreq *pdevfreq = pvr_dev->devfreq;
	unsigned long irqflags;

	if (!pdevfreq || !pdevfreq->devfreq)
		return;

	spin_lock_irqsave(&pdevfreq->lock, irqflags);

	pvr_devfreq_update_utilization(pdevfreq);
	pdevfreq->last_busy_state = false;

	spin_unlock_irqrestore(&pdevfreq->lock, irqflags);
}
