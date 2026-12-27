#include <string.h>
#include <printf.h>
#include <sys/types.h>
#include <platform/mt_typedefs.h>
#include <platform/boot_mode.h>
#include <platform/mt_leds.h>
#include <platform/mt_gpt.h>
#include <platform/mt_rtc.h>
#include <platform/timer.h>
#include <boot_menu.h>
#include "lock_store.h"
#include "nova_gfx.h"
#include "nova_input.h"
#include "nova_apps.h"

extern int get_bat_volt(int times);
extern kal_bool pmic_chrdet_status(void);

struct launcher_app {
	const char *name;
	int icon;
	u32 c_top;
	u32 c_bot;
	void (*run)(int touch_ok);
};

static const struct launcher_app g_apps[11] = {
	{ "Info",     ICON_INFO,     0x2563EB, 0x06B6D4, nova_app_info },
	{ "Storage",  ICON_STORAGE,  0xF59E0B, 0xEA580C, nova_app_storage },
	{ "Logs",     ICON_LOGS,     0x1E293B, 0x0F766E, nova_app_logs },
	{ "Clock",    ICON_CLOCK,    0x4F46E5, 0x1E1B4B, nova_app_clock },
	{ "Calc",     ICON_CALC,     0x475569, 0x1E293B, nova_app_calc },
	{ "Paint",    ICON_PAINT,    0xEC4899, 0xF97316, nova_app_paint },
	{ "Diag",     ICON_DIAG,     0x0D9488, 0x10B981, nova_app_diag },
	{ "Pac-Man",  ICON_PACMAN,   0x1E293B, 0x0F172A, novalk_pacman_play },
	{ "Snake",    ICON_SNAKE,    0x22C55E, 0x15803D, novalk_snake_play },
	{ "2048",     ICON_2048,     0xF59E0B, 0xEF4444, nova_app_2048 },
	{ "Security", ICON_SECURITY, 0x10B981, 0x047857, novalk_lock_settings },
};

struct dock_app {
	const char *name;
	int icon;
	u32 c_top;
	u32 c_bot;
};

static const struct dock_app g_dock[4] = {
	{ "Menu",     ICON_BACK,     0x06B6D4, 0x1D4ED8 },
	{ "Settings", ICON_SETTINGS, 0x64748B, 0x334155 },
	{ "Android",  ICON_SYSTEM,   0x22C55E, 0x059669 },
	{ "Power",    ICON_POWER,    0xEF4444, 0xB91C1C },
};

#define GRID_COLS	4
#define GRID_APPS	11

static int W, H, HI;
static struct nova_rect g_hero_r;
static struct nova_rect g_qbar_r;
static struct nova_rect g_bl_dn, g_bl_up, g_th_btn;
static struct nova_rect g_tile[GRID_APPS];
static struct nova_rect g_dock_r;
static struct nova_rect g_dock_btn[4];

