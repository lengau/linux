// SPDX-License-Identifier: GPL-2.0-only

#include <dt-bindings/clock/spacemit,k3-clocks.h>
#include <linux/clk-provider.h>
#include <linux/cpufreq.h>
#include <linux/kernel.h>
#include <linux/module.h>
#include <linux/init.h>
#include <linux/cpumask.h>
#include <linux/clk/clk-conf.h>
#include <linux/pm_qos.h>
#include <linux/notifier.h>
#include <linux/platform_device.h>
#include <linux/mutex.h>
#include <linux/pm_opp.h>
#include <linux/device.h>
#include <linux/of.h>
#include <linux/slab.h>
#include "../opp/opp.h"
#include "cpufreq-dt.h"

/*
 * K3 CPU DVFS model: the cluster core clocks are pinned to the direct
 * cluster-PLL source the firmware selects at boot (CLK_SET_RATE_NO_REPARENT
 * plus the forced /1 divider for that source, see
 * drivers/clk/spacemit/ccu-k3.c); runtime mux reparenting is a known
 * hardware hazard on this SoC. Frequency scaling is therefore expressed
 * entirely by reprogramming the dedicated cluster PLLs:
 *
 *  - the cpufreq-dt set_target() path selects the target OPP explicitly
 *    and applies it with dev_pm_opp_set_opp(): on scale-up the cluster
 *    regulator (edcdc1) is raised before the core clock requests, on
 *    scale-down it is lowered after them. The core clock requests are
 *    no-ops (the pinned clock cannot change rate and its mux never
 *    moves); the core clocks only change rate when the PLL does.
 *  - this notifier reprograms the cluster PLLs: at POSTCHANGE for
 *    scale-ups (the regulator has already been raised, so the cores
 *    never outrun the voltage the OPP core just applied) and at
 *    PRECHANGE for scale-downs (the regulator has not been lowered yet,
 *    so the PLL drop happens while the cores still run at the old,
 *    higher voltage).
 */

/*
 * Only true after the whole K3 pre-init path (boot-mux verification,
 * the top_dclk/ucie pll3_d4 conflict check and per-CPU OPP pre-init)
 * completed in dt_cpufreq_probe(). Both the generic cpufreq-dt probe
 * and the transition notifier gate on this, so a board that tripped a
 * safety gate gets no policy at all and can never have its cluster
 * PLLs (or PLL3, feeding top_dclk) reprogrammed at runtime.
 */
static bool spacemit_k3_dvfs_ok;

static void spacemit_set_cluster_pll_rate(struct device *cpu_dev,
					  struct opp_table *opp_table,
					  unsigned int freq_khz)
{
	struct clk *pll_clst0, *pll_clst1;
	int ret;

	pll_clst0 = of_clk_get_by_name(opp_table->np, "pll_clst0");
	if (IS_ERR(pll_clst0)) {
		/*
		 * Tables without the DVFS clock wiring (legacy fallback
		 * boards, single-OPP tables) never scale; stay quiet.
		 */
		dev_dbg(cpu_dev, "no pll_clst0 for %pOF: %pe\n", opp_table->np,
			pll_clst0);
		return;
	}

	pll_clst1 = of_clk_get_by_name(opp_table->np, "pll_clst1");
	if (IS_ERR(pll_clst1)) {
		dev_dbg(cpu_dev, "no pll_clst1 for %pOF: %pe\n", opp_table->np,
			pll_clst1);
		clk_put(pll_clst0);
		return;
	}

	/*
	 * A failed downscale leaves the PLL (and the cores) at the old,
	 * higher rate while the OPP core goes on to lower the regulator:
	 * a theoretical undervolt window until the next successful
	 * transition. WARN once so it is never silently ignored; there
	 * is no safe in-notifier recovery.
	 */
	ret = clk_set_rate(pll_clst0, freq_khz * 1000UL);
	if (ret) {
		dev_err(cpu_dev, "failed to set pll_clst0 to %u kHz: %d\n",
			freq_khz, ret);
		WARN_ON_ONCE(1);
	}

	ret = clk_set_rate(pll_clst1, freq_khz * 1000UL);
	if (ret) {
		dev_err(cpu_dev, "failed to set pll_clst1 to %u kHz: %d\n",
			freq_khz, ret);
		WARN_ON_ONCE(1);
	}

	clk_put(pll_clst1);
	clk_put(pll_clst0);
}

