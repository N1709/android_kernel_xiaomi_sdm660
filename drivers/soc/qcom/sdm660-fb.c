// SPDX-License-Identifier: GPL-2.0-only
/*
 * Early framebuffer diagnostics for the SDM660 bring-up.
 *
 * The bootloader leaves the continuous splash image at 0x9d400000 and the
 * display keeps scanning it out.  Paint a stage colour and the offset of the
 * next initcall directly into that buffer so a hang is visible on the phone.
 */

#include <linux/console.h>
#include <linux/font.h>
#include <linux/init.h>
#include <linux/io.h>
#include <linux/kernel.h>
#include <linux/kmsg_dump.h>
#include <linux/sdm660_fb.h>
#include <linux/string.h>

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

static const u8 sdm660_glyph_M[7] = {
	0x11, 0x1b, 0x15, 0x15, 0x11, 0x11, 0x11
};
static const u8 sdm660_glyph_i[7] = {
	0x04, 0x00, 0x0c, 0x04, 0x04, 0x04, 0x0e
};
static const u8 sdm660_glyph_blank[7] = { 0 };
static const u8 sdm660_glyph_dash[7] = {
	0x00, 0x00, 0x00, 0x1f, 0x00, 0x00, 0x00
};
static const u8 sdm660_glyph_dot[7] = {
	0x00, 0x00, 0x00, 0x00, 0x00, 0x0c, 0x0c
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

#define SDM660_FB_HIST 12
#define SDM660_FB_HIST_X0 12
#define SDM660_FB_HIST_Y0 2016
#define SDM660_FB_HIST_DX 228
#define SDM660_FB_HIST_DY 48
#define SDM660_FB_HIST_COLS 4
static u64 sdm660_fb_hist[SDM660_FB_HIST];
static unsigned int sdm660_fb_hist_count;

void sdm660_fb_hex(u64 value)
{
	unsigned int i;

	for (i = SDM660_FB_HIST - 1; i > 0; i--)
		sdm660_fb_hist[i] = sdm660_fb_hist[i - 1];
	sdm660_fb_hist[0] = value;
	if (sdm660_fb_hist_count < SDM660_FB_HIST)
		sdm660_fb_hist_count++;

	for (i = 0; i < sdm660_fb_hist_count; i++)
		sdm660_fb_hex_at(SDM660_FB_HIST_X0 +
				 (i % SDM660_FB_HIST_COLS) * SDM660_FB_HIST_DX,
				 SDM660_FB_HIST_Y0 +
				 (i / SDM660_FB_HIST_COLS) * SDM660_FB_HIST_DY,
				 sdm660_fb_hist[i]);
}

static const u8 *sdm660_text_glyph(char c)
{
	if (c >= '0' && c <= '9')
		return sdm660_hexfont[c - '0'];

	switch (c) {
	case 'M':
		return sdm660_glyph_M;
	case 'i':
		return sdm660_glyph_i;
	case '-':
		return sdm660_glyph_dash;
	case '.':
		return sdm660_glyph_dot;
	default:
		return sdm660_glyph_blank;
	}
}

void sdm660_fb_text(u32 x0, u32 y0, const char *text, u32 scale, u32 color)
{
	void __iomem *fb = sdm660_fb_map();
	u32 x = x0, y, row, col, sx, sy;
	const u8 *glyph;

	if (!fb || !scale || y0 + 7 * scale > SDM660_FB_HEIGHT)
		return;

	while (*text) {
		if (x + 5 * scale > SDM660_FB_WIDTH)
			return;

		glyph = sdm660_text_glyph(*text++);
		for (row = 0; row < 7; row++) {
			for (col = 0; col < 5; col++) {
				if (!(glyph[row] & BIT(4 - col)))
					continue;
				for (sy = 0; sy < scale; sy++) {
					for (sx = 0; sx < scale; sx++) {
						y = y0 + row * scale + sy;
						writel(color,
						       fb + ((y * SDM660_FB_WIDTH +
							      x + col * scale + sx) * 4));
					}
				}
			}
		}
		x += 6 * scale;
	}
}

void sdm660_fb_text_center(u32 y0, const char *text, u32 scale, u32 color)
{
	u32 len = 0, width;
	const char *p = text;

	while (*p++)
		len++;
	width = (len * 6 - 1) * scale;
	if (width >= SDM660_FB_WIDTH)
		return;
	sdm660_fb_text((SDM660_FB_WIDTH - width) / 2, y0, text, scale, color);
}

#define SDM660_CON_CW		16
#define SDM660_CON_CH		32
#define SDM660_CON_Y0		1600
#define SDM660_CON_ROWS		8
#define SDM660_CON_COLS		(SDM660_FB_WIDTH / SDM660_CON_CW)
#define SDM660_CON_ROW_BYTES	(SDM660_FB_WIDTH * SDM660_CON_CH * 4)

static unsigned int sdm660_con_x;
static unsigned int sdm660_con_y;

static void sdm660_console_scroll(void)
{
	void __iomem *fb = sdm660_fb_map();
	unsigned int row;

	if (!fb)
		return;

	for (row = 1; row < SDM660_CON_ROWS; row++)
		memcpy_toio(fb + ((SDM660_CON_Y0 + row - 1) * SDM660_FB_WIDTH) * 4,
			    fb + ((SDM660_CON_Y0 + row) * SDM660_FB_WIDTH) * 4,
			    SDM660_CON_ROW_BYTES);
	memset_io(fb + ((SDM660_CON_Y0 + SDM660_CON_ROWS - 1) *
			SDM660_FB_WIDTH) * 4, 0, SDM660_CON_ROW_BYTES);
}

static void sdm660_console_newline(void)
{
	sdm660_con_x = 0;
	if (++sdm660_con_y >= SDM660_CON_ROWS) {
		sdm660_console_scroll();
		sdm660_con_y = SDM660_CON_ROWS - 1;
	}
}

static void sdm660_fb_glyph(u32 x, u32 y, unsigned char c)
{
	void __iomem *fb = sdm660_fb_map();
	const u8 *font = font_vga_8x16.data;
	u32 line[16];
	unsigned int row, col;

	if (!fb)
		return;

	if (c < 32 || c > 126)
		c = '?';

	for (row = 0; row < 16; row++) {
		u8 bits = font[(unsigned int)c * 16 + row];
		void __iomem *p = fb + ((y + row * 2) * SDM660_FB_WIDTH + x) * 4;

		for (col = 0; col < 8; col++) {
			u32 v = (bits & (0x80 >> col)) ? 0xffffff : 0;

			line[col * 2] = v;
			line[col * 2 + 1] = v;
		}
		memcpy_toio(p, line, 64);
		memcpy_toio(p + SDM660_FB_WIDTH * 4, line, 64);
	}
}

static void sdm660_fb_glyph16(u32 x, u32 y, unsigned char c)
{
	void __iomem *fb = sdm660_fb_map();
	const u8 *font = font_vga_8x16.data;
	unsigned int row, col;

	if (!fb)
		return;

	if (c < 32 || c > 126)
		c = '?';

	for (row = 0; row < 16; row++) {
		u8 bits = font[(unsigned int)c * 16 + row];
		void __iomem *p = fb + ((y + row * 2) * SDM660_FB_WIDTH + x) * 4;
		u32 line[16];

		for (col = 0; col < 8; col++) {
			u32 v = (bits & (0x80 >> col)) ? 0xffffff : 0;

			line[col * 2] = v;
			line[col * 2 + 1] = v;
		}
		memcpy_toio(p, line, sizeof(line));
		memcpy_toio(p + SDM660_FB_WIDTH * 4, line, sizeof(line));
	}
}

static void sdm660_console_putc(unsigned char c)
{
	void __iomem *fb = sdm660_fb_map();
	unsigned int x, y;

	if (!fb)
		return;

	if (c == '\n') {
		sdm660_console_newline();
		return;
	}
	if (c == '\r') {
		sdm660_con_x = 0;
		return;
	}
	if (c == '\b') {
		if (sdm660_con_x)
			sdm660_con_x--;
		return;
	}
	if (c == '\t') {
		sdm660_con_x = (sdm660_con_x + 8) & ~7U;
		if (sdm660_con_x >= SDM660_CON_COLS)
			sdm660_console_newline();
		return;
	}
	if (c < 32 || c > 126)
		c = '?';

	x = sdm660_con_x * SDM660_CON_CW;
	y = SDM660_CON_Y0 + sdm660_con_y * SDM660_CON_CH;

	sdm660_fb_glyph(x, y, c);

	if (++sdm660_con_x >= SDM660_CON_COLS)
		sdm660_console_newline();
}

static void sdm660_console_write(struct console *co, const char *s,
				 unsigned int count)
{
	unsigned int i;

	for (i = 0; i < count; i++)
		sdm660_console_putc(s[i]);
}

#define SDM660_PANIC_CW		16
#define SDM660_PANIC_CH		32
#define SDM660_PANIC_COLS	(SDM660_FB_WIDTH / SDM660_PANIC_CW)
#define SDM660_PANIC_ROWS	(SDM660_CON_Y0 / SDM660_PANIC_CH)

static char sdm660_panic_buf[65536];

/* Drop register dumps and stack address spam so 50 readable lines cover more time. */
static bool sdm660_panic_noise(const char *s, size_t l)
{
	size_t i, hex = 0, alpha = 0;

	if (l >= 2 && s[0] == '[' && s[1] == '<')
		return true;

	for (i = 0; i < l; i++) {
		char c = s[i];

		if ((c >= '0' && c <= '9') || (c >= 'a' && c <= 'f') ||
		    (c >= 'A' && c <= 'F'))
			hex++;
		else if (c == ' ' || c == '.')
			continue;
		else
			alpha++;
	}

	if (!alpha)
		return true;
	if (hex > 12 && alpha * 100 / (hex + alpha) < 20)
		return true;

	return false;
}

static const char *sdm660_panic_find(const char *s, size_t l,
				     const char *needle, size_t nl)
{
	size_t i;

	if (l < nl)
		return NULL;
	for (i = 0; i + nl <= l; i++)
		if (!memcmp(s + i, needle, nl))
			return s + i;
	return NULL;
}

/* Everything after the panic banner is the panic path itself; cut it off. */
static size_t sdm660_panic_trim(char *buf, size_t len)
{
	const char *p = buf, *end = buf + len, *cut = NULL;

	while (p < end) {
		const char *nl = memchr(p, '\n', end - p);
		size_t l = nl ? (size_t)(nl - p) : (size_t)(end - p);

		if (sdm660_panic_find(p, l, "Kernel panic - not syncing", 26))
			cut = p;
		if (!nl)
			break;
		p = nl + 1;
	}
	return cut ? (size_t)(cut - buf) : len;
}

static unsigned int sdm660_panic_lines(const char *buf, size_t len)
{
	const char *p = buf, *end = buf + len;
	unsigned int keep = 0;

	while (p < end) {
		const char *nl = memchr(p, '\n', end - p);
		size_t l = nl ? (size_t)(nl - p) : (size_t)(end - p);

		while (l && p[l - 1] == '\r')
			l--;
		if (l && !sdm660_panic_noise(p, l))
			keep++;
		if (!nl)
			break;
		p = nl + 1;
	}
	return keep;
}

static void sdm660_panic_dump(struct kmsg_dumper *dumper,
			      enum kmsg_dump_reason reason)
{
	void __iomem *fb = sdm660_fb_map();
	const char *p, *end;
	size_t len = 0;
	unsigned int keep, skip, idx = 0, row = 0;

	if (!fb)
		return;
	if (!kmsg_dump_get_buffer(dumper, false, sdm660_panic_buf,
				  sizeof(sdm660_panic_buf) - 1, &len))
		return;
	sdm660_panic_buf[len] = '\0';
	len = sdm660_panic_trim(sdm660_panic_buf, len);

	keep = sdm660_panic_lines(sdm660_panic_buf, len);
	skip = keep > SDM660_PANIC_ROWS ? keep - SDM660_PANIC_ROWS : 0;

	memset_io(fb, 0, SDM660_CON_Y0 * SDM660_FB_WIDTH * 4);

	p = sdm660_panic_buf;
	end = sdm660_panic_buf + len;
	while (p < end) {
		const char *nl = memchr(p, '\n', end - p);
		size_t l = nl ? (size_t)(nl - p) : (size_t)(end - p);
		size_t i;

		while (l && p[l - 1] == '\r')
			l--;
		if (l && !sdm660_panic_noise(p, l)) {
			if (idx >= skip && row < SDM660_PANIC_ROWS) {
				unsigned int y = row * SDM660_PANIC_CH;

				for (i = 0; i < l && i < SDM660_PANIC_COLS; i++)
					sdm660_fb_glyph16(i * SDM660_PANIC_CW, y, p[i]);
				row++;
			}
			idx++;
		}
		if (!nl)
			break;
		p = nl + 1;
	}
}

static struct kmsg_dumper sdm660_kmsg_dumper = {
	.dump = sdm660_panic_dump,
	.max_reason = KMSG_DUMP_OOPS,
};

static struct console sdm660_console = {
	.name = "sdm660fb",
	.write = sdm660_console_write,
	.flags = CON_ENABLED,
	.index = -1,
};

static int __init sdm660_fb_console_init(void)
{
	void __iomem *fb = sdm660_fb_map();

	if (!fb)
		return -ENODEV;

	/*
	 * Keep the slow pixel console only when it was explicitly requested.
	 * With fbcon (console=tty0) this driver must stay silent, otherwise
	 * every line would still be scrolled through the uncached framebuffer.
	 */
	if (!strstr(boot_command_line, "console=sdm660fb")) {
		kmsg_dump_register(&sdm660_kmsg_dumper);
		return 0;
	}

	memset_io(fb, 0, SDM660_FB_WIDTH * SDM660_FB_HEIGHT * 4);
	sdm660_fb_text_center(1992, "Mi660-5.4", 3, 0x000000);
	sdm660_fb_text_center(1990, "Mi660-5.4", 3, 0xffffff);
	sdm660_fb_hex_at(12, 1930, 0xc0de0001);
	register_console(&sdm660_console);
	kmsg_dump_register(&sdm660_kmsg_dumper);
	sdm660_fb_hex_at(12, 1930, 0xc0de0002);
	pr_info("sdm660fb: console ready\n");
	return 0;
}
core_initcall(sdm660_fb_console_init);
