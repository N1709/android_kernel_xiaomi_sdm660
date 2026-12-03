// SPDX-License-Identifier: GPL-2.0
/*
 * SDM660 family boot marker.
 *
 * The bring-up images have no usable storage yet, so the screen is the only
 * log.  Keep the status line plain: the framebuffer console already renders
 * readable text, and colours or raw register values only make it harder to
 * read.
 */

#include <linux/init.h>
#include <linux/kernel.h>
#include <linux/of.h>
#include <linux/of_platform.h>
#include <linux/printk.h>
#include <linux/jiffies.h>
#include <linux/workqueue.h>
#include <linux/genhd.h>
#include <linux/blkdev.h>

int sdm660_mmc_stage;
int sdm660_mmc_err;

static const char *sdm660_binding_state(const char *compat)
{
	struct platform_device *pdev;
	struct device_node *np;
	const char *state = "absent";

	np = of_find_compatible_node(NULL, NULL, compat);
	if (!np)
		return state;

	state = "unbound";
	pdev = of_find_device_by_node(np);
	if (pdev) {
		if (pdev->dev.driver)
			state = "ok";
		put_device(&pdev->dev);
	}
	of_node_put(np);

	return state;
}

static const char *sdm660_node_state(const char *path)
{
	struct platform_device *pdev;
	struct device_node *np;
	const char *state = "absent";

	np = of_find_node_by_path(path);
	if (!np)
		return state;

	state = "unbound";
	pdev = of_find_device_by_node(np);
	if (pdev) {
		if (pdev->dev.driver)
			state = "ok";
		put_device(&pdev->dev);
	}
	of_node_put(np);

	return state;
}

static const char *sdm660_block_state(void)
{
	struct device *dev;

	dev = class_find_device_by_name(&block_class, "mmcblk0");
	if (!dev)
		dev = class_find_device_by_name(&block_class, "mmcblk1");
	if (!dev)
		return "absent";

	put_device(dev);
	return "ok";
}

static void sdm660_report_status(void)
{
	static const char * const compats[] = {
		"qcom,rpmcc-sdm660",
		"qcom,sdm660-rpmpd",
		"qcom,gcc-sdm660",
		NULL,
		NULL,
		"qcom,mmcc-sdm660",
		"qcom,gpucc-sdm660",
		"qcom,rpm-pm660l-regulators",
		"qcom,rpm-pm660-regulators",
		"qcom,glink-rpm",
		"qcom,rpm-proc",
	};
	static const char * const names[] = {
		"RPMCC", "RPMPD", "GCC", "EMMC", "MMC0", "MMCC", "GPUCC",
		"R660L", "R660", "GLINK", "RPMPROC",
	};
	char line[256];
	int i, len = 0;

	for (i = 0; i < ARRAY_SIZE(compats); i++) {
		const char *state;

		if (i == 3)
			state = sdm660_node_state("/soc/sdhci@c0c4000");
		else if (i == 4)
			state = sdm660_block_state();
		else
			state = sdm660_binding_state(compats[i]);

		len += scnprintf(line + len, sizeof(line) - len, "%s%s=%s",
				 i ? " " : "", names[i], state);
	}

	len += scnprintf(line + len, sizeof(line) - len, " mmc=%s",
			 sdm660_mmc_err ? "error" : "ok");

	pr_warn("sdm660: status: %s\n", line);
}

static int sdm660_repaint_count;

static void sdm660_status_repaint(struct work_struct *work);
static DECLARE_DELAYED_WORK(sdm660_repaint_work, sdm660_status_repaint);

static void sdm660_status_repaint(struct work_struct *work)
{
	sdm660_report_status();
	if (++sdm660_repaint_count < 8)
		schedule_delayed_work(&sdm660_repaint_work,
				      msecs_to_jiffies(3000));
}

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
	schedule_delayed_work(&sdm660_repaint_work, msecs_to_jiffies(3000));

	pr_warn("sdm660: %s: kernel ready to run Android\n",
		model ? model : "board");

	return 0;
}
late_initcall(sdm660_boot_ready);
