#ifndef NOVALK_GFX_H
#define NOVALK_GFX_H

#include <platform/mt_typedefs.h>

struct nova_rect {
	int x, y, w, h;
};

struct nova_theme {
	const char *name;
	u32 bg_top;
	u32 bg_bot;
	u32 bar_bg;
	u32 surface;
	u32 surface_hi;
	u32 surface_sel;
	u32 border;
	u32 border_hi;
	u32 accent;
	u32 accent_dim;
	u32 accent_glow;
	u32 text;
	u32 text_dim;
	u32 ok;
	u32 warn;
	u32 danger;
};

enum nova_icon {
	ICON_NONE = 0,
	ICON_FASTBOOT,
	ICON_SYSTEM,
	ICON_RECOVERY,
	ICON_DOWNLOAD,
	ICON_NOVAOS,
	ICON_INFO,
	ICON_STORAGE,
	ICON_LOGS,
	ICON_DIAG,
	ICON_CLOCK,
	ICON_CALC,
	ICON_PAINT,
	ICON_SNAKE,
	ICON_PACMAN,
	ICON_2048,
	ICON_SECURITY,
	ICON_SETTINGS,
	ICON_POWER,
	ICON_BACK,
	ICON_REBOOT,
	ICON_BATTERY,
	ICON_LOCK,
	ICON_CHEVRON
};

#define NOVA_STATUS_BAR_H	(gfx_status_bar_h())

int  gfx_init(int use_backbuffer);
void gfx_shutdown(void);
int  gfx_width(void);
int  gfx_height(void);
int  gfx_is_fhd(void);
int  gfx_status_bar_h(void);

const struct nova_theme *gfx_theme(void);
const struct nova_theme *gfx_theme_by_id(int id);
void gfx_set_theme(int id);
int  gfx_get_theme_id(void);

void gfx_mark_dirty(int y0, int y1);
void gfx_present(void);
void gfx_present_full(void);
void gfx_transition_slide(int dir);

u32  gfx_blend_color(u32 dst, u32 src, u8 alpha);
u32  gfx_lerp_color(u32 a, u32 b, int num, int den);

void gfx_put_pixel(int x, int y, u32 color);
void gfx_blend_pixel(int x, int y, u32 color, u8 alpha);

void gfx_fill_rect(int x, int y, int w, int h, u32 color);
void gfx_fill_rect_alpha(int x, int y, int w, int h, u32 color, u8 alpha);
void gfx_fill_vgrad(int x, int y, int w, int h, u32 c_top, u32 c_bot);
void gfx_fill_hgrad(int x, int y, int w, int h, u32 c_left, u32 c_right);
void gfx_clear_bg(void);
void gfx_draw_wallpaper(void);
void gfx_draw_wallpaper_region(int y0, int y1);
void gfx_draw_glass_panel(const struct nova_rect *r, int radius, u8 fill_alpha, int highlighted);
void gfx_draw_app_icon(int x, int y, int sz, int icon, u32 c_top, u32 c_bot, int pressed);

void gfx_fill_rrect(int x, int y, int w, int h, int r, u32 color);
void gfx_fill_rrect_alpha(int x, int y, int w, int h, int r, u32 color, u8 alpha);
void gfx_fill_rrect_vgrad(int x, int y, int w, int h, int r, u32 c_top, u32 c_bot);
void gfx_stroke_rrect(int x, int y, int w, int h, int r, int thick, u32 color);
void gfx_draw_shadow(int x, int y, int w, int h, int r, int spread);

void gfx_fill_circle(int cx, int cy, int r, u32 color);
void gfx_draw_circle(int cx, int cy, int r, int thick, u32 color);
void gfx_draw_capsule(int x0, int y0, int x1, int y1, int r, u32 color);
void gfx_draw_line(int x0, int y0, int x1, int y1, int thick, u32 color);

int  gfx_text_width(int scale, const char *s);
void gfx_draw_text(int x, int y, int scale, u32 fg, const char *s);
void gfx_draw_text_shadow(int x, int y, int scale, u32 fg, const char *s);
void gfx_draw_text_center(int cx, int y, int scale, u32 fg, const char *s);
void gfx_draw_text_right(int rx, int y, int scale, u32 fg, const char *s);
void gfx_draw_text_clip(int x, int y, int max_w, int scale, u32 fg, const char *s);

void gfx_draw_card(const struct nova_rect *r, int radius, int selected, int pressed);
void gfx_draw_button(const struct nova_rect *r, const char *label, int scale,
		     int pressed, int accent, int disabled);
void gfx_draw_pill(int x, int y, int w, int h, u32 bg, u32 fg, const char *label, int scale);
void gfx_draw_progress(int x, int y, int w, int h, int pct, u32 track, u32 fill);
void gfx_draw_toggle(int x, int y, int w, int h, int on);
void gfx_draw_slider(int x, int y, int w, int h, int pct);

void gfx_draw_icon(int icon, int cx, int cy, int sz, u32 color);
void gfx_draw_status_bar(const char *title, int touch_ok);
void gfx_draw_app_header(const char *title, struct nova_rect *back_btn, int touch_ok);

int  gfx_sin60(int idx);
int  gfx_cos60(int idx);
int  nova_inside(const struct nova_rect *r, int x, int y);
int  nova_battery_percent(int mv);
u32  nova_ram_total_mb(void);
u32  nova_uptime_s(void);
void nova_fmt_hms(char *buf, int len, u32 s);
void nova_fmt_size(char *buf, int len, u64 b);

#endif
