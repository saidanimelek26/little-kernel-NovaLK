#include <stdlib.h>
#include <string.h>
#include <printf.h>
#include <video.h>
#include <platform/mt_typedefs.h>
#include <platform/boot_mode.h>
#include <platform/mt_gpt.h>
#include <platform/mt_rtc.h>
#include <platform/timer.h>
#include "lock_store.h"
#include "nova_gfx.h"

extern int get_bat_volt(int times);
extern kal_bool pmic_chrdet_status(void);
extern void *mt_get_tempfb_addr(void) __attribute__((weak));
extern UINT32 mt_get_fb_size(void) __attribute__((weak));

static const struct nova_theme g_themes[NOVALK_THEME_COUNT] = {
	{
		"NOVA CYAN",
		0x070C17, 0x0E1629, 0x0A1120,
		0x131D32, 0x1A2844, 0x0E364D,
		0x223352, 0x35507A,
		0x2ED3FF, 0x126B8A, 0x0D4D6B,
		0xF2F7FF, 0x8CA4C4,
		0x3CE08A, 0xFFB84D, 0xFF5A6E
	},
	{
		"EMERALD",
		0x06120F, 0x0C201A, 0x081612,
		0x10251F, 0x18362D, 0x0F4232,
		0x1F4439, 0x2F6655,
		0x34E596, 0x157A4F, 0x0E5236,
		0xF0FFF8, 0x88B8A4,
		0x4DE89E, 0xFFC257, 0xFF5E72
	},
	{
		"SOLAR AMBER",
		0x130D08, 0x20150D, 0x17100A,
		0x261B12, 0x342519, 0x452D14,
		0x4A3422, 0x6E4D31,
		0xFFB547, 0x9E6414, 0x6B420D,
		0xFFF8F0, 0xC4A78A,
		0x4DE08A, 0xFFD166, 0xFF5A6E
	},
	{
		"CRIMSON",
		0x14080D, 0x210E17, 0x180A10,
		0x28131E, 0x361B29, 0x4A182B,
		0x4C2436, 0x70344F,
		0xFF5478, 0x99203B, 0x691428,
		0xFFF2F6, 0xC494A4,
		0x44E08C, 0xFFBD59, 0xFF4763
	},
	{
		"HYPER VIOLET",
		0x0B0817, 0x16102B, 0x0E0A1D,
		0x1C1536, 0x261E47, 0x31205C,
		0x352B5C, 0x52428A,
		0xB27CFF, 0x6638B5, 0x472485,
		0xF6F2FF, 0xA698C7,
		0x44E096, 0xFFC057, 0xFF5E7E
	}
};

static const s16 g_sin60[60] = {
	    0,   107,   213,   316,   416,   512,   602,   685,   761,   828,
	  887,   935,   974,  1002,  1018,  1024,  1018,  1002,   974,   935,
	  887,   828,   761,   685,   602,   512,   416,   316,   213,   107,
	    0,  -107,  -213,  -316,  -416,  -512,  -602,  -685,  -761,  -828,
	 -887,  -935,  -974, -1002, -1018, -1024, -1018, -1002,  -974,  -935,
	 -887,  -828,  -761,  -685,  -602,  -512,  -416,  -316,  -213,  -107
};

static int g_theme_id;
static int g_w, g_h;
static u32 *g_shadow;
static int g_shadow_owned;
static u32 *g_fb;
static unsigned int g_fb_stride;
static unsigned int g_bpp;
static int g_dirty_y0, g_dirty_y1;
static int g_init_depth;

static u32 isqrt32(u32 n)
{
	u32 x = n;
	u32 y = (x + 1u) >> 1;

	if (n <= 1u)
		return n;

	while (y < x) {
		x = y;
		y = (x + n / x) >> 1;
	}
	return x;
}

int gfx_sin60(int idx)
{
	idx %= 60;
	if (idx < 0)
		idx += 60;
	return g_sin60[idx];
}

int gfx_cos60(int idx)
{
	return gfx_sin60(idx + 15);
}

int nova_inside(const struct nova_rect *r, int x, int y)
{
	return x >= r->x && x < r->x + r->w && y >= r->y && y < r->y + r->h;
}

int gfx_init(int use_backbuffer)
{
	g_w = video_screen_width();
	g_h = video_screen_height();
	g_fb = (u32 *)video_fb_addr();
	g_bpp = video_fb_bpp();
	g_fb_stride = video_fb_pitch() / 4u;

	if (g_w <= 0 || g_h <= 0 || !g_fb)
		return -1;

	g_init_depth++;
	if (use_backbuffer && !g_shadow && g_bpp == 4u) {
		size_t need = (size_t)g_w * (size_t)g_h * 4u;

		g_shadow = (u32 *)malloc(need);
		if (g_shadow) {
			g_shadow_owned = 1;
		} else if (mt_get_tempfb_addr && mt_get_fb_size &&
			   (size_t)mt_get_fb_size() >= need) {
			void *tfb = mt_get_tempfb_addr();

			if (tfb && tfb != (void *)g_fb) {
				g_shadow = (u32 *)tfb;
				g_shadow_owned = 0;
			}
		}
		if (g_shadow)
			memset(g_shadow, 0, need);
	}

	g_dirty_y0 = g_h;
	g_dirty_y1 = 0;
	return 0;
}

void gfx_shutdown(void)
{
	if (g_init_depth > 0)
		g_init_depth--;
	if (g_init_depth == 0 && g_shadow) {
		if (g_shadow_owned)
			free(g_shadow);
		else
			memset(g_shadow, 0, (size_t)g_w * (size_t)g_h * 4u);
		g_shadow = NULL;
		g_shadow_owned = 0;
	}
}

int gfx_width(void)
{
	return g_w;
}

int gfx_height(void)
{
	return g_h;
}

int gfx_is_fhd(void)
{
	return g_w >= 960 && g_h >= 2000;
}

int gfx_status_bar_h(void)
{
	return gfx_is_fhd() ? 96 : 64;
}

const struct nova_theme *gfx_theme(void)
{
	return &g_themes[g_theme_id];
}

const struct nova_theme *gfx_theme_by_id(int id)
{
	if (id < 0 || id >= NOVALK_THEME_COUNT)
		id = 0;
	return &g_themes[id];
}

void gfx_set_theme(int id)
{
	if (id < 0 || id >= NOVALK_THEME_COUNT)
		id = 0;
	g_theme_id = id;
}

int gfx_get_theme_id(void)
{
	return g_theme_id;
}

void gfx_mark_dirty(int y0, int y1)
{
	if (y0 < 0)
		y0 = 0;
	if (y1 > g_h)
		y1 = g_h;
	if (y0 >= y1)
		return;
	if (y0 < g_dirty_y0)
		g_dirty_y0 = y0;
	if (y1 > g_dirty_y1)
		g_dirty_y1 = y1;
}

static inline u32 *gfx_row_ptr(int y)
{
	if (g_shadow)
		return g_shadow + (size_t)y * (size_t)g_w;
	return g_fb + (size_t)y * (size_t)g_fb_stride;
}

void gfx_present(void)
{
	int y0, y1;

	if (g_w <= 0 || g_h <= 0 || !g_fb)
		return;
	if (g_dirty_y0 >= g_dirty_y1)
		return;

	y0 = g_dirty_y0;
	y1 = g_dirty_y1;
	g_dirty_y0 = g_h;
	g_dirty_y1 = 0;

	if (g_shadow && g_bpp == 4u) {
		if (g_fb_stride == (unsigned int)g_w) {
			memcpy(g_fb + (size_t)y0 * (size_t)g_w,
			       g_shadow + (size_t)y0 * (size_t)g_w,
			       (size_t)(y1 - y0) * (size_t)g_w * 4u);
		} else {
			int y;
			for (y = y0; y < y1; y++)
				memcpy(g_fb + (size_t)y * (size_t)g_fb_stride,
				       g_shadow + (size_t)y * (size_t)g_w,
				       (size_t)g_w * 4u);
		}
	}

	video_flush_region(y0, y1 - y0);
}