static int spacemit_processor_notifier(struct notifier_block *nb,
				       unsigned long event, void *data)
{
	struct cpufreq_freqs *freqs = data;
	struct cpufreq_policy *policy = freqs->policy;
	struct opp_table *opp_table;
	struct device *cpu_dev;
	int cpu;

	/*
	 * Never reprogram a PLL unless the pre-init verification passed:
	 * on a board that tripped a gate (boot mux off a cluster PLL
	 * source, or top_dclk/ucie_clk on pll3_d4) the generic fallback
	 * must stay completely inert — the PLL3 path is what glitches
	 * top_dclk, and this notifier is the only thing that can fire it.
	 */
	if (!spacemit_k3_dvfs_ok)
		return NOTIFY_DONE;

	cpu = cpumask_first(policy->related_cpus);
	cpu_dev = get_cpu_device(cpu);
	opp_table = _find_opp_table(cpu_dev);
	if (IS_ERR(opp_table))
		/*
		 * No OPP table: skip PLL management rather than aborting
		 * every subsequent transition of this policy forever.
		 */
		return NOTIFY_DONE;

	switch (event) {
	case CPUFREQ_PRECHANGE:
		/*
		 * Scale-down only: drop the PLLs while the cores still
		 * run at the old voltage, before the OPP core lowers the
		 * regulator in the set_opp() path.
		 */
		if (freqs->new < freqs->old)
			spacemit_set_cluster_pll_rate(cpu_dev, opp_table,
						      freqs->new);
		break;
	case CPUFREQ_POSTCHANGE:
		/*
		 * Scale-up only: jump the PLLs after the OPP core has
		 * raised the regulator. On scale-down this was already
		 * done at PRECHANGE (re-requesting the same rate is a
		 * no-op in the clk core anyway).
		 */
		if (freqs->new >= freqs->old)
			spacemit_set_cluster_pll_rate(cpu_dev, opp_table,
						      freqs->new);
		break;
	}

	dev_pm_opp_put_opp_table(opp_table);

	return NOTIFY_DONE;
}

static struct notifier_block spacemit_processor_notifier_block = {
       .notifier_call = spacemit_processor_notifier,
};

/*
 * Custom indexed OPP sharing helpers — mirrors the K1X approach so each
 * CPU can carry multiple operating-points-v2 phandles and the driver picks
 * the right one at boot based on PMIC type.
 */
static int _dev_pm_opp_of_get_sharing_cpus(struct device *cpu_dev,
				   struct cpumask *cpumask, int index)
{
	struct device_node *np, *tmp_np, *cpu_np;
	int cpu, ret = 0;

	np = of_parse_phandle(cpu_dev->of_node, "operating-points-v2", index);
	if (!np) {
		dev_dbg(cpu_dev, "%s: Couldn't find opp node.\n", __func__);
		return -ENOENT;
	}

	cpumask_set_cpu(cpu_dev->id, cpumask);

	if (!of_property_read_bool(np, "opp-shared"))
		goto put_cpu_node;

	for_each_possible_cpu(cpu) {
		if (cpu == cpu_dev->id)
			continue;

		cpu_np = of_cpu_device_node_get(cpu);
		if (!cpu_np) {
			dev_err(cpu_dev, "%s: failed to get cpu%d node\n",
				__func__, cpu);
			ret = -ENOENT;
			goto put_cpu_node;
		}

		tmp_np = of_parse_phandle(cpu_np, "operating-points-v2", index);
		of_node_put(cpu_np);
		if (!tmp_np)
			continue;

		if (np == tmp_np)
			cpumask_set_cpu(cpu, cpumask);

		of_node_put(tmp_np);
	}

put_cpu_node:
	of_node_put(np);
	return ret;
}

static int _dev_pm_opp_of_cpumask_add_table(const struct cpumask *cpumask, int index)
{
	struct device *cpu_dev;
	int cpu, ret;

	if (WARN_ON(cpumask_empty(cpumask)))
		return -ENODEV;

	for_each_cpu(cpu, cpumask) {
		cpu_dev = get_cpu_device(cpu);
		if (!cpu_dev) {
			pr_err("%s: failed to get cpu%d device\n", __func__, cpu);
			ret = -ENODEV;
			goto remove_table;
		}

		ret = dev_pm_opp_of_add_table_indexed(cpu_dev, index);
		if (ret) {
			pr_debug("%s: couldn't find opp table for cpu:%d, %d\n",
				 __func__, cpu, ret);
			goto remove_table;
		}
	}

	return 0;

remove_table:
	_dev_pm_opp_cpumask_remove_table(cpumask, cpu);
	return ret;
}