static void launcher_layout(void)
{
	int mx, icon_sz, hgap, row_h, grid_y0, i;
	int dw, dgap;

	W = gfx_width();
	H = gfx_height();
	HI = gfx_is_fhd();

	if (HI) {
		g_hero_r.x = 40;
		g_hero_r.y = NOVA_STATUS_BAR_H + 28;
		g_hero_r.w = W - 80;
		g_hero_r.h = 296;

		g_qbar_r.x = 40;
		g_qbar_r.y = g_hero_r.y + g_hero_r.h + 26;
		g_qbar_r.w = W - 80;
		g_qbar_r.h = 96;

		g_th_btn.w = 72; g_th_btn.h = 72;
		g_th_btn.x = g_qbar_r.x + g_qbar_r.w - 92;
		g_th_btn.y = g_qbar_r.y + 12;

		g_bl_up.w = 76; g_bl_up.h = 68;
		g_bl_up.x = g_th_btn.x - 96;
		g_bl_up.y = g_qbar_r.y + 14;

		g_bl_dn.w = 76; g_bl_dn.h = 68;
		g_bl_dn.x = g_bl_up.x - 210;
		g_bl_dn.y = g_qbar_r.y + 14;

		mx = 52;
		icon_sz = 176;
		row_h = 326;
		grid_y0 = g_qbar_r.y + g_qbar_r.h + 68;
		dw = 156;

		g_dock_r.x = 40;
		g_dock_r.y = H - 440;
		g_dock_r.w = W - 80;
		g_dock_r.h = 276;
	} else {
		g_hero_r.x = 26;
		g_hero_r.y = NOVA_STATUS_BAR_H + 20;
		g_hero_r.w = W - 52;
		g_hero_r.h = 212;

		g_qbar_r.x = 26;
		g_qbar_r.y = g_hero_r.y + g_hero_r.h + 16;
		g_qbar_r.w = W - 52;
		g_qbar_r.h = 66;

		g_th_btn.w = 50; g_th_btn.h = 50;
		g_th_btn.x = g_qbar_r.x + g_qbar_r.w - 64;
		g_th_btn.y = g_qbar_r.y + 8;

		g_bl_up.w = 52; g_bl_up.h = 46;
		g_bl_up.x = g_th_btn.x - 66;
		g_bl_up.y = g_qbar_r.y + 10;

		g_bl_dn.w = 52; g_bl_dn.h = 46;
		g_bl_dn.x = g_bl_up.x - 144;
		g_bl_dn.y = g_qbar_r.y + 10;

		mx = 28;
		icon_sz = 124;
		row_h = 216;
		grid_y0 = g_qbar_r.y + g_qbar_r.h + 36;
		dw = 114;

		g_dock_r.x = 26;
		g_dock_r.y = H - 300;
		g_dock_r.w = W - 52;
		g_dock_r.h = 186;
	}

	hgap = (W - 2 * mx - GRID_COLS * icon_sz) / (GRID_COLS - 1);
	for (i = 0; i < GRID_APPS; i++) {
		int row = i / GRID_COLS;
		int col = i % GRID_COLS;
		int rem = GRID_APPS - row * GRID_COLS;
		int row_cols = rem < GRID_COLS ? rem : GRID_COLS;
		int row_w = row_cols * icon_sz + (row_cols - 1) * hgap;
		int rx0 = (W - row_w) / 2;

		g_tile[i].x = rx0 + col * (icon_sz + hgap);
		g_tile[i].y = grid_y0 + row * row_h;
		g_tile[i].w = icon_sz;
		g_tile[i].h = icon_sz;
	}

	dgap = (g_dock_r.w - 4 * dw) / 5;
	for (i = 0; i < 4; i++) {
		g_dock_btn[i].x = g_dock_r.x + dgap + i * (dw + dgap);
		g_dock_btn[i].y = g_dock_r.y + (HI ? 32 : 20);
		g_dock_btn[i].w = dw;
		g_dock_btn[i].h = dw;
	}
}