void gfx_present_full(void)
{
	gfx_mark_dirty(0, g_h);
	gfx_present();
}

void gfx_transition_slide(int dir)
{
	int step, y;

	if (!g_shadow || !g_fb || g_bpp != 4u || g_w <= 0 || g_h <= 0) {
		gfx_present_full();
		return;
	}

	for (step = 1; step <= 5; step++) {
		int rem = 6 - step;
		int frac_inv = (rem * rem * g_w) / 36;

		if (dir >= 0) {
			int x0 = frac_inv;
			int copy_w = g_w - x0;

			for (y = 0; y < g_h; y++) {
				u32 *dst = g_fb + (size_t)y * (size_t)g_fb_stride;
				u32 *src = g_shadow + (size_t)y * (size_t)g_w;

				if (copy_w > 0)
					memcpy(dst + x0, src, (size_t)copy_w * 4u);
				if (x0 >= 4) {
					dst[x0 - 1] = gfx_blend_color(dst[x0 - 1], 0x000000, 150);
					dst[x0 - 2] = gfx_blend_color(dst[x0 - 2], 0x000000, 95);
					dst[x0 - 3] = gfx_blend_color(dst[x0 - 3], 0x000000, 45);
				}
			}
		} else {
			int vis_w = g_w - frac_inv;
			int src_off = g_w - vis_w;

			for (y = 0; y < g_h; y++) {
				u32 *dst = g_fb + (size_t)y * (size_t)g_fb_stride;
				u32 *src = g_shadow + (size_t)y * (size_t)g_w;

				if (vis_w > 0)
					memcpy(dst, src + src_off, (size_t)vis_w * 4u);
				if (vis_w + 3 < g_w) {
					dst[vis_w] = gfx_blend_color(dst[vis_w], 0x000000, 150);
					dst[vis_w + 1] = gfx_blend_color(dst[vis_w + 1], 0x000000, 95);
					dst[vis_w + 2] = gfx_blend_color(dst[vis_w + 2], 0x000000, 45);
				}
			}
		}
		video_flush_region(0, g_h);
		mdelay(8);
	}

	gfx_present_full();
}

u32 gfx_blend_color(u32 dst, u32 src, u8 alpha)
{
	u32 a, ia, rb, g;

	if (alpha == 255u)
		return 0xFF000000u | (src & 0x00FFFFFFu);
	if (alpha == 0u)
		return 0xFF000000u | (dst & 0x00FFFFFFu);

	a = (u32)alpha + ((u32)alpha >> 7);
	ia = 256u - a;
	rb = (((src & 0x00FF00FFu) * a + (dst & 0x00FF00FFu) * ia + 0x00800080u) >> 8) & 0x00FF00FFu;
	g = (((src & 0x0000FF00u) * a + (dst & 0x0000FF00u) * ia + 0x00008000u) >> 8) & 0x0000FF00u;
	return 0xFF000000u | rb | g;
}

u32 gfx_lerp_color(u32 a, u32 b, int num, int den)
{
	int ar, ag, ab, br, bg, bb;
	int r, g, bl;

	if (den <= 0 || num <= 0)
		return a & 0x00FFFFFFu;
	if (num >= den)
		return b & 0x00FFFFFFu;

	ar = (int)((a >> 16) & 0xFFu);
	ag = (int)((a >> 8) & 0xFFu);
	ab = (int)(a & 0xFFu);
	br = (int)((b >> 16) & 0xFFu);
	bg = (int)((b >> 8) & 0xFFu);
	bb = (int)(b & 0xFFu);

	r = ar + ((br - ar) * num) / den;
	g = ag + ((bg - ag) * num) / den;
	bl = ab + ((bb - ab) * num) / den;

	return ((u32)r << 16) | ((u32)g << 8) | (u32)bl;
}

static inline void fill_span32(u32 *p, int n, u32 c32)
{
	while (n >= 4) {
		p[0] = c32;
		p[1] = c32;
		p[2] = c32;
		p[3] = c32;
		p += 4;
		n -= 4;
	}
	while (n-- > 0)
		*p++ = c32;
}

static inline void blend_span32(u32 *p, int n, u32 src, u8 alpha)
{
	int i;

	if (alpha == 255u) {
		fill_span32(p, n, 0xFF000000u | (src & 0x00FFFFFFu));
		return;
	}
	if (alpha == 0u)
		return;

	for (i = 0; i < n; i++)
		p[i] = gfx_blend_color(p[i], src, alpha);
}

void gfx_put_pixel(int x, int y, u32 color)
{
	if (x < 0 || y < 0 || x >= g_w || y >= g_h || g_bpp != 4u)
		return;
	gfx_row_ptr(y)[x] = 0xFF000000u | (color & 0x00FFFFFFu);
	gfx_mark_dirty(y, y + 1);
}

void gfx_blend_pixel(int x, int y, u32 color, u8 alpha)
{
	u32 *row;

	if (x < 0 || y < 0 || x >= g_w || y >= g_h || g_bpp != 4u || alpha == 0u)
		return;
	row = gfx_row_ptr(y);
	row[x] = gfx_blend_color(row[x], color, alpha);
	gfx_mark_dirty(y, y + 1);
}

void gfx_fill_rect(int x, int y, int w, int h, u32 color)
{
	int row;
	u32 c32;

	if (w <= 0 || h <= 0)
		return;
	if (g_bpp != 4u) {
		video_fill_rect(color, x, y, w, h);
		gfx_mark_dirty(y, y + h);
		return;
	}

	if (x < 0) {
		w += x;
		x = 0;
	}
	if (y < 0) {
		h += y;
		y = 0;
	}
	if (x >= g_w || y >= g_h)
		return;
	if (x + w > g_w)
		w = g_w - x;
	if (y + h > g_h)
		h = g_h - y;
	if (w <= 0 || h <= 0)
		return;

	c32 = 0xFF000000u | (color & 0x00FFFFFFu);
	for (row = 0; row < h; row++)
		fill_span32(gfx_row_ptr(y + row) + x, w, c32);

	gfx_mark_dirty(y, y + h);
}

void gfx_fill_rect_alpha(int x, int y, int w, int h, u32 color, u8 alpha)
{
	int row;

	if (w <= 0 || h <= 0 || alpha == 0u)
		return;
	if (alpha == 255u || g_bpp != 4u) {
		gfx_fill_rect(x, y, w, h, color);
		return;
	}

	if (x < 0) {
		w += x;
		x = 0;
	}
	if (y < 0) {
		h += y;
		y = 0;
	}
	if (x >= g_w || y >= g_h)
		return;
	if (x + w > g_w)
		w = g_w - x;
	if (y + h > g_h)
		h = g_h - y;
	if (w <= 0 || h <= 0)
		return;

	for (row = 0; row < h; row++)
		blend_span32(gfx_row_ptr(y + row) + x, w, color, alpha);

	gfx_mark_dirty(y, y + h);
}

void gfx_fill_vgrad(int x, int y, int w, int h, u32 c_top, u32 c_bot)
{
	int row, y0, y1, x0, x1, span;

	if (w <= 0 || h <= 0)
		return;
	if (g_bpp != 4u) {
		video_fill_rect(c_top, x, y, w, h);
		gfx_mark_dirty(y, y + h);
		return;
	}

	x0 = x < 0 ? 0 : x;
	x1 = x + w > g_w ? g_w : x + w;
	y0 = y < 0 ? 0 : y;
	y1 = y + h > g_h ? g_h : y + h;
	span = x1 - x0;
	if (span <= 0 || y0 >= y1)
		return;

	for (row = y0; row < y1; row++) {
		u32 c = gfx_lerp_color(c_top, c_bot, row - y, h > 1 ? h - 1 : 1);
		fill_span32(gfx_row_ptr(row) + x0, span, 0xFF000000u | c);
	}

	gfx_mark_dirty(y0, y1);
}

