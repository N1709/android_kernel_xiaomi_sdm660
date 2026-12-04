// SPDX-License-Identifier: GPL-2.0-only
/*
 * Compatibility shims for the downstream SCM API used by the ported
 * MDSS fbdev driver.  The 5.4 tree only exposes the qcom_scm_* API.
 */

#include <linux/errno.h>
#include <linux/kernel.h>
#include <linux/qcom_scm.h>
#include <linux/types.h>

#include <soc/qcom/scm.h>

#define QCOM_SCM_MP_CMD_SD_CTRL	0x0f

int scm_restore_sec_cfg(u32 device_id, u32 spare, int *scm_ret)
{
	int ret = qcom_scm_restore_sec_cfg(device_id, spare);

	if (scm_ret)
		*scm_ret = ret;

	return ret;
}
EXPORT_SYMBOL(scm_restore_sec_cfg);

int scm_call2(u32 cmd_id, struct scm_desc *desc)
{
	u32 svc = SCM_SVC_ID(cmd_id);
	u32 cmd = cmd_id & 0xff;
	int ret;

	if (!desc)
		return -EINVAL;

	/*
	 * Only the 4-argument secure-display control command has a direct
	 * equivalent in the 5.4 SCM API.  The flat/switch variants used by
	 * newer targets are not needed for normal (non-secure) display and
	 * are left unsupported until the secure path is ported.
	 */
	if (svc != SCM_SVC_MP || cmd != QCOM_SCM_MP_CMD_SD_CTRL ||
	    (desc->arginfo & 0xffff) != 4)
		return -ENODEV;

	ret = qcom_scm_mem_protect_sd_ctrl((u32)desc->args[0],
					   (phys_addr_t)desc->args[1],
					   desc->args[2], (u32)desc->args[3]);
	desc->ret[0] = ret;

	return ret;
}
EXPORT_SYMBOL(scm_call2);