static void draw_hero_widget(void)
{
	const struct nova_theme *t = gfx_theme();
	struct rtc_time tm;
	char clk[16], sub[36], b[28];
	int mv = get_bat_volt(1);
	int pct = nova_battery_percent(mv);
	int chg = (pmic_chrdet_status() == KAL_TRUE);
	u32 ram = nova_ram_total_mb();

	gfx_draw_glass_panel(&g_hero_r, HI ? 44 : 34, 156, 0);

	memset(&tm, 0, sizeof(tm));
	rtc_get_time(&tm);
	if (tm.tm_year >= 2000 && tm.tm_hour < 24 && tm.tm_min < 60) {
		snprintf(clk, sizeof(clk), "%02u:%02u",
			 (unsigned)tm.tm_hour, (unsigned)tm.tm_min);
		snprintf(sub, sizeof(sub), "%04u-%02u-%02u  " NOVALK_DEVICE_SHORT,
			 (unsigned)tm.tm_year, (unsigned)tm.tm_mon, (unsigned)tm.tm_mday);
	} else {
		u32 up = nova_uptime_s();
		snprintf(clk, sizeof(clk), "%02u:%02u",
			 (unsigned)((up / 60u) % 60u), (unsigned)(up % 60u));
		snprintf(sub, sizeof(sub), NOVALK_DEVICE_SHORT "  -  " NOVALK_SOC_NAME);
	}

	if (pct < 0)
		pct = 0;

	if (HI) {
		int px = g_hero_r.x + g_hero_r.w - 344;
		int pw = 310;
		int ph = 62;

		gfx_draw_text_shadow(g_hero_r.x + 40, g_hero_r.y + 40, 8, 0xFFFFFF, clk);
		gfx_draw_text(g_hero_r.x + 40, g_hero_r.y + 204, 3, t->text_dim, sub);

		gfx_draw_pill(px, g_hero_r.y + 32, pw, ph,
			      t->accent_glow, t->accent, "NOVA OS 3.0", 3);

		snprintf(b, sizeof(b), "BAT %d%%%s", pct, chg ? "+" : "");
		gfx_draw_pill(px, g_hero_r.y + 116, pw, ph,
			      chg ? 0x0D4029 : 0x162238, chg ? t->ok : 0xFFFFFF, b, 3);

		snprintf(b, sizeof(b), "%u MB RAM", (unsigned)ram);
		gfx_draw_pill(px, g_hero_r.y + 200, pw, ph,
			      0x162238, t->text_dim, b, 3);
	} else {
		gfx_draw_text_shadow(g_hero_r.x + 28, g_hero_r.y + 24, 6, 0xFFFFFF, clk);
		gfx_draw_text(g_hero_r.x + 28, g_hero_r.y + 138, 2, t->text_dim, sub);

		gfx_draw_pill(g_hero_r.x + g_hero_r.w - 238, g_hero_r.y + 24, 212, 44,
			      t->accent_glow, t->accent, "NOVA OS 3.0", 2);

		snprintf(b, sizeof(b), "BAT %d%%%s", pct, chg ? "+" : "");
		gfx_draw_pill(g_hero_r.x + g_hero_r.w - 238, g_hero_r.y + 84, 212, 44,
			      chg ? 0x0D4029 : 0x162238, chg ? t->ok : 0xFFFFFF, b, 2);

		snprintf(b, sizeof(b), "%u MB RAM", (unsigned)ram);
		gfx_draw_pill(g_hero_r.x + g_hero_r.w - 238, g_hero_r.y + 144, 212, 44,
			      0x162238, t->text_dim, b, 2);
	}
}

static void draw_quick_bar(void)
{
	const struct nova_theme *t = gfx_theme();
	char up[20], line[36];
	int sc = HI ? 3 : 2;
	int ty = g_qbar_r.y + (g_qbar_r.h - 16 * sc) / 2;
	int cr = HI ? 28 : 20;

	gfx_draw_glass_panel(&g_qbar_r, HI ? 30 : 22, 145, 0);

	nova_fmt_hms(up, sizeof(up), nova_uptime_s());
	snprintf(line, sizeof(line), "UP %s", up);
	gfx_draw_text(g_qbar_r.x + (HI ? 32 : 22), ty, sc, 0xE2ECFF, line);

	gfx_draw_button(&g_bl_dn, "-", sc, 0, 0, 0);
	snprintf(line, sizeof(line), "%d%%", novalk_backlight_get_percent());
	gfx_draw_text_center((g_bl_dn.x + g_bl_dn.w + g_bl_up.x) / 2, ty, sc, 0xFFFFFF, line);
	gfx_draw_button(&g_bl_up, "+", sc, 0, 0, 0);

	gfx_fill_circle(g_th_btn.x + g_th_btn.w / 2, g_th_btn.y + g_th_btn.h / 2, cr, t->accent);
	gfx_draw_circle(g_th_btn.x + g_th_btn.w / 2, g_th_btn.y + g_th_btn.h / 2, cr,
			HI ? 3 : 2, 0xFFFFFF);
}