void gfx_fill_hgrad(int x, int y, int w, int h, u32 c_left, u32 c_right)
{
	int row, col, x0, x1, y0, y1;

	if (w <= 0 || h <= 0)
		return;
	if (g_bpp != 4u) {
		video_fill_rect(c_left, x, y, w, h);
		gfx_mark_dirty(y, y + h);
		return;
	}

	x0 = x < 0 ? 0 : x;
	x1 = x + w > g_w ? g_w : x + w;
	y0 = y < 0 ? 0 : y;
	y1 = y + h > g_h ? g_h : y + h;
	if (x0 >= x1 || y0 >= y1)
		return;

	for (col = x0; col < x1; col++) {
		u32 c32 = 0xFF000000u | gfx_lerp_color(c_left, c_right, col - x, w > 1 ? w - 1 : 1);
		for (row = y0; row < y1; row++)
			gfx_row_ptr(row)[col] = c32;
	}

	gfx_mark_dirty(y0, y1);
}

void gfx_clear_bg(void)
{
	const struct nova_theme *t = gfx_theme();

	gfx_fill_vgrad(0, 0, g_w, g_h, t->bg_top, t->bg_bot);
}

struct wp_palette {
	u32 top;
	u32 mid;
	u32 bot;
	u32 orb1;
	u32 orb2;
	u32 orb3;
};

static const struct wp_palette g_wallpapers[NOVALK_THEME_COUNT] = {
	{ 0x09132E, 0x161E48, 0x0A1B33, 0x1E90FF, 0x8B5CF6, 0x06D6A0 },
	{ 0x061D19, 0x0D332B, 0x071722, 0x10B981, 0x06B6D4, 0x84CC16 },
	{ 0x1E1020, 0x351A2A, 0x141024, 0xF97316, 0xEC4899, 0xFACC15 },
	{ 0x1D0A1A, 0x34112B, 0x120B1F, 0xF43F5E, 0xA855F7, 0xFB923C },
	{ 0x0D0A28, 0x1E144D, 0x0B1536, 0x8B5CF6, 0x3B82F6, 0xEC4899 }
};

static void draw_soft_orb_clipped(int cx, int cy, int rad, u32 col, int max_a,
				  int clip_y0, int clip_y1)
{
	int y0, y1, y, x;
	u32 r2, inv_r2;

	if (g_bpp != 4u || rad <= 0)
		return;

	y0 = cy - rad;
	y1 = cy + rad;
	if (y0 < clip_y0) y0 = clip_y0;
	if (y1 > clip_y1) y1 = clip_y1;
	if (y0 < 0) y0 = 0;
	if (y1 > g_h) y1 = g_h;
	if (y0 >= y1)
		return;

	r2 = (u32)rad * (u32)rad;
	inv_r2 = (255u << 16) / r2;
	for (y = y0; y < y1; y++) {
		int dy = y - cy;
		u32 dy2 = (u32)(dy * dy);
		int span, rx0, rx1;
		u32 *dst;

		if (dy2 >= r2)
			continue;
		span = (int)isqrt32(r2 - dy2);
		rx0 = cx - span;
		rx1 = cx + span + 1;
		if (rx0 < 0) rx0 = 0;
		if (rx1 > g_w) rx1 = g_w;
		if (rx0 >= rx1)
			continue;

		dst = gfx_row_ptr(y);
		for (x = rx0; x < rx1; x++) {
			int dx = x - cx;
			u32 d2 = (u32)(dx * dx) + dy2;

			if (d2 < r2) {
				u32 rem = r2 - d2;
				u32 t = (rem * inv_r2) >> 16;
				u32 q;
				u8 a;

				if (t > 255u)
					t = 255u;
				q = (t * t) >> 8;
				a = (u8)((q * (u32)max_a) >> 8);
				if (a > 0u)
					dst[x] = gfx_blend_color(dst[x], col, a);
			}
		}
	}
	gfx_mark_dirty(y0, y1);
}

void gfx_draw_wallpaper_region(int y0, int y1)
{
	const struct wp_palette *wp = &g_wallpapers[g_theme_id];
	int mid = (g_h * 45) / 100;
	int bot_h = g_h - mid;
	int r1 = (g_w * 340) / 720;
	int r2 = (g_w * 360) / 720;
	int r3 = (g_w * 350) / 720;
	int row;

	if (y0 < 0) y0 = 0;
	if (y1 > g_h) y1 = g_h;
	if (y0 >= y1)
		return;

	if (g_bpp != 4u) {
		video_fill_rect(wp->top, 0, y0, g_w, y1 - y0);
		gfx_mark_dirty(y0, y1);
		return;
	}

	for (row = y0; row < y1; row++) {
		u32 c;
		if (row < mid)
			c = gfx_lerp_color(wp->top, wp->mid, row, mid > 1 ? mid - 1 : 1);
		else
			c = gfx_lerp_color(wp->mid, wp->bot, row - mid, bot_h > 1 ? bot_h - 1 : 1);
		fill_span32(gfx_row_ptr(row), g_w, 0xFF000000u | c);
	}
	gfx_mark_dirty(y0, y1);

	draw_soft_orb_clipped(g_w / 6, g_h / 5, r1, wp->orb1, 92, y0, y1);
	draw_soft_orb_clipped((g_w * 5) / 6, (g_h * 44) / 100, r2, wp->orb2, 86, y0, y1);
	draw_soft_orb_clipped(g_w / 4, (g_h * 82) / 100, r3, wp->orb3, 74, y0, y1);
}

void gfx_draw_wallpaper(void)
{
	gfx_draw_wallpaper_region(0, g_h);
}

void gfx_draw_glass_panel(const struct nova_rect *r, int radius, u8 fill_alpha, int highlighted)
{
	const struct nova_theme *t = gfx_theme();

	gfx_draw_shadow(r->x, r->y, r->w, r->h, radius, highlighted ? 7 : 5);
	gfx_fill_rrect_alpha(r->x, r->y, r->w, r->h, radius,
			     highlighted ? t->surface_sel : 0x0B1324, fill_alpha);
	gfx_fill_rrect_alpha(r->x + 2, r->y + 2, r->w - 4, r->h / 3,
			     radius > 2 ? radius - 2 : 0, 0xFFFFFF, 16);
	gfx_stroke_rrect(r->x, r->y, r->w, r->h, radius,
			 highlighted ? 2 : 1, highlighted ? t->accent : 0x5B7399);
}

void gfx_draw_app_icon(int x, int y, int sz, int icon, u32 c_top, u32 c_bot, int pressed)
{
	int rad = (sz * 24) / 100;
	int inset = pressed ? 4 : 0;
	int ix = x + inset;
	int iy = y + inset;
	int isz = sz - inset * 2;

	if (isz < 24)
		return;

	gfx_draw_shadow(ix, iy + 2, isz, isz, rad, pressed ? 2 : 5);
	gfx_fill_rrect_vgrad(ix, iy, isz, isz, rad, c_top, c_bot);
	gfx_fill_rrect_alpha(ix + 4, iy + 3, isz - 8, (isz * 38) / 100,
			     rad > 4 ? rad - 4 : 4, 0xFFFFFF, pressed ? 42 : 28);
	gfx_stroke_rrect(ix, iy, isz, isz, rad, 1,
			 pressed ? 0xFFFFFF : gfx_lerp_color(c_top, 0xFFFFFF, 1, 3));

	gfx_draw_icon(icon, ix + isz / 2, iy + isz / 2, (isz * 54) / 100, 0xFFFFFF);
}