/*
 * The cluster core clocks are pinned to their boot parent; only the
 * direct cluster-PLL sources (pll3_d1 for cpu_c0, either pll4_d1 or
 * pll3_d1 behind cpu_c1_pll_src for cpu_c1, pll5_d1 for cpu_c2, either
 * pll8_d1 or pll5_d1 behind cpu_c3_pll_src for cpu_c3) give the pinned
 * clock runtime-variable rates through the cluster PLL the cpufreq
 * notifier reprograms. Both members of each cpu_c{1,3}_pll_src pair are
 * legal boot states: the mux position is irrelevant because the notifier
 * programs both PLLs of the pair to the same rate in lockstep. If the
 * firmware left a mux on one of the fixed pll1/pll2 sources or on a
 * divided PLL output, every clk_set_rate() on the pinned clock is
 * a silent no-op and cpufreq would advertise frequencies it can never
 * reach — refuse to register instead of reporting fiction.
 */
static const char *clk_parent_name(const char *name)
{
	return name ?: "<none>";
}

static int spacemit_verify_boot_mux(struct device *cpu_dev, bool x100)
{
	struct clk *cls0, *cls1;
	const char *p0, *p1, *p1src;
	const char *p1src_a = x100 ? "pll4_d1" : "pll8_d1";
	const char *p1src_b = x100 ? "pll3_d1" : "pll5_d1";
	int ret = 0;

	if (!cpu_dev)
		return 0;

	cls0 = clk_get(cpu_dev, "cls0");
	if (IS_ERR(cls0))
		/* Legacy wiring without clock-names: nothing to verify. */
		return 0;

	cls1 = clk_get(cpu_dev, "cls1");
	if (IS_ERR(cls1)) {
		clk_put(cls0);
		return 0;
	}

	p0 = __clk_get_name(clk_get_parent(cls0));
	p1 = __clk_get_name(clk_get_parent(cls1));
	p1src = __clk_get_name(clk_get_parent(clk_get_parent(cls1)));

	if (!p0 || strcmp(p0, x100 ? "pll3_d1" : "pll5_d1") ||
	    !p1 || strcmp(p1, x100 ? "cpu_c1_pll_src" : "cpu_c3_pll_src") ||
	    !p1src || (strcmp(p1src, p1src_a) && strcmp(p1src, p1src_b))) {
		dev_err(cpu_dev,
			"CPU cluster core clock mux not on a cluster PLL source (cls0 parent %s, cls1 parent %s, its parent %s); refusing CPU DVFS\n",
			clk_parent_name(p0), clk_parent_name(p1),
			clk_parent_name(p1src));
		ret = -ENODEV;
	}

	clk_put(cls1);
	clk_put(cls0);

	return ret;
}

/*
 * pll3_d4 also feeds top_dclk (CLK_IS_CRITICAL) and ucie_clk. Live PLL3
 * reprogramming is fine only if the firmware selected pll3_d4 for
 * neither clock — verify both instead of silently glitching the
 * top-domain/UCIe clock on every CPU frequency change.
 *
 * Only enforced when the runtime-DVFS path is active: on legacy boards
 * (no DVFS clock wiring) the notifier never reprograms any PLL, so
 * a pll3_d4 parent there is harmless. The pre-probe caller checks for
 * the DVFS wiring before calling this.
 *
 * The lookup goes through the APMU clock provider (of_clk_get() would
 * parse the APMU node's own "clocks" property, which only holds
 * oscillators, and never reach the provider). If the provider is not
 * registered yet, report -EPROBE_DEFER: dt_cpufreq_probe() honors it
 * and re-probes once the clocks are up.
 *
 * A fatal pll3_d4 conflict wins over a later lookup failure so the
 * first, most specific diagnosis is not masked.
 */