static void launcher_draw_top(int touch_ok)
{
	gfx_draw_wallpaper_region(NOVA_STATUS_BAR_H, g_qbar_r.y + g_qbar_r.h + 14);
	gfx_draw_status_bar("NOVA OS", touch_ok);
	draw_hero_widget();
	draw_quick_bar();
}

static void launcher_draw_all(int touch_ok, int android_armed, int pressed_grid,
			      int pressed_dock)
{
	const struct nova_theme *t = gfx_theme();
	int lbl_sc = HI ? 3 : 2;
	int i;

	gfx_draw_wallpaper();
	gfx_draw_status_bar("NOVA OS", touch_ok);

	draw_hero_widget();
	draw_quick_bar();

	for (i = 0; i < GRID_APPS; i++) {
		const struct nova_rect *r = &g_tile[i];

		gfx_draw_app_icon(r->x, r->y, r->w, g_apps[i].icon,
				  g_apps[i].c_top, g_apps[i].c_bot,
				  i == pressed_grid);
		gfx_draw_text_shadow(r->x + r->w / 2 - gfx_text_width(lbl_sc, g_apps[i].name) / 2,
				     r->y + r->h + (HI ? 18 : 14), lbl_sc, 0xFFFFFF, g_apps[i].name);
	}

	{
		int pw = gfx_text_width(lbl_sc, NOVALK_CREDIT_PREFIX);
		int nw = gfx_text_width(lbl_sc, NOVALK_CREDIT_NAME);
		int tot = pw + nw;
		int px = (W - tot) / 2;
		int ph = HI ? 72 : 52;
		int py = g_dock_r.y - (HI ? 104 : 72);

		gfx_fill_rrect_alpha(px - (HI ? 36 : 24), py - (HI ? 12 : 10),
				     tot + (HI ? 72 : 48), ph, ph / 2, 0x0B1324, 128);
		gfx_draw_text(px, py, lbl_sc, t->text_dim, NOVALK_CREDIT_PREFIX);
		gfx_draw_text(px + pw, py, lbl_sc, t->accent, NOVALK_CREDIT_NAME);
	}

	gfx_draw_glass_panel(&g_dock_r, HI ? 52 : 42, 152, 0);
	for (i = 0; i < 4; i++) {
		const struct nova_rect *b = &g_dock_btn[i];
		const char *lbl = (i == 2 && android_armed) ? "CONFIRM" : g_dock[i].name;
		u32 fg = (i == 2 && android_armed) ? t->ok : 0xFFFFFF;

		gfx_draw_app_icon(b->x, b->y, b->w, g_dock[i].icon,
				  g_dock[i].c_top, g_dock[i].c_bot,
				  (i == pressed_dock) || (i == 2 && android_armed));
		gfx_draw_text_shadow(b->x + b->w / 2 - gfx_text_width(lbl_sc, lbl) / 2,
				     b->y + b->h + (HI ? 18 : 12), lbl_sc, fg, lbl);
	}

	gfx_fill_rrect_alpha((W - (HI ? 320 : 220)) / 2, H - (HI ? 72 : 54),
			     HI ? 320 : 220, HI ? 10 : 8, HI ? 5 : 4, 0xFFFFFF, 165);
}