static u8 corner_alpha(int dx, int dy, int r)
{
	u32 u = (u32)(dx * 2 + 1);
	u32 v = (u32)(dy * 2 + 1);
	u32 r2 = (u32)(r * 2);
	u32 d2 = u * u + v * v;
	u32 inner = (r2 > 2u) ? (r2 - 2u) : 0u;
	u32 outer = r2 + 2u;
	u32 dist;

	if (d2 <= inner * inner)
		return 255u;
	if (d2 >= outer * outer)
		return 0u;

	dist = isqrt32(d2 * 16u);
	if (dist <= inner * 4u)
		return 255u;
	if (dist >= outer * 4u)
		return 0u;

	return (u8)(((outer * 4u - dist) * 255u) / ((outer - inner) * 4u));
}

static void rrect_fill_internal(int x, int y, int w, int h, int r,
				u32 c_top, u32 c_bot, int is_grad, u8 alpha)
{
	int row, col, y0, y1, x0, x1;

	if (w <= 0 || h <= 0 || alpha == 0u)
		return;
	if (r < 0)
		r = 0;
	if (r * 2 > w)
		r = w / 2;
	if (r * 2 > h)
		r = h / 2;

	if (r == 0) {
		if (is_grad && alpha == 255u)
			gfx_fill_vgrad(x, y, w, h, c_top, c_bot);
		else
			gfx_fill_rect_alpha(x, y, w, h, c_top, alpha);
		return;
	}
	if (g_bpp != 4u) {
		video_fill_rect(c_top, x, y, w, h);
		gfx_mark_dirty(y, y + h);
		return;
	}

	y0 = y < 0 ? 0 : y;
	y1 = y + h > g_h ? g_h : y + h;
	x0 = x < 0 ? 0 : x;
	x1 = x + w > g_w ? g_w : x + w;
	if (x0 >= x1 || y0 >= y1)
		return;

	for (row = y0; row < y1; row++) {
		int ry = row - y;
		int in_top = (ry < r);
		int in_bot = (ry >= h - r);
		u32 col_row = is_grad ? gfx_lerp_color(c_top, c_bot, ry, h > 1 ? h - 1 : 1) : c_top;
		u32 *dst = gfx_row_ptr(row);

		if (!in_top && !in_bot) {
			blend_span32(dst + x0, x1 - x0, col_row, alpha);
		} else {
			int dy = in_top ? (r - 1 - ry) : (ry - (h - r));
			int mid_x0 = x + r;
			int mid_x1 = x + w - r;
			int lx0 = x0;
			int lx1 = mid_x0 < x1 ? mid_x0 : x1;
			int rx0 = mid_x1 > x0 ? mid_x1 : x0;
			int rx1 = x1;

			for (col = lx0; col < lx1; col++) {
				int dx = r - 1 - (col - x);
				u8 ca = corner_alpha(dx, dy, r);
				if (ca) {
					u8 eff = (alpha == 255u) ? ca : (u8)(((u32)ca * alpha) / 255u);
					dst[col] = gfx_blend_color(dst[col], col_row, eff);
				}
			}
			if (mid_x0 < x0)
				mid_x0 = x0;
			if (mid_x1 > x1)
				mid_x1 = x1;
			if (mid_x0 < mid_x1)
				blend_span32(dst + mid_x0, mid_x1 - mid_x0, col_row, alpha);

			for (col = rx0; col < rx1; col++) {
				int dx = (col - x) - (w - r);
				u8 ca = corner_alpha(dx, dy, r);
				if (ca) {
					u8 eff = (alpha == 255u) ? ca : (u8)(((u32)ca * alpha) / 255u);
					dst[col] = gfx_blend_color(dst[col], col_row, eff);
				}
			}
		}
	}

	gfx_mark_dirty(y0, y1);
}

void gfx_fill_rrect(int x, int y, int w, int h, int r, u32 color)
{
	rrect_fill_internal(x, y, w, h, r, color, color, 0, 255u);
}

void gfx_fill_rrect_alpha(int x, int y, int w, int h, int r, u32 color, u8 alpha)
{
	rrect_fill_internal(x, y, w, h, r, color, color, 0, alpha);
}

void gfx_fill_rrect_vgrad(int x, int y, int w, int h, int r, u32 c_top, u32 c_bot)
{
	rrect_fill_internal(x, y, w, h, r, c_top, c_bot, 1, 255u);
}

void gfx_stroke_rrect(int x, int y, int w, int h, int r, int thick, u32 color)
{
	int row, col, y0, y1, x0, x1;
	int ir;

	if (w <= 0 || h <= 0 || thick <= 0)
		return;
	if (r < 0)
		r = 0;
	if (r * 2 > w)
		r = w / 2;
	if (r * 2 > h)
		r = h / 2;

	if (r == 0 || g_bpp != 4u) {
		gfx_fill_rect(x, y, w, thick, color);
		gfx_fill_rect(x, y + h - thick, w, thick, color);
		gfx_fill_rect(x, y, thick, h, color);
		gfx_fill_rect(x + w - thick, y, thick, h, color);
		return;
	}

	ir = r - thick;
	if (ir < 0)
		ir = 0;

	y0 = y < 0 ? 0 : y;
	y1 = y + h > g_h ? g_h : y + h;
	x0 = x < 0 ? 0 : x;
	x1 = x + w > g_w ? g_w : x + w;
	if (x0 >= x1 || y0 >= y1)
		return;

	for (row = y0; row < y1; row++) {
		int ry = row - y;
		u32 *dst = gfx_row_ptr(row);
		int in_top = (ry < r);
		int in_bot = (ry >= h - r);

		if (!in_top && !in_bot) {
			int lx0 = x0;
			int lx1 = x + thick < x1 ? x + thick : x1;
			int rx0 = x + w - thick > x0 ? x + w - thick : x0;
			int rx1 = x1;

			if (lx0 < lx1)
				fill_span32(dst + lx0, lx1 - lx0, 0xFF000000u | color);
			if (rx0 < rx1)
				fill_span32(dst + rx0, rx1 - rx0, 0xFF000000u | color);
		} else {
			int dy = in_top ? (r - 1 - ry) : (ry - (h - r));
			int is_hbar = (ry < thick) || (ry >= h - thick);
			int mid_x0 = x + r;
			int mid_x1 = x + w - r;
			int lx0 = x0;
			int lx1 = mid_x0 < x1 ? mid_x0 : x1;
			int rx0 = mid_x1 > x0 ? mid_x1 : x0;
			int rx1 = x1;

			for (col = lx0; col < lx1; col++) {
				int dx = r - 1 - (col - x);
				u8 oa = corner_alpha(dx, dy, r);
				u8 ia = ir > 0 ? corner_alpha(dx, dy, ir) : 0u;
				u8 a = oa > ia ? (u8)(oa - ia) : 0u;
				if (a)
					dst[col] = gfx_blend_color(dst[col], color, a);
			}
			if (is_hbar) {
				if (mid_x0 < x0)
					mid_x0 = x0;
				if (mid_x1 > x1)
					mid_x1 = x1;
				if (mid_x0 < mid_x1)
					fill_span32(dst + mid_x0, mid_x1 - mid_x0, 0xFF000000u | color);
			}
			for (col = rx0; col < rx1; col++) {
				int dx = (col - x) - (w - r);
				u8 oa = corner_alpha(dx, dy, r);
				u8 ia = ir > 0 ? corner_alpha(dx, dy, ir) : 0u;
				u8 a = oa > ia ? (u8)(oa - ia) : 0u;
				if (a)
					dst[col] = gfx_blend_color(dst[col], color, a);
			}
		}
	}

	gfx_mark_dirty(y0, y1);
}

void gfx_draw_shadow(int x, int y, int w, int h, int r, int spread)
{
	int i;

	if (g_bpp != 4u || spread <= 0)
		return;

	for (i = spread; i >= 1; i--) {
		u8 a = (u8)((spread - i + 1) * 18 / spread);
		gfx_fill_rrect_alpha(x - i, y + i / 2 + 2, w + i * 2, h + i,
				     r + i / 2, 0x000000, a);
	}
}