static int spacemit_verify_top_dclk(void)
{
	struct device_node *np;
	int fatal = 0, lookup_err = 0;
	int i;

	np = of_find_compatible_node(NULL, NULL, "spacemit,k3-syscon-apmu");
	if (!np)
		return 0;

	for (i = 0; i < 2; i++) {
		const char *name = i ? "ucie_clk" : "top_dclk";
		struct of_phandle_args args = {
			.np = np,
			.args_count = 1,
			.args[0] = i ? CLK_APMU_UCIE : CLK_APMU_TOP_DCLK,
		};
		struct clk *parent;
		const char *p;
		struct clk *clk = of_clk_get_from_provider(&args);

		if (IS_ERR(clk)) {
			int ret = PTR_ERR(clk);

			if (ret != -EPROBE_DEFER)
				pr_err("SpacemiT K3: cannot look up %s from the APMU clock provider: %d\n",
				       name, ret);
			if (!lookup_err)
				lookup_err = ret;
			continue;
		}

		parent = clk_get_parent(clk);
		p = __clk_get_name(parent);
		if (p && !strcmp(p, "pll3_d4")) {
			pr_err("SpacemiT K3: %s is clocked from pll3_d4; live CPU PLL3 reprogramming would glitch it, refusing CPU DVFS\n",
			       name);
			fatal = -ENODEV;
		}

		clk_put(clk);
	}

	of_node_put(np);

	return fatal ?: lookup_err;
}

