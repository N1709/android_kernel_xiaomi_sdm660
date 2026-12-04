// SPDX-License-Identifier: GPL-2.0
/*
 * SDM660 family boot marker.
 *
 * The bring-up images have no usable storage yet, so the screen is the only
 * log.  A bar of color is faster to read than a wall of text, and the
 * framebuffer console does not interpret ANSI colors, so paint the screen
 * directly through the bootloader framebuffer.
 */

#include <linux/init.h>
#include <linux/io.h>
#include <linux/sdm660_fb.h>
#include <linux/kernel.h>
#include <linux/of.h>
#include <linux/of_address.h>
#include <linux/of_platform.h>
#include <linux/printk.h>
#include <linux/jiffies.h>
#include <linux/workqueue.h>
#include <linux/genhd.h>
#include <linux/blkdev.h>

#define SDM660_COLOR_CYAN	0xff00ffff
#define SDM660_COLOR_GREEN	0xff00c000
#define SDM660_COLOR_RED	0xffe00000
#define SDM660_COLOR_YELLOW	0xffffc000

struct sdm660_fb {
	void __iomem *base;
	u32 width;
	u32 height;
	u32 stride;
	bool valid;
};

static struct sdm660_fb sdm660_fb;

int sdm660_mmc_stage;
int sdm660_mmc_err;

static void sdm660_fb_init(void)
{
	struct device_node *np;
	struct resource res;

	if (sdm660_fb.valid)
		return;

	np = of_find_compatible_node(NULL, NULL, "simple-framebuffer");
	if (!np)
		return;

	if (of_address_to_resource(np, 0, &res) ||
	    of_property_read_u32(np, "width", &sdm660_fb.width) ||
	    of_property_read_u32(np, "height", &sdm660_fb.height) ||
	    of_property_read_u32(np, "stride", &sdm660_fb.stride))
		goto out;

	sdm660_fb.base = ioremap_wc(res.start, resource_size(&res));
	if (sdm660_fb.base)
		sdm660_fb.valid = true;
out:
	of_node_put(np);
}

static void sdm660_fb_rect(u32 x, u32 y, u32 w, u32 h, u32 color)
{
	u32 i, j;

	if (!sdm660_fb.valid)
		return;

	if (x >= sdm660_fb.width || y >= sdm660_fb.height)
		return;
	if (x + w > sdm660_fb.width)
		w = sdm660_fb.width - x;
	if (y + h > sdm660_fb.height)
		h = sdm660_fb.height - y;

	for (i = 0; i < h; i++) {
		u32 *line = (u32 *)(sdm660_fb.base +
				    (y + i) * sdm660_fb.stride);

		for (j = 0; j < w; j++)
			line[x + j] = color;
	}
}

static u32 sdm660_binding_color(const char *compat)
{
	struct platform_device *pdev;
	struct device_node *np;
	u32 color;

	np = of_find_compatible_node(NULL, NULL, compat);
	if (!np)
		return SDM660_COLOR_YELLOW;

	color = SDM660_COLOR_RED;
	pdev = of_find_device_by_node(np);
	if (pdev) {
		if (pdev->dev.driver)
			color = SDM660_COLOR_GREEN;
		put_device(&pdev->dev);
	}
	of_node_put(np);

	return color;
}

static u32 sdm660_block_color(void)
{
	struct device *dev;
	u32 color = SDM660_COLOR_RED;

	dev = class_find_device_by_name(&block_class, "mmcblk0");
	if (!dev)
		dev = class_find_device_by_name(&block_class, "mmcblk1");
	if (dev) {
		color = SDM660_COLOR_GREEN;
		put_device(dev);
	}

	return color;
}

static void sdm660_report_status(void)
{
	static const char * const compats[] = {
		"qcom,rpmcc-sdm660",
		"qcom,sdm660-rpmpd",
		"qcom,gcc-sdm660",
		NULL,
		NULL,
		"qcom,rpm-pm660l-regulators",
		"qcom,rpm-pm660-regulators",
		"qcom,glink-rpm",
		"qcom,rpm-proc",
	};
	static const char * const names[] = {
		"RPMCC", "RPMPD", "GCC", "EMMC", "MMC0", "R660L", "R660",
		"GLINK", "RPMPROC",
	};
	char line[192];
	u32 seg, y, h;
	int i, len = 0;

	sdm660_fb_init();
	if (!sdm660_fb.valid) {
		pr_warn("sdm660: no framebuffer for status bar\n");
		return;
	}

	seg = sdm660_fb.width / ARRAY_SIZE(compats);
	h = 200;
	y = sdm660_fb.height - h;

	for (i = 0; i < ARRAY_SIZE(compats); i++) {
		u32 color;

		if (i == 3)
			color = sdm660_binding_color("qcom,sdm630-sdhci");
		else if (i == 4)
			color = sdm660_block_color();
		else
			color = sdm660_binding_color(compats[i]);

		sdm660_fb_rect(i * seg + 6, y, seg - 12, h, color);
		len += scnprintf(line + len, sizeof(line) - len, "%s%s=%s",
				 i ? " " : "", names[i],
				 color == SDM660_COLOR_GREEN ? "ok" :
				 color == SDM660_COLOR_RED ? "unbound" :
				 "absent");
	}

	len += scnprintf(line + len, sizeof(line) - len, " mmc=%d,%d",
			 sdm660_mmc_stage, sdm660_mmc_err);

	pr_err("sdm660: status: %s\n", line);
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

static int sdm660_mmc_diag_count;

static void sdm660_mmc_diag(struct work_struct *work);
static DECLARE_DELAYED_WORK(sdm660_mmc_diag_work, sdm660_mmc_diag);

static void sdm660_mmc_diag(struct work_struct *work)
{
	sdm660_fb_rect(0, 116, 8, 44, SDM660_COLOR_GREEN);
	sdm660_fb_hex_at(12, 120, (u32)sdm660_mmc_stage);
	sdm660_fb_rect(0, 166, 8, 44, SDM660_COLOR_RED);
	sdm660_fb_hex_at(12, 170, (u32)sdm660_mmc_err);
	pr_err("sdm660: mmc diag stage=%d err=%d\n",
	       sdm660_mmc_stage, sdm660_mmc_err);
	if (++sdm660_mmc_diag_count < 20)
		schedule_delayed_work(&sdm660_mmc_diag_work,
				      msecs_to_jiffies(3000));
}

static int __init sdm660_boot_early(void)
{
	sdm660_fb_init();
	sdm660_fb_rect(0, sdm660_fb.height - 48, sdm660_fb.width, 48,
		       SDM660_COLOR_CYAN);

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
	schedule_delayed_work(&sdm660_repaint_work, msecs_to_jiffies(3000));
	schedule_delayed_work(&sdm660_mmc_diag_work, msecs_to_jiffies(4000));

	pr_warn("sdm660: %s: kernel ready to run Android\n",
		model ? model : "board");

	return 0;
}
late_initcall(sdm660_boot_ready);