void gfx_fill_circle(int cx, int cy, int r, u32 color)
{
	int x0, x1, y0, y1, y, x;
	u32 r2, inner, outer;

	if (r <= 0)
		return;
	if (g_bpp != 4u) {
		video_fill_rect(color, cx - r, cy - r, r * 2, r * 2);
		gfx_mark_dirty(cy - r, cy + r);
		return;
	}

	x0 = cx - r - 1;
	x1 = cx + r + 1;
	y0 = cy - r - 1;
	y1 = cy + r + 1;
	if (x0 < 0) x0 = 0;
	if (y0 < 0) y0 = 0;
	if (x1 >= g_w) x1 = g_w - 1;
	if (y1 >= g_h) y1 = g_h - 1;
	if (x0 > x1 || y0 > y1)
		return;

	r2 = (u32)(r * 2);
	inner = r2 > 2u ? r2 - 2u : 0u;
	outer = r2 + 2u;

	for (y = y0; y <= y1; y++) {
		int dy = (y - cy) * 2;
		u32 dy2 = (u32)(dy * dy);
		u32 *dst = gfx_row_ptr(y);

		for (x = x0; x <= x1; x++) {
			int dx = (x - cx) * 2;
			u32 d2 = (u32)(dx * dx) + dy2;

			if (d2 <= inner * inner) {
				dst[x] = 0xFF000000u | color;
			} else if (d2 < outer * outer) {
				u32 dist = isqrt32(d2 * 16u);
				if (dist < outer * 4u) {
					u8 a = dist <= inner * 4u ? 255u :
					       (u8)(((outer * 4u - dist) * 255u) / ((outer - inner) * 4u));
					dst[x] = gfx_blend_color(dst[x], color, a);
				}
			}
		}
	}

	gfx_mark_dirty(y0, y1 + 1);
}

void gfx_draw_circle(int cx, int cy, int r, int thick, u32 color)
{
	int x0, x1, y0, y1, y, x;
	int ir;
	u32 or2, oin, oout, ir2, iin, iout;

	if (r <= 0 || thick <= 0)
		return;
	if (thick >= r) {
		gfx_fill_circle(cx, cy, r, color);
		return;
	}
	if (g_bpp != 4u) {
		gfx_stroke_rrect(cx - r, cy - r, r * 2, r * 2, 0, thick, color);
		return;
	}

	ir = r - thick;
	x0 = cx - r - 1;
	x1 = cx + r + 1;
	y0 = cy - r - 1;
	y1 = cy + r + 1;
	if (x0 < 0) x0 = 0;
	if (y0 < 0) y0 = 0;
	if (x1 >= g_w) x1 = g_w - 1;
	if (y1 >= g_h) y1 = g_h - 1;
	if (x0 > x1 || y0 > y1)
		return;

	or2 = (u32)(r * 2);
	oin = or2 > 2u ? or2 - 2u : 0u;
	oout = or2 + 2u;
	ir2 = (u32)(ir * 2);
	iin = ir2 > 2u ? ir2 - 2u : 0u;
	iout = ir2 + 2u;

	for (y = y0; y <= y1; y++) {
		int dy = (y - cy) * 2;
		u32 dy2 = (u32)(dy * dy);
		u32 *dst = gfx_row_ptr(y);

		for (x = x0; x <= x1; x++) {
			int dx = (x - cx) * 2;
			u32 d2 = (u32)(dx * dx) + dy2;
			u8 oa, ia;

			if (d2 >= oout * oout || d2 <= iin * iin)
				continue;

			if (d2 <= oin * oin) {
				oa = 255u;
			} else {
				u32 dist = isqrt32(d2 * 16u);
				oa = dist >= oout * 4u ? 0u :
				     (u8)(((oout * 4u - dist) * 255u) / ((oout - oin) * 4u));
			}

			if (d2 >= iout * iout) {
				ia = 0u;
			} else {
				u32 dist = isqrt32(d2 * 16u);
				ia = dist <= iin * 4u ? 255u :
				     (u8)(((iout * 4u - dist) * 255u) / ((iout - iin) * 4u));
			}

			if (oa > ia)
				dst[x] = gfx_blend_color(dst[x], color, (u8)(oa - ia));
		}
	}

	gfx_mark_dirty(y0, y1 + 1);
}

void gfx_draw_capsule(int x0, int y0, int x1, int y1, int r, u32 color)
{
	int dx = x1 - x0;
	int dy = y1 - y0;
	int adx = dx < 0 ? -dx : dx;
	int ady = dy < 0 ? -dy : dy;
	int step = r / 2;
	int n, i;

	if (r < 1)
		r = 1;
	if (step < 1)
		step = 1;
	n = (adx > ady ? adx : ady) / step;
	if (n < 1) {
		gfx_fill_circle(x0, y0, r, color);
		return;
	}

	for (i = 0; i <= n; i++)
		gfx_fill_circle(x0 + (dx * i) / n, y0 + (dy * i) / n, r, color);
}

void gfx_draw_line(int x0, int y0, int x1, int y1, int thick, u32 color)
{
	int r = thick / 2;

	if (r < 1)
		r = 1;
	gfx_draw_capsule(x0, y0, x1, y1, r, color);
}

int gfx_text_width(int scale, const char *s)
{
	if (!s || scale < 1)
		return 0;
	return (int)strlen(s) * 8 * scale;
}

static void draw_glyph32(int x, int y, int scale, u32 fg, unsigned char ch)
{
	const unsigned char *font = video_font_data();
	const unsigned char *glyph;
	int row, col, dy, dx;
	u32 fg32 = 0xFF000000u | (fg & 0x00FFFFFFu);
	int gy0 = g_h, gy1 = 0;

	if (!font || x >= g_w || y >= g_h ||
	    x + 8 * scale <= 0 || y + 16 * scale <= 0)
		return;

	glyph = font + (unsigned int)ch * 16u;
	for (row = 0; row < 16; row++) {
		unsigned char bits = glyph[row];
		if (!bits)
			continue;

		for (dy = 0; dy < scale; dy++) {
			int py = y + row * scale + dy;
			u32 *dst;

			if (py < 0 || py >= g_h)
				continue;
			if (py < gy0) gy0 = py;
			if (py + 1 > gy1) gy1 = py + 1;

			dst = gfx_row_ptr(py);
			for (col = 0; col < 8; col++) {
				int px0;
				if (!(bits & (0x80u >> col)))
					continue;
				px0 = x + col * scale;
				if (px0 >= 0 && px0 + scale <= g_w) {
					for (dx = 0; dx < scale; dx++)
						dst[px0 + dx] = fg32;
				} else {
					for (dx = 0; dx < scale; dx++) {
						int px = px0 + dx;
						if (px >= 0 && px < g_w)
							dst[px] = fg32;
					}
				}
			}
		}
	}

	if (gy0 < gy1)
		gfx_mark_dirty(gy0, gy1);
}

void gfx_draw_text(int x, int y, int scale, u32 fg, const char *s)
{
	int i;

	if (!s || scale < 1)
		return;
	if (g_bpp != 4u) {
		video_draw_text_transparent(x, y, scale, fg, s);
		gfx_mark_dirty(y, y + 16 * scale);
		return;
	}

	for (i = 0; s[i]; i++)
		draw_glyph32(x + i * 8 * scale, y, scale, fg, (unsigned char)s[i]);
}

void gfx_draw_text_shadow(int x, int y, int scale, u32 fg, const char *s)
{
	int off = scale >= 3 ? 2 : 1;

	gfx_draw_text(x + off, y + off, scale, 0x050810, s);
	gfx_draw_text(x, y, scale, fg, s);
}

void gfx_draw_text_center(int cx, int y, int scale, u32 fg, const char *s)
{
	gfx_draw_text(cx - gfx_text_width(scale, s) / 2, y, scale, fg, s);
}

