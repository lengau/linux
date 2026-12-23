// SPDX-License-Identifier: GPL-2.0
/* SpacemiT K3 CoM260: apply the PWM-fan DT overlay early (before driver
 * probes) so the k1-pinctrl driver enumerates the fan pin group and the
 * PWM device claims the pad natively.
 *
 * The overlay is fixup-free (raw phandle values, no base __symbols__).
 * Overlay-created nodes keep their "phandle" property but the core does
 * not populate np->phandle for them, so set the struct fields here to
 * make of_find_node_by_phandle() resolve them. */
#include <linux/init.h>
#include <linux/kernel.h>
#include <linux/of.h>
#include <linux/types.h>

static const u8 fan_overlay_blob[] __initconst = {
#include "com260-fan-blob.h"
};

static void com260_fan_fix_phandle(const char *path, u32 phandle)
{
	struct device_node *np = of_find_node_by_path(path);
	if (np && !np->phandle) {
		np->phandle = phandle;
		pr_debug("com260-fan: %s phandle -> 0x%x\n", path, phandle);
	}
	of_node_put(np);
}

static int __init com260_fan_overlay_init(void)
{
	void *fdt = (void *)fan_overlay_blob;
	size_t size = sizeof(fan_overlay_blob);
	static int ovcs_id;
	int ret;

	if (!of_machine_is_compatible("spacemit,k3-com260-ifx"))
		return 0;

	ret = of_overlay_fdt_apply(fdt, size, &ovcs_id, NULL);
	if (ret) {
		pr_warn("com260-fan: early overlay apply failed: %d\n", ret);
		return 0;
	}

	com260_fan_fix_phandle("/soc/pinctrl@d401e000/fan-pwm-cfg", 0xf1);
	com260_fan_fix_phandle("/soc/pwm@d401ac00", 0xf0);
	pr_info("com260-fan: early overlay applied\n");
	return 0;
}
early_initcall(com260_fan_overlay_init);