static int spacemit_dt_cpufreq_pre_early_init(struct device *dev, int cpu, int index)
{
	struct private_data *priv;
	struct device *cpu_dev;
	struct opp_table *opp_table;
	struct clk *pll_src, *clt_pll_src;
	const char *reg_name[] = { "clst", NULL };
	const char *clk_name[] = { "cls0", "cls1", NULL };
	bool legacy;
	struct dev_pm_opp_config config = {
		.regulator_names = reg_name,
		.clk_names = clk_name,
		.config_clks = dev_pm_opp_config_clks_simple,
	};
	int ret;

	/* Check if this CPU is already covered by some other policy */
	if (cpufreq_dt_find_data(cpu))
		return 0;

	cpu_dev = get_cpu_device(cpu);
	if (!cpu_dev)
		return -EPROBE_DEFER;

	priv = devm_kzalloc(dev, sizeof(*priv), GFP_KERNEL);
	if (!priv)
		return -ENOMEM;

	if (!alloc_cpumask_var(&priv->cpus, GFP_KERNEL))
		return -ENOMEM;

	cpumask_set_cpu(cpu, priv->cpus);
	priv->cpu_dev = cpu_dev;

	/*
	 * Legacy fallback boards (k3.dtsi cluster tables) wire a single
	 * core clock without clock-names and have no "clst" regulator;
	 * their trimmed single-OPP tables need neither. The config_clks
	 * helper must go too: dev_pm_opp_set_config() rejects a clock
	 * callback without named clocks, and the legacy wiring must not
	 * touch clocks at all (see the boot-rate check below).
	 */
	legacy = of_property_match_string(cpu_dev->of_node, "clock-names",
					  "cls0") < 0;
	if (legacy) {
		config.regulator_names = NULL;
		config.clk_names = NULL;
		config.config_clks = NULL;
	}

	/* A100 cluster (cpu8+) has no voltage regulator */
	if (cpu >= 8)
		config.regulator_names = NULL;

	/*
	 * dev_pm_opp_set_config() always looks up opp_table at index=0,
	 * so opp_table->np would point to the wrong DT node when index>0.
	 * Pre-create the table with the correct index first so that np is
	 * set correctly; keep the reference alive until after set_config()
	 * so the table is not freed before set_config finds it via
	 * _find_opp_table_unlocked().
	 */
	opp_table = _add_opp_table_indexed(cpu_dev, index, false);
	if (IS_ERR(opp_table)) {
		ret = PTR_ERR(opp_table);
		goto free_cpumask;
	}

	priv->opp_token = dev_pm_opp_set_config(cpu_dev, &config);
	dev_pm_opp_put_opp_table(opp_table);
	if (priv->opp_token < 0) {
		ret = -EPROBE_DEFER;
		goto free_cpumask;
	}

	ret = _dev_pm_opp_of_get_sharing_cpus(cpu_dev, priv->cpus, index);
	if (ret)
		goto out;

	ret = _dev_pm_opp_of_cpumask_add_table(priv->cpus, index);
	if (!ret) {
		priv->have_static_opps = true;
	} else if (ret == -EPROBE_DEFER) {
		goto out;
	}

	if (legacy) {
		/*
		 * The legacy single-entry tables claim a boot frequency
		 * the firmware was expected to set up. Nothing in the
		 * legacy wiring reprograms a cluster PLL at runtime (no
		 * DVFS clock wiring, no notifier involvement), but if
		 * the boot rate does not match the sole OPP, cpufreq
		 * would advertise a frequency the cluster never runs at.
		 * Refuse loudly instead of presenting fiction; the
		 * generic cpufreq-dt fallback that takes over has no
		 * clock configuration either, so it cannot touch the
		 * PLLs either.
		 */
		struct dev_pm_opp *opp;
		unsigned long opp_rate = 0, boot_rate;
		struct clk *cpu_clk;

		if (dev_pm_opp_get_opp_count(cpu_dev) != 1) {
			dev_err(cpu_dev,
				"legacy OPP table is not single-entry; refusing CPU DVFS\n");
			ret = -ENODEV;
			goto out;
		}

		cpu_clk = clk_get(cpu_dev, NULL);
		if (IS_ERR(cpu_clk)) {
			ret = PTR_ERR(cpu_clk);
			goto out;
		}
		boot_rate = clk_get_rate(cpu_clk);
		clk_put(cpu_clk);

		opp = dev_pm_opp_find_freq_ceil(cpu_dev, &opp_rate);
		if (IS_ERR(opp)) {
			ret = PTR_ERR(opp);
			goto out;
		}
		opp_rate = dev_pm_opp_get_freq(opp);
		dev_pm_opp_put(opp);

		if (boot_rate != opp_rate) {
			dev_err(cpu_dev,
				"boot rate %lu Hz does not match the sole legacy OPP %lu Hz; refusing CPU DVFS for this table\n",
				boot_rate, opp_rate);
			ret = -ENODEV;
			goto out;
		}
	}

	/*
	 * The cpu_c{1,3}_pll_src mux (bit 13) is deliberately left where
	 * the firmware put it. spacemit_verify_boot_mux() already refused
	 * any position that is not one of the two legal pair members
	 * (pll4_d1/pll3_d1 for cpu_c1, pll8_d1/pll5_d1 for cpu_c3), and
	 * moving between the two legal members at probe time would change
	 * the cluster's input rate without voltage coordination. The
	 * transition notifier reprograms both PLLs of the pair in
	 * lockstep, so the mux position is irrelevant for scaling.
	 */
	opp_table = _find_opp_table(cpu_dev);
	if (!IS_ERR(opp_table)) {
		pll_src = of_clk_get_by_name(opp_table->np, "pll_src");
		clt_pll_src = of_clk_get_by_name(opp_table->np, "clt_pll_src");
		if (!IS_ERR(pll_src) && !IS_ERR(clt_pll_src)) {
			const char *cur = __clk_get_name(clk_get_parent(clt_pll_src));

			dev_dbg(cpu_dev, "clt_pll_src on %s, leaving the mux alone\n",
				cur ?: "<none>");
		} else {
			/* Legacy tables have no DVFS wiring; stay quiet. */
			dev_dbg(cpu_dev, "no pll_src/clt_pll_src for %pOF\n",
				opp_table->np);
		}
		if (!IS_ERR(pll_src))
			clk_put(pll_src);
		if (!IS_ERR(clt_pll_src))
			clk_put(clt_pll_src);
		dev_pm_opp_put_opp_table(opp_table);
	}

	ret = dev_pm_opp_get_opp_count(cpu_dev);
	if (ret <= 0) {
		dev_err(cpu_dev, "OPP table can't be empty\n");
		ret = -ENODEV;
		goto out;
	}

	ret = dev_pm_opp_init_cpufreq_table(cpu_dev, &priv->freq_table);
	if (ret) {
		dev_err(cpu_dev, "failed to init cpufreq table: %d\n", ret);
		goto out;
	}

	cpufreq_dt_add_data(priv);

	return 0;

out:
	if (priv->have_static_opps)
		dev_pm_opp_of_cpumask_remove_table(priv->cpus);
	dev_pm_opp_put_regulators(priv->opp_token);
free_cpumask:
	free_cpumask_var(priv->cpus);
	return ret;
}

static struct cpufreq_dt_platform_data spacemit_cpufreq_dt_pdata = {
	.have_governor_per_policy = true,
};

/*
 * OPP table index selection by PMIC solution:
 *   index 0 — spacemit,tda38740  (X100 rated 0.95 V, default)
 *   index 1 — spacemit,au4562   (X100 rated 0.90 V)
 *
 * The U-Boot ft_board_cpu_fixup() writes "pmic-compatible" into /cpus
 * from the board EEPROM TLV_CODE_PMIC_TYPE field.  We read that here.
 *
 * Called from dt_cpufreq_probe() before the generic driver touches
 * anything, so its return value is honored: 0 to proceed with the
 * platform_data set up below, -EPROBE_DEFER to re-probe later, or a
 * hard error to refuse CPU DVFS entirely. Returning an error leaves
 * platform_data unset and dt_cpufreq_probe() bails out before
 * dt_cpufreq_early_init() runs, so the generic fallback never creates
 * a policy with the full runtime OPP table and no regulator.
 *
 * Returns 0 also on legacy boards (no DVFS clock wiring): their
 * single-entry tables and inert generic fallback cannot touch any
 * PLL, and the transition notifier is gated by spacemit_k3_dvfs_ok
 * regardless.
 */