void gfx_draw_text_right(int rx, int y, int scale, u32 fg, const char *s)
{
	gfx_draw_text(rx - gfx_text_width(scale, s), y, scale, fg, s);
}

void gfx_draw_text_clip(int x, int y, int max_w, int scale, u32 fg, const char *s)
{
	char buf[96];
	int cw = 8 * scale;
	int max_ch, len;

	if (!s || scale < 1 || max_w < cw)
		return;
	max_ch = max_w / cw;
	if (max_ch >= (int)sizeof(buf))
		max_ch = (int)sizeof(buf) - 1;
	len = (int)strlen(s);
	if (len <= max_ch) {
		gfx_draw_text(x, y, scale, fg, s);
		return;
	}
	if (max_ch <= 2) {
		memcpy(buf, s, (size_t)max_ch);
		buf[max_ch] = '\0';
	} else {
		memcpy(buf, s, (size_t)(max_ch - 2));
		buf[max_ch - 2] = '.';
		buf[max_ch - 1] = '.';
		buf[max_ch] = '\0';
	}
	gfx_draw_text(x, y, scale, fg, buf);
}

void gfx_draw_card(const struct nova_rect *r, int radius, int selected, int pressed)
{
	const struct nova_theme *t = gfx_theme();
	u32 top, bot, border;

	if (pressed) {
		top = t->accent_glow;
		bot = t->surface_sel;
		border = t->accent;
	} else if (selected) {
		top = t->surface_sel;
		bot = t->surface;
		border = t->accent;
	} else {
		top = t->surface_hi;
		bot = t->surface;
		border = t->border;
	}

	gfx_draw_shadow(r->x, r->y, r->w, r->h, radius, selected ? 6 : 4);
	gfx_fill_rrect_vgrad(r->x, r->y, r->w, r->h, radius, top, bot);
	gfx_stroke_rrect(r->x, r->y, r->w, r->h, radius, selected ? 2 : 1, border);
}

void gfx_draw_button(const struct nova_rect *r, const char *label, int scale,
		     int pressed, int accent, int disabled)
{
	const struct nova_theme *t = gfx_theme();
	int rad = r->h >= 90 ? 22 : (r->h >= 60 ? 16 : 12);
	u32 top, bot, border, fg;

	if (disabled) {
		top = t->surface;
		bot = t->bg_bot;
		border = t->border;
		fg = t->border_hi;
	} else if (pressed) {
		top = t->accent;
		bot = t->accent_dim;
		border = t->text;
		fg = t->bg_top;
	} else if (accent) {
		top = t->accent_glow;
		bot = t->surface_sel;
		border = t->accent;
		fg = t->text;
	} else {
		top = t->surface_hi;
		bot = t->surface;
		border = t->border_hi;
		fg = t->text;
	}

	gfx_fill_rrect_vgrad(r->x, r->y, r->w, r->h, rad, top, bot);
	gfx_stroke_rrect(r->x, r->y, r->w, r->h, rad, accent || pressed ? 2 : 1, border);
	if (label)
		gfx_draw_text_center(r->x + r->w / 2,
				     r->y + (r->h - 16 * scale) / 2,
				     scale, fg, label);
}

void gfx_draw_pill(int x, int y, int w, int h, u32 bg, u32 fg, const char *label, int scale)
{
	gfx_fill_rrect(x, y, w, h, h / 2, bg);
	if (label)
		gfx_draw_text_center(x + w / 2, y + (h - 16 * scale) / 2, scale, fg, label);
}

void gfx_draw_progress(int x, int y, int w, int h, int pct, u32 track, u32 fill)
{
	int fw;

	if (pct < 0) pct = 0;
	if (pct > 100) pct = 100;

	gfx_fill_rrect(x, y, w, h, h / 2, track);
	fw = (w * pct) / 100;
	if (fw > 0) {
		if (fw < h)
			fw = h;
		if (fw > w)
			fw = w;
		gfx_fill_rrect(x, y, fw, h, h / 2, fill);
	}
}

void gfx_draw_toggle(int x, int y, int w, int h, int on)
{
	const struct nova_theme *t = gfx_theme();
	int kr = (h - 10) / 2;
	int kx = on ? (x + w - kr - 5) : (x + kr + 5);

	gfx_fill_rrect(x, y, w, h, h / 2, on ? t->accent : t->border);
	gfx_fill_circle(kx, y + h / 2, kr, on ? t->bg_top : t->text_dim);
}

void gfx_draw_slider(int x, int y, int w, int h, int pct)
{
	const struct nova_theme *t = gfx_theme();
	int tr_h = h >= 80 ? 18 : 12;
	int tr_y = y + (h - tr_h) / 2;
	int kr = h / 2 - 4;
	int kx;

	if (pct < 0) pct = 0;
	if (pct > 100) pct = 100;
	if (kr < 12) kr = 12;

	gfx_draw_progress(x, tr_y, w, tr_h, pct, t->border, t->accent);
	kx = x + kr + ((w - 2 * kr) * pct) / 100;
	gfx_fill_circle(kx, y + h / 2, kr + 3, t->accent_glow);
	gfx_fill_circle(kx, y + h / 2, kr, t->text);
	gfx_fill_circle(kx, y + h / 2, kr / 2, t->accent);
}

