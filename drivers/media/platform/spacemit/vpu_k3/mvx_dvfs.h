// SPDX-License-Identifier: GPL-2.0-only
/*
 * Copyright (C) 2021 Arm Technology (China) Co., Ltd.
 * Ported to SpacemiT K3.
 */

#ifndef _MVX_DVFS_H_
#define _MVX_DVFS_H_

typedef void *mvx_session_id;

struct estimate_ddr_input {
	int width;
	int height;
	int isAFBC;
	int fps;
	int isEnc;
};

struct estimate_ddr_output {
	uint64_t estimated_read;
	uint64_t estimated_write;
};

/**
 * Initialize the DVFS module.
 *
 * Must be called before any other function in this module.
 *
 * @param dev Device
 */
void mvx_dvfs_init(struct device *dev);

/**
 * Deinitialize the DVFS module.
 *
 * All remaining sessions will be unregistered.
 *
 * @param dev Device
 */
void mvx_dvfs_deinit(struct device *dev);

/**
 * Register session in the DFVS module.
 *
 * @param session_id Session id
 * @return True when registration was successful,
 *         False, otherwise
 */
bool mvx_dvfs_register_session(const mvx_session_id session_id, bool is_encoder);

/**
 * Unregister session from the DFVS module.
 *
 * Usage of corresponding session is not permitted after this call.
 * @param session_id Session id
 */
void mvx_dvfs_unregister_session(const mvx_session_id session_id);

void mvx_dvfs_estimate_ddr_bandwidth(struct estimate_ddr_input *input, struct estimate_ddr_output *output);

void mvx_dvfs_session_update_ddr_qos(const mvx_session_id session_id, uint32_t read_value, uint32_t write_value);

/**
 * Suspend dvfs thread to adjust vpu clk when device enters suspend state.
 */
void mvx_dvfs_suspend_session(void);

/**
 * Resume dvfs thread to adjust vpu clk when device resumes from suspend state.
 */
void mvx_dvfs_resume_session(void);

ssize_t sysfs_set_enabled(struct device *dev, struct device_attribute *attr, const char *buf, size_t count);

ssize_t sysfs_set_freq(struct device *dev, struct device_attribute *attr, const char *buf, size_t count);

uint32_t clip_min_max_rate(uint32_t freq, bool is_min_freq);

ssize_t sysfs_set_min_freq(struct device *dev, struct device_attribute *attr, const char *buf, size_t count);

ssize_t sysfs_set_max_freq(struct device *dev, struct device_attribute *attr, const char *buf, size_t count);

ssize_t sysfs_set_poll_interval_ms(struct device *dev, struct device_attribute *attr, const char *buf, size_t count);

ssize_t sysfs_set_up_step_percent(struct device *dev, struct device_attribute *attr, const char *buf, size_t count);

ssize_t sysfs_set_watchdog_timeout(struct device *dev, struct device_attribute *attr, const char *buf, size_t count);

ssize_t sysfs_set_wait_pending_timeout(struct device *dev, struct device_attribute *attr, const char *buf,
				       size_t count);

ssize_t sysfs_set_down_step_percent(struct device *dev, struct device_attribute *attr, const char *buf, size_t count);

#endif /* MVX_DVFS_H */