int novalk_os_run_ex(int touch_ok)
{
	struct novalk_prefs prefs;
	struct nova_input in;
	int android_armed = 0;
	ulong android_at = 0;
	ulong last_tick;
	int x = 0, y = 0, touching, i;

	if (gfx_init(0) != 0)
		return -1;

	launcher_layout();
	nova_input_init(&in, touch_ok);
	launcher_draw_all(touch_ok, 0, -1, -1);
	gfx_transition_slide(1);
	last_tick = get_timer(0);

	for (;;) {
		int ev = nova_input_poll(&in, &x, &y, &touching);
		int redraw = 0;
		int redraw_top = 0;

		if (ev & NEV_PWR) {
			gfx_shutdown();
			return -1;
		}

		if (android_armed && get_timer(android_at) > 3000) {
			android_armed = 0;
			redraw = 1;
		}

		if (ev & NEV_TAP) {
			if (nova_inside(&g_bl_dn, x, y)) {
				int pct = novalk_backlight_get_percent() - 15;
				if (pct < 15) pct = 15;
				novalk_backlight_set_percent(pct);
				lockstore_get_prefs(&prefs);
				prefs.brightness = (u8)pct;
				lockstore_save_prefs(&prefs);
				nova_haptic_tick();
				redraw_top = 1;
			} else if (nova_inside(&g_bl_up, x, y)) {
				int pct = novalk_backlight_get_percent() + 15;
				if (pct > 100) pct = 100;
				novalk_backlight_set_percent(pct);
				lockstore_get_prefs(&prefs);
				prefs.brightness = (u8)pct;
				lockstore_save_prefs(&prefs);
				nova_haptic_tick();
				redraw_top = 1;
			} else if (nova_inside(&g_th_btn, x, y)) {
				int nxt = (gfx_get_theme_id() + 1) % NOVALK_THEME_COUNT;
				gfx_set_theme(nxt);
				lockstore_get_prefs(&prefs);
				prefs.theme_id = (u8)nxt;
				lockstore_save_prefs(&prefs);
				nova_haptic_tick();
				redraw = 1;
			} else {
				int hit = 0;

				for (i = 0; i < 4; i++) {
					struct nova_rect hr = g_dock_btn[i];
					hr.h += HI ? 68 : 44;
					if (!nova_inside(&hr, x, y))
						continue;

					hit = 1;
					if (i == 0) {
						nova_haptic_tick();
						gfx_shutdown();
						return -1;
					} else if (i == 1) {
						android_armed = 0;
						nova_haptic_tick();
						launcher_draw_all(touch_ok, 0, -1, i);
						gfx_present();
						mdelay(35);
						nova_app_settings(touch_ok);
						launcher_layout();
						nova_input_init(&in, touch_ok);
						launcher_draw_all(touch_ok, 0, -1, -1);
						gfx_transition_slide(-1);
						last_tick = get_timer(0);
					} else if (i == 2) {
						if (android_armed) {
							nova_haptic_confirm();
							gfx_shutdown();
							return NORMAL_BOOT;
						}
						nova_haptic_tick();
						android_armed = 1;
						android_at = get_timer(0);
						redraw = 1;
					} else if (i == 3) {
						int req;
						android_armed = 0;
						nova_haptic_tick();
						launcher_draw_all(touch_ok, 0, -1, i);
						gfx_present();
						mdelay(35);
						req = nova_app_power(touch_ok);
						if (req >= 0) {
							gfx_shutdown();
							return req;
						}
						launcher_layout();
						nova_input_init(&in, touch_ok);
						launcher_draw_all(touch_ok, 0, -1, -1);
						gfx_transition_slide(-1);
						last_tick = get_timer(0);
					}
					break;
				}

				for (i = 0; !hit && i < GRID_APPS; i++) {
					struct nova_rect hr = g_tile[i];
					hr.h += HI ? 68 : 46;
					if (!nova_inside(&hr, x, y))
						continue;

					android_armed = 0;
					nova_haptic_tick();
					launcher_draw_all(touch_ok, 0, i, -1);
					gfx_present();
					mdelay(35);

					g_apps[i].run(touch_ok);

					launcher_layout();
					nova_input_init(&in, touch_ok);
					launcher_draw_all(touch_ok, 0, -1, -1);
					gfx_transition_slide(-1);
					last_tick = get_timer(0);
					break;
				}
			}
		}

		if (redraw) {
			launcher_draw_all(touch_ok, android_armed, -1, -1);
			gfx_present();
			last_tick = get_timer(0);
		} else if (redraw_top) {
			launcher_draw_top(touch_ok);
			gfx_present();
		} else if (get_timer(last_tick) >= 1000) {
			last_tick = get_timer(0);
			launcher_draw_top(touch_ok);
			gfx_present();
		}

		mdelay(8);
	}
}

void novalk_os_run(int touch_ok)
{
	(void)novalk_os_run_ex(touch_ok);
}