void gfx_draw_icon(int icon, int cx, int cy, int sz, u32 color)
{
	int r = sz / 2;
	int s = sz / 4;
	int t = sz >= 48 ? 4 : 3;

	switch (icon) {
	case ICON_FASTBOOT:
		gfx_draw_line(cx + s / 2, cy - r + 2, cx - s, cy + 2, t, color);
		gfx_draw_line(cx - s, cy + 2, cx + s, cy + 2, t, color);
		gfx_draw_line(cx + s, cy + 2, cx - s / 2, cy + r - 2, t, color);
		break;

	case ICON_SYSTEM:
		gfx_draw_circle(cx, cy, r - 2, t, color);
		gfx_draw_line(cx - s / 2, cy - s, cx + s, cy, t, color);
		gfx_draw_line(cx + s, cy, cx - s / 2, cy + s, t, color);
		gfx_draw_line(cx - s / 2, cy - s, cx - s / 2, cy + s, t, color);
		break;

	case ICON_RECOVERY:
		gfx_stroke_rrect(cx - r + 4, cy - r + 4, sz - 8, sz - 8, 8, t, color);
		gfx_fill_rect(cx - s, cy - t / 2, s * 2, t, color);
		gfx_fill_rect(cx - t / 2, cy - s, t, s * 2, color);
		break;

	case ICON_DOWNLOAD:
		gfx_draw_line(cx, cy - r + 4, cx, cy + s - 2, t, color);
		gfx_draw_line(cx - s, cy, cx, cy + s, t, color);
		gfx_draw_line(cx + s, cy, cx, cy + s, t, color);
		gfx_draw_line(cx - r + 6, cy + r - 4, cx + r - 6, cy + r - 4, t, color);
		gfx_draw_line(cx - r + 6, cy + s + 1, cx - r + 6, cy + r - 4, t, color);
		gfx_draw_line(cx + r - 6, cy + s + 1, cx + r - 6, cy + r - 4, t, color);
		break;

	case ICON_NOVAOS:
		gfx_fill_rrect(cx - r + 4, cy - r + 4, r - 7, r - 7, 4, color);
		gfx_fill_rrect(cx + 3, cy - r + 4, r - 7, r - 7, 4, color);
		gfx_fill_rrect(cx - r + 4, cy + 3, r - 7, r - 7, 4, color);
		gfx_stroke_rrect(cx + 3, cy + 3, r - 7, r - 7, 4, 3, color);
		break;

	case ICON_INFO:
		gfx_draw_circle(cx, cy, r - 2, t, color);
		gfx_fill_circle(cx, cy - s, t, color);
		gfx_fill_rrect(cx - t / 2, cy - 2, t, s + 6, 2, color);
		break;

	case ICON_STORAGE:
		gfx_stroke_rrect(cx - r + 4, cy - r + 4, sz - 8, r - 4, 6, t, color);
		gfx_stroke_rrect(cx - r + 4, cy + 2, sz - 8, r - 6, 6, t, color);
		gfx_fill_circle(cx + r - 12, cy - r / 2 + 2, 3, color);
		gfx_fill_circle(cx + r - 12, cy + r / 2 - 1, 3, color);
		break;

	case ICON_LOGS:
		gfx_stroke_rrect(cx - r + 2, cy - r + 6, sz - 4, sz - 12, 6, t, color);
		gfx_draw_line(cx - s - 2, cy - 5, cx - 2, cy + 1, 3, color);
		gfx_draw_line(cx - 2, cy + 1, cx - s - 2, cy + 7, 3, color);
		gfx_fill_rect(cx + 4, cy + 5, s + 2, 3, color);
		break;

	case ICON_DIAG:
		gfx_stroke_rrect(cx - r + 2, cy - r + 6, sz - 4, sz - 12, 6, t, color);
		gfx_draw_line(cx - r + 8, cy + 2, cx - 8, cy + 2, 3, color);
		gfx_draw_line(cx - 8, cy + 2, cx - 2, cy - s, 3, color);
		gfx_draw_line(cx - 2, cy - s, cx + 4, cy + s, 3, color);
		gfx_draw_line(cx + 4, cy + s, cx + 10, cy + 2, 3, color);
		gfx_draw_line(cx + 10, cy + 2, cx + r - 8, cy + 2, 3, color);
		break;

	case ICON_CLOCK:
		gfx_draw_circle(cx, cy, r - 2, t, color);
		gfx_draw_line(cx, cy, cx, cy - r / 2 - 2, 3, color);
		gfx_draw_line(cx, cy, cx + r / 2 - 2, cy + 4, 3, color);
		gfx_fill_circle(cx, cy, 3, color);
		break;

	case ICON_CALC:
		gfx_stroke_rrect(cx - r + 4, cy - r + 2, sz - 8, sz - 4, 6, t, color);
		gfx_fill_rect(cx - s - 2, cy - r + 10, s * 2 + 4, 6, color);
		gfx_fill_circle(cx - s / 2 - 2, cy + 2, 3, color);
		gfx_fill_circle(cx + s / 2 + 2, cy + 2, 3, color);
		gfx_fill_circle(cx - s / 2 - 2, cy + s + 2, 3, color);
		gfx_fill_circle(cx + s / 2 + 2, cy + s + 2, 3, color);
		break;

	case ICON_PAINT:
		gfx_draw_circle(cx, cy, r - 3, t, color);
		gfx_fill_circle(cx - s / 2, cy - s / 2, 4, color);
		gfx_fill_circle(cx + s / 2, cy - s / 2, 4, color);
		gfx_fill_circle(cx - s / 2, cy + s / 2, 4, color);
		gfx_fill_circle(cx + s / 2, cy + s / 2, 5, color);
		break;

	case ICON_SNAKE:
		gfx_fill_rrect(cx - r + 4, cy - s - 4, sz - 12, 8, 4, color);
		gfx_fill_rrect(cx + r - 12, cy - s - 4, 8, s + 8, 4, color);
		gfx_fill_rrect(cx - r + 8, cy, sz - 12, 8, 4, color);
		gfx_fill_rrect(cx - r + 8, cy, 8, s + 6, 4, color);
		gfx_fill_circle(cx + r - 8, cy + s + 4, 5, 0xFF4757);
		break;

	case ICON_PACMAN: {
		int yk, xk;
		int pr = r - 3;

		for (yk = -pr; yk <= pr; yk++) {
			int ay = yk < 0 ? -yk : yk;
			for (xk = -pr; xk <= pr; xk++) {
				if (xk * xk + yk * yk <= pr * pr) {
					if (xk > 0 && ay * 10 < xk * 7)
						continue;
					gfx_put_pixel(cx - 3 + xk, cy + yk, 0xFACC15);
				}
			}
		}
		gfx_fill_circle(cx - 2, cy - pr / 2, 3, 0x0F172A);
		gfx_fill_circle(cx + pr / 2 + 2, cy, 4, 0xFFFFFF);
		gfx_fill_circle(cx + pr + 4, cy, 3, 0x38BDF8);
		break;
	}

	case ICON_2048:
		gfx_fill_rrect(cx - r + 4, cy - r + 4, r - 6, r - 6, 5, 0xFFF7ED);
		gfx_fill_rrect(cx + 2, cy - r + 4, r - 6, r - 6, 5, 0xFDE047);
		gfx_fill_rrect(cx - r + 4, cy + 2, r - 6, r - 6, 5, 0xFB923C);
		gfx_fill_rrect(cx + 2, cy + 2, r - 6, r - 6, 5, 0xFFFFFF);
		break;

	case ICON_SECURITY:
	case ICON_LOCK:
		gfx_draw_circle(cx, cy - s / 2 - 2, s, t, color);
		gfx_fill_rrect(cx - r + 6, cy - 2, sz - 12, r + 2, 6, color);
		gfx_fill_circle(cx, cy + s / 2 + 2, 4, 0x0B1324);
		break;

	case ICON_SETTINGS:
		gfx_fill_rect(cx - r + 4, cy - s - 2, sz - 8, 4, color);
		gfx_fill_rect(cx - r + 4, cy - 2, sz - 8, 4, color);
		gfx_fill_rect(cx - r + 4, cy + s - 2, sz - 8, 4, color);
		gfx_fill_circle(cx - s / 2, cy - s, 6, color);
		gfx_fill_circle(cx + s / 2, cy, 6, color);
		gfx_fill_circle(cx - s / 2 + 2, cy + s, 6, color);
		break;

	case ICON_POWER: {
		int a;
		int pr = r - 4;

		for (a = 6; a <= 54; a++) {
			int x0 = cx + (gfx_sin60(a) * pr) / 1024;
			int y0 = cy + 2 - (gfx_cos60(a) * pr) / 1024;
			gfx_fill_circle(x0, y0, t / 2 + 1, color);
		}
		gfx_fill_rrect(cx - t / 2, cy - r + 1, t, r + 1, 2, color);
		break;
	}

	case ICON_REBOOT:
		gfx_draw_circle(cx, cy, r - 4, t, color);
		gfx_draw_line(cx + r - 8, cy - s, cx + r - 2, cy, 3, color);
		gfx_draw_line(cx + r - 12, cy - 2, cx + r - 2, cy, 3, color);
		break;

	case ICON_BACK:
		gfx_draw_line(cx + 6, cy - s, cx - 6, cy, t, color);
		gfx_draw_line(cx - 6, cy, cx + 6, cy + s, t, color);
		break;

	case ICON_CHEVRON:
		gfx_draw_line(cx - 5, cy - s, cx + 6, cy, t, color);
		gfx_draw_line(cx + 6, cy, cx - 5, cy + s, t, color);
		break;

	default:
		break;
	}
}

extern signed int fg_swocv_v;
extern void do_ptim_gauge(unsigned int *bat, signed int *cur);

static const unsigned short bat_ocv_profile[] = {
	43900, 43765, 43644, 43525, 43407, 43289, 43171, 43053, 42934, 42810,
	42688, 42567, 42442, 42323, 42204, 42080, 41961, 41849, 41731, 41613,
	41495, 41382, 41268, 41153, 41043, 40933, 40824, 40721, 40620, 40520,
	40419, 40317, 40216, 40115, 40019, 39930, 39846, 39760, 39667, 39575,
	39469, 39350, 39220, 39088, 38970, 38877, 38798, 38728, 38660, 38595,
	38536, 38486, 38435, 38384, 38334, 38286, 38244, 38202, 38160, 38124,
	38090, 38057, 38023, 37989, 37955, 37929, 37898, 37868, 37840, 37806,
	37763, 37729, 37689, 37647, 37605, 37562, 37520, 37478, 37443, 37409,
	37367, 37315, 37256, 37197, 37138, 37068, 36992, 36932, 36908, 36891,
	36874, 36851, 36801, 36656, 36341, 35821, 35103, 33994, 31915, 30740,
};

