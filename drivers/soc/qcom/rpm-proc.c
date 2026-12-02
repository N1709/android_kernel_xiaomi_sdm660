// SPDX-License-Identifier: GPL-2.0-only
/*
 * Qualcomm RPM processor.
 *
 * The RPM node in the device tree has no register space of its own; it only
 * groups the transport (glink-edge or smd-edge) that talks to the RPM.  Create
 * the platform devices below it so the GLINK RPM transport can probe, which in
 * turn creates the rpm-requests channel and the RPM clock/power controllers.
 */

#include <linux/module.h>
#include <linux/of_platform.h>
#include <linux/platform_device.h>

static int rpm_proc_probe(struct platform_device *pdev)
{
	return devm_of_platform_populate(&pdev->dev);
}

static const struct of_device_id rpm_proc_of_match[] = {
	{ .compatible = "qcom,rpm-proc" },
	{}
};
MODULE_DEVICE_TABLE(of, rpm_proc_of_match);

static struct platform_driver rpm_proc_driver = {
	.probe = rpm_proc_probe,
	.driver = {
		.name = "qcom_rpm_proc",
		.of_match_table = rpm_proc_of_match,
	},
};
module_platform_driver(rpm_proc_driver);

MODULE_DESCRIPTION("Qualcomm RPM processor");
MODULE_LICENSE("GPL v2");
