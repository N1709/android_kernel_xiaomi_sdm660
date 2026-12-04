// SPDX-License-Identifier: GPL-2.0-only
/*
 * Early framebuffer diagnostics for the SDM660 bring-up.
 *
 * The bootloader leaves the continuous splash image at 0x9d400000 and the
 * display keeps scanning it out.  Paint a stage colour and the offset of the
 * next initcall directly into that buffer so a hang is visible on the phone.
 */

#include <linux/io.h>
#include <linux/kernel.h>
#include <linux/sdm660_fb.h>

#define SDM660_FB_PHYS		0x9d400000
#define SDM660_FB_WIDTH		1080
#define SDM660_FB_HEIGHT	2160

static void __iomem *sdm660_fb;

static const u8 sdm660_hexfont[16][7] = {
	{ 0x0e, 0x11, 0x13, 0x15, 0x19, 0x11, 0x0e }, /* 0 */
	{ 0x04, 0x0c, 0x04, 0x04, 0x04, 0x04, 0x0e }, /* 1 */
	{ 0x0e, 0x11, 0x01, 0x02, 0x04, 0x08, 0x1f }, /* 2 */
	{ 0x1f, 0x02, 0x04, 0x02, 0x01, 0x11, 0x0e }, /* 3 */
	{ 0x02, 0x06, 0x0a, 0x12, 0x1f, 0x02, 0x02 }, /* 4 */
	{ 0x1f, 0x10, 0x1e, 0x01, 0x01, 0x11, 0x0e }, /* 5 */
	{ 0x06, 0x08, 0x10, 0x1e, 0x11, 0x11, 0x0e }, /* 6 */
	{ 0x1f, 0x01, 0x02, 0x04, 0x08, 0x08, 0x08 }, /* 7 */
	{ 0x0e, 0x11, 0x11, 0x0e, 0x11, 0x11, 0x0e }, /* 8 */
	{ 0x0e, 0x11, 0x11, 0x0f, 0x01, 0x02, 0x0c }, /* 9 */
	{ 0x0e, 0x11, 0x11, 0x1f, 0x11, 0x11, 0x11 }, /* a */
	{ 0x1e, 0x11, 0x11, 0x1e, 0x11, 0x11, 0x1e }, /* b */
	{ 0x0e, 0x11, 0x10, 0x10, 0x10, 0x11, 0x0e }, /* c */
	{ 0x1e, 0x11, 0x11, 0x11, 0x11, 0x11, 0x1e }, /* d */
	{ 0x1f, 0x10, 0x10, 0x1e, 0x10, 0x10, 0x1f }, /* e */
	{ 0x1f, 0x10, 0x10, 0x1e, 0x10, 0x10, 0x10 }, /* f */
};

static void __iomem *sdm660_fb_map(void)
{
	void __iomem *fb = READ_ONCE(sdm660_fb);
	size_t size = SDM660_FB_WIDTH * SDM660_FB_HEIGHT * 4;

	if (fb)
		return fb;

	fb = ioremap_wc(SDM660_FB_PHYS, size);
	if (!fb)
		fb = ioremap(SDM660_FB_PHYS, size);
	if (fb)
		WRITE_ONCE(sdm660_fb, fb);

	return fb;
}

void sdm660_fb_stage(u32 stage, u32 color)
{
	void __iomem *fb = sdm660_fb_map();
	u32 i, count;

	(void)stage;
	if (!fb)
		return;

	count = SDM660_FB_WIDTH * SDM660_FB_HEIGHT;
	for (i = 0; i < count; i++)
		writel(color, fb + i * 4);
}

#define SDM660_HEX_W	216
#define SDM660_HEX_H	44

void sdm660_fb_hex_at(u32 x0, u32 y0, u64 value)
{
	void __iomem *fb = sdm660_fb_map();
	u32 d, row, col, x, y;
	u8 bits;

	if (!fb)
		return;

	if (x0 < 4)
		x0 = 4;
	if (y0 < 4)
		y0 = 4;
	if (x0 + SDM660_HEX_W > SDM660_FB_WIDTH)
		return;
	if (y0 + SDM660_HEX_H > SDM660_FB_HEIGHT)
		return;

	for (y = y0 - 4; y < y0 - 4 + SDM660_HEX_H; y++)
		memset_io(fb + (y * SDM660_FB_WIDTH + (x0 - 4)) * 4, 0,
			  SDM660_HEX_W * 4);

	for (d = 0; d < 8; d++) {
		unsigned int digit = (value >> (28 - d * 4)) & 0xf;

		for (row = 0; row < 7; row++) {
			bits = sdm660_hexfont[digit][row];
			for (col = 0; col < 5; col++) {
				if (!(bits & BIT(4 - col)))
					continue;
				for (y = 0; y < 4; y++)
					for (x = 0; x < 4; x++)
						writel(0xffffff,
						       fb + ((y0 + row * 4 + y) *
							     SDM660_FB_WIDTH +
							     x0 + d * 24 +
							     col * 4 + x) * 4);
			}
		}
	}
}

void sdm660_fb_hex(u64 value)
{
	sdm660_fb_hex_at(12, 12, value);
}