int nova_battery_percent(int mv)
{
	static unsigned int last_refresh_ms;
	unsigned int now_ms = (unsigned int)get_timer(0);
	int in10;
	int i;

	if (fg_swocv_v <= 30000 || (now_ms - last_refresh_ms) >= 2000) {
		unsigned int bat_vol = 0;
		signed int bat_cur = 0;

		do_ptim_gauge(&bat_vol, &bat_cur);
		if (bat_vol > 30000)
			fg_swocv_v = (signed int)bat_vol;
		last_refresh_ms = now_ms;
	}

	if (fg_swocv_v > 30000)
		in10 = fg_swocv_v;
	else if (mv > 0)
		in10 = mv * 10;
	else
		return -1;

	if (in10 >= bat_ocv_profile[0])
		return 100;

	for (i = 0; i < 99; i++) {
		int hi = bat_ocv_profile[i];
		int lo = bat_ocv_profile[i + 1];

		if (in10 <= hi && in10 >= lo) {
			int soc1000 = (100 - i) * 1000;

			if (hi > lo)
				soc1000 -= (hi - in10) * 1000 / (hi - lo);
			return soc1000 / 1000;
		}
	}
	return 0;
}

u32 nova_ram_total_mb(void)
{
	u64 total = 0;
	u32 i;

	if (!g_boot_arg)
		return 0;

	for (i = 0; i < g_boot_arg->dram_rank_num && i < 4; i++)
		total += g_boot_arg->dram_rank_size[i];

	if (!total) {
		for (i = 0; i < g_boot_arg->orig_dram_info.rank_num && i < 4; i++)
			total += g_boot_arg->orig_dram_info.rank_info[i].size;
	}

	return (u32)(total >> 20);
}

u32 nova_uptime_s(void)
{
	return (u32)(get_timer(0) / 1000);
}

void nova_fmt_hms(char *buf, int len, u32 s)
{
	snprintf(buf, len, "%02u:%02u:%02u", (unsigned)(s / 3600u),
		 (unsigned)((s / 60u) % 60u), (unsigned)(s % 60u));
}

void nova_fmt_size(char *buf, int len, u64 b)
{
	if (b >= (1ULL << 30))
		snprintf(buf, len, "%u.%u GB", (unsigned)(b >> 30),
			 (unsigned)(((b * 10ULL) >> 30) % 10ULL));
	else if (b >= (1ULL << 20))
		snprintf(buf, len, "%u MB", (unsigned)(b >> 20));
	else if (b >= (1ULL << 10))
		snprintf(buf, len, "%u KB", (unsigned)(b >> 10));
	else
		snprintf(buf, len, "%u B", (unsigned)b);
}

void gfx_draw_status_bar(const char *title, int touch_ok)
{
	const struct nova_theme *t = gfx_theme();
	struct rtc_time tm;
	char clk[16];
	char bat[16];
	int hi = gfx_is_fhd();
	int sbh = NOVA_STATUS_BAR_H;
	int sc = hi ? 3 : 2;
	int ty = (sbh - 16 * sc) / 2;
	int mv, pct, chg;
	int bx, by, bw, bh, tip_w, fill_w;
	u32 bat_col;

	gfx_fill_rect(0, 0, g_w, sbh, t->bar_bg);
	gfx_fill_rect(0, sbh - (hi ? 2 : 1), g_w, hi ? 2 : 1, t->border);

	memset(&tm, 0, sizeof(tm));
	rtc_get_time(&tm);
	if (tm.tm_year >= 2000 && tm.tm_hour < 24 && tm.tm_min < 60) {
		snprintf(clk, sizeof(clk), "%02u:%02u",
			 (unsigned)tm.tm_hour, (unsigned)tm.tm_min);
	} else {
		u32 up = nova_uptime_s();
		snprintf(clk, sizeof(clk), "%02u:%02u",
			 (unsigned)((up / 60u) % 60u), (unsigned)(up % 60u));
	}
	gfx_draw_text(hi ? 36 : 24, ty, sc, t->text, clk);

	if (lockstore_enabled())
		gfx_fill_circle(hi ? 176 : 122, sbh / 2, hi ? 8 : 6, t->ok);

	if (title) {
		if (hi) {
			int tx = lockstore_enabled() ? 198 : 182;
			gfx_draw_text_clip(tx, (sbh - 32) / 2, 290, 2, t->text_dim, title);
		} else {
			gfx_draw_text_center(g_w / 2, 16, 2, t->text_dim, title);
		}
	}

	mv = get_bat_volt(1);
	pct = nova_battery_percent(mv);
	chg = (pmic_chrdet_status() == KAL_TRUE);

	bw = hi ? 62 : 44;
	bh = hi ? 30 : 22;
	tip_w = hi ? 6 : 4;
	bx = g_w - (hi ? 36 : 24) - bw - tip_w;
	by = (sbh - bh) / 2;

	if (pct < 0)
		pct = 50;
	bat_col = chg ? t->ok : (pct <= 15 ? t->danger : (pct <= 30 ? t->warn : t->accent));

	gfx_stroke_rrect(bx, by, bw, bh, hi ? 7 : 5, hi ? 3 : 2, t->text_dim);
	gfx_fill_rect(bx + bw, by + (hi ? 8 : 6), tip_w, bh - (hi ? 16 : 12), t->text_dim);
	fill_w = ((bw - (hi ? 12 : 8)) * pct) / 100;
	if (fill_w < (hi ? 4 : 3) && pct > 0)
		fill_w = hi ? 4 : 3;
	if (fill_w > 0)
		gfx_fill_rrect(bx + (hi ? 6 : 4), by + (hi ? 6 : 4),
			       fill_w, bh - (hi ? 12 : 8), hi ? 3 : 2, bat_col);

	snprintf(bat, sizeof(bat), "%d%%%s", pct, chg ? "+" : "");
	gfx_draw_text_right(bx - (hi ? 16 : 12), ty, sc, chg ? t->ok : t->text, bat);

	if (touch_ok)
		gfx_fill_circle(bx - (hi ? 16 : 12) - gfx_text_width(sc, bat) - (hi ? 22 : 18),
				sbh / 2, hi ? 7 : 5, t->accent);
}

void gfx_draw_app_header(const char *title, struct nova_rect *back_btn, int touch_ok)
{
	const struct nova_theme *t = gfx_theme();
	int hi = gfx_is_fhd();
	int hy = NOVA_STATUS_BAR_H + (hi ? 22 : 16);

	gfx_clear_bg();
	gfx_draw_status_bar(NULL, touch_ok);

	back_btn->x = hi ? 36 : 24;
	back_btn->y = hy;
	back_btn->w = hi ? 196 : 136;
	back_btn->h = hi ? 76 : 58;
	gfx_draw_button(back_btn, NULL, hi ? 3 : 2, 0, 0, 0);
	gfx_draw_icon(ICON_BACK, back_btn->x + (hi ? 42 : 30),
		      back_btn->y + back_btn->h / 2, hi ? 30 : 24, t->accent);
	gfx_draw_text(back_btn->x + (hi ? 70 : 50),
		      back_btn->y + (back_btn->h - (hi ? 48 : 32)) / 2,
		      hi ? 3 : 2, t->text, "BACK");

	if (hi) {
		gfx_draw_text_center(g_w / 2, hy + 6, 4, t->accent, title);
		gfx_fill_hgrad(36, hy + 96, g_w - 72, 3, t->accent, t->border);
	} else {
		gfx_draw_text_center(g_w / 2 + 46, hy + 6, 3, t->accent, title);
		gfx_fill_hgrad(24, hy + 72, g_w - 48, 2, t->accent, t->border);
	}
}
