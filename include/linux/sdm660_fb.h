/* SPDX-License-Identifier: GPL-2.0-only */
#ifndef _LINUX_SDM660_FB_H
#define _LINUX_SDM660_FB_H

#include <linux/types.h>

#ifdef CONFIG_QCOM_SDM660_BOOT_MARKER
void sdm660_fb_stage(u32 stage, u32 color);
void sdm660_fb_hex(u64 value);
void sdm660_fb_hex_at(u32 x, u32 y, u64 value);
void sdm660_fb_text(u32 x, u32 y, const char *text, u32 scale, u32 color);
void sdm660_fb_text_center(u32 y, const char *text, u32 scale, u32 color);
#else
static inline void sdm660_fb_stage(u32 stage, u32 color) { }
static inline void sdm660_fb_hex(u64 value) { }
static inline void sdm660_fb_hex_at(u32 x, u32 y, u64 value) { }
static inline void sdm660_fb_text(u32 x, u32 y, const char *text, u32 scale, u32 color) { }
static inline void sdm660_fb_text_center(u32 y, const char *text, u32 scale, u32 color) { }
#endif

#endif /* _LINUX_SDM660_FB_H */