int spacemit_k3_cpufreq_prepare(struct device *dev)
{
	int cpu, ret;
	int x100_index = 0;
	bool have_privs = false;
	struct device_node *cpus_np;
	const char *pmic_compat = NULL;

	cpus_np = of_find_node_by_path("/cpus");
	if (cpus_np) {
		of_property_read_string(cpus_np, "pmic-compatible", &pmic_compat);
		of_node_put(cpus_np);
	}

	if (pmic_compat && strcmp(pmic_compat, "spacemit,au4562") == 0)
		x100_index = 1;

	pr_info("Spacemit K3: pmic-compatible=\"%s\", using X100 OPP table%d\n",
		pmic_compat ? pmic_compat : "(none)", x100_index);

	/*
	 * The top_dclk/ucie_clk pll3_d4 check only matters when the
	 * runtime-DVFS path will actually reprogram PLL3. On legacy
	 * boards (no DVFS clock wiring) the notifier is a no-op, so
	 * skip the check there.
	 */
	for_each_present_cpu(cpu) {
		struct device *cpu_dev = get_cpu_device(cpu);

		if (cpu_dev &&
		    of_property_match_string(cpu_dev->of_node, "clock-names",
					     "cls0") >= 0) {
			ret = spacemit_verify_top_dclk();
			if (ret) {
				dev_err(dev, "CPU DVFS pre-verification failed: %d\n",
					ret);
				return ret;
			}
			break;
		}
	}

	for_each_possible_cpu(cpu) {
		/* A100 cluster (cpu8+) only has a single OPP table */
		int cpu_index = (cpu >= 8) ? 0 : x100_index;
		bool legacy;

		ret = spacemit_verify_boot_mux(get_cpu_device(cpu), cpu < 8);
		if (ret)
			return ret;

		legacy = get_cpu_device(cpu) &&
			 of_property_match_string(get_cpu_device(cpu)->of_node,
						  "clock-names",
						  "cls0") < 0;

		ret = spacemit_dt_cpufreq_pre_early_init(dev, cpu, cpu_index);
		if (ret) {
			pr_err("Spacemit K3: cpu%d OPP init failed (%d)\n",
			       cpu, ret);
			/*
			 * A runtime-DVFS cluster that failed pre-init must
			 * not fall back to the generic driver: it
			 * would register the full runtime OPP table
			 * without the "clst" regulator while the
			 * transition notifier reprograms the PLLs.
			 * Legacy clusters are safe to fall back (the
			 * generic path cannot touch any clock).
			 *
			 * -EPROBE_DEFER is only safe to propagate while
			 * no priv has been registered yet; once some
			 * clusters are initialized, a re-probe would find
			 * them via cpufreq_dt_find_data() while their
			 * devm memory was freed on the failed probe.
			 */
			if (!legacy) {
				if (have_privs) {
					dev_err(dev,
						"cpu%d OPP init failed after other clusters registered; refusing CPU DVFS\n",
						cpu);
					return -ENODEV;
				}
				return ret;
			}
		} else {
			have_privs = true;
		}
	}

	dev->platform_data = &spacemit_cpufreq_dt_pdata;
	spacemit_k3_dvfs_ok = true;

	return 0;
}

static int __init spacemit_processor_driver_init(void)
{
	int ret;

	if (!of_machine_is_compatible("spacemit,k3"))
		return -ENODEV;

	/*
	 * The notifier stays inert (spacemit_k3_dvfs_ok) until
	 * dt_cpufreq_probe() ran spacemit_k3_cpufreq_prepare(), so
	 * registering it this early cannot touch any PLL.
	 */
	ret = cpufreq_register_notifier(&spacemit_processor_notifier_block,
					CPUFREQ_TRANSITION_NOTIFIER);
	if (ret) {
		pr_err("register cpufreq notifier failed\n");
		return -EINVAL;
	}

	return 0;
}
arch_initcall(spacemit_processor_driver_init);
