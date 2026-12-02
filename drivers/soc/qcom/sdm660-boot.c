// SPDX-License-Identifier: GPL-2.0
/*
 * SDM660 family boot marker.
 *
 * The bring-up images have no usable framebuffer or storage yet, so the
 * only way to tell "the kernel died" from "Android failed to start" is a
 * single marker printed right before the kernel hands over to userspace.
 */

#include <linux/init.h>
#include <linux/kernel.h>
#include <linux/of.h>
#include <linux/of_platform.h>
#include <linux/printk.h>

/*
 * Colors are faster to read than a wall of text: green means a driver
 * bound, red means the node exists but nothing took it, yellow means the
 * node is missing from the device tree altogether.
 */
#define SDM660_BAR_OK	"\033[30;42m"
#define SDM660_BAR_FAIL	"\033[30;41m"
#define SDM660_BAR_MISS	"\033[30;43m"

static const char *sdm660_binding_bar(const char *compat)
{
	struct platform_device *pdev;
	struct device_node *np;
	const char *bar = SDM660_BAR_MISS;

	np = of_find_compatible_node(NULL, NULL, compat);
	if (!np)
		return bar;

	pdev = of_find_device_by_node(np);
	if (pdev) {
		bar = pdev->dev.driver ? SDM660_BAR_OK : SDM660_BAR_FAIL;
		put_device(&pdev->dev);
	}
	of_node_put(np);

	return bar;
}

static void sdm660_report_status(void)
{
	static const char * const compats[] = {
		"qcom,rpmcc-sdm660",
		"qcom,sdm660-rpmpd",
		"qcom,gcc-sdm660",
		"qcom,sdm630-sdhci",
	};
	static const char * const names[] = {
		"RPMCC", "RPMPD", "GCC", "SDHCI",
	};
	char line[160];
	int i, len = 0;

	for (i = 0; i < ARRAY_SIZE(compats); i++)
		len += scnprintf(line + len, sizeof(line) - len,
				 "%s %s \033[0m ",
				 sdm660_binding_bar(compats[i]), names[i]);

	pr_warn("sdm660: clocks: %s\n", line);
}

static int __init sdm660_boot_early(void)
{
	pr_warn("sdm660: boot: \033[30;46m SDM660 \033[0m\n");

	return 0;
}
device_initcall(sdm660_boot_early);

static int __init sdm660_boot_ready(void)
{
	struct device_node *root;
	const char *model = NULL;

	root = of_find_node_by_path("/");
	if (root) {
		model = of_get_property(root, "model", NULL);
		of_node_put(root);
	}

	sdm660_report_status();

	pr_warn("sdm660: %s: kernel ready to run Android\n",
		model ? model : "board");

	return 0;
}
late_initcall(sdm660_boot_ready);
