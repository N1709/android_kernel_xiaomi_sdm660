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
#include <linux/printk.h>

static int __init sdm660_boot_ready(void)
{
	struct device_node *root;
	const char *model = NULL;

	root = of_find_node_by_path("/");
	if (root) {
		model = of_get_property(root, "model", NULL);
		of_node_put(root);
	}

	pr_warn("sdm660: %s: kernel ready to run Android\n",
		model ? model : "board");

	return 0;
}
late_initcall(sdm660_boot_ready);
