/* Copyright Statement:
*
* This software/firmware and related documentation ("MediaTek Software") are
* protected under relevant copyright laws. The information contained herein
* is confidential and proprietary to MediaTek Inc. and/or its licensors.
* Without the prior written permission of MediaTek inc. and/or its licensors,
* any reproduction, modification, use or disclosure of MediaTek Software,
* and information contained herein, in whole or in part, shall be strictly prohibited.
*/
/* MediaTek Inc. (C) 2019. All rights reserved. */

#include <compiler.h>
#include <debug.h>
#include <err.h>
#include <string.h>
#include <printf.h>
#include <sys/types.h>
#include <platform/mt_typedefs.h>
#include <platform/boot_mode.h>
#include <platform/mtk_key.h>
#include <platform/mt_leds.h>
#include <platform/mt_gpt.h>
#include <platform/mt_rtc.h>
#include <platform/mtk_wdt.h>
#include <platform/timer.h>
#include <target/cust_key.h>
#include <video.h>
#include <boot_menu.h>
#ifdef MTK_TPD_SUPPORT
#include <dev/tpd.h>
#include <target/cust_tpd.h>
#endif
#include "lock_store.h"
#include "nova_gfx.h"
#include "nova_input.h"

extern kal_bool pmic_chrdet_status(void);

struct boot_menu_entry {
	u8 boot_mode;
	int icon;
	u32 c_top;
	u32 c_bot;
	const char *label;
	const char *desc;
};

static const struct boot_menu_entry ui_entry[] = {
	{
		FASTBOOT, ICON_FASTBOOT, 0x2563EB, 0x06B6D4,
		"Fastboot Mode", "USB flashing & bootloader"
	},
	{
		NORMAL_BOOT, ICON_SYSTEM, 0x22C55E, 0x059669,
		"Boot to System", "Start Android normally"
	},
	{
		RECOVERY_BOOT, ICON_RECOVERY, 0xF59E0B, 0xEA580C,
		"Recovery Mode", "System recovery & tools"
	},
#ifdef SAMSUNG_ODIN_SUPPORT
	{
		DOWNLOAD_BOOT, ICON_DOWNLOAD, 0x0284C7, 0x0EA5E9,
		"Download Mode", "Samsung ODIN & AT mode"
	},
#endif
};

#define BOOT_MENU_ENTRIES	((int)countof(ui_entry))
#define BOOT_MENU_DEFAULT_ENTRY	1

struct dock_item {
	int icon;
	u32 c_top;
	u32 c_bot;
	const char *label;
};

static const struct dock_item g_dock[4] = {
	{ ICON_NOVAOS,   0x6366F1, 0xA855F7, "NovaOS" },
	{ ICON_PACMAN,   0x1E293B, 0x0F172A, "Pac-Man" },
	{ ICON_SECURITY, 0x10B981, 0x047857, "Lock" },
	{ ICON_POWER,    0xEF4444, 0xB91C1C, "Power" },
};

static int g_w, g_h;
static int g_touch_ok;
static struct nova_rect g_cards[BOOT_MENU_ENTRIES];
static struct nova_rect g_dock_panel;
static struct nova_rect g_dock_btn[4];
static int g_brand_y, g_timer_y, g_hint_y;

static void menu_layout(void)
{
	int cw, cx, cy, ch, gap, i;
	int dw, dx, dy, dh, dgap;

	g_w = gfx_width();
	g_h = gfx_height();

	g_brand_y = NOVA_STATUS_BAR_H + 34;

	cw = g_w - 64;
	if (cw > 656)
		cw = 656;
	cx = (g_w - cw) / 2;
	if (BOOT_MENU_ENTRIES >= 4) {
		ch = 148;
		gap = 18;
		cy = g_brand_y + 216;
	} else {
		ch = 166;
		gap = 24;
		cy = g_brand_y + 236;
	}

	for (i = 0; i < BOOT_MENU_ENTRIES; i++) {
		g_cards[i].x = cx;
		g_cards[i].y = cy + i * (ch + gap);
		g_cards[i].w = cw;
		g_cards[i].h = ch;
	}

	g_timer_y = g_cards[BOOT_MENU_ENTRIES - 1].y + ch + (BOOT_MENU_ENTRIES >= 4 ? 26 : 34);

	g_dock_panel.w = cw;
	g_dock_panel.h = 176;
	g_dock_panel.x = cx;
	g_dock_panel.y = g_h - 270;

	dw = 114;
	dh = 114;
	dgap = (g_dock_panel.w - 4 * dw) / 5;
	dy = g_dock_panel.y + 18;
	for (i = 0; i < 4; i++) {
		dx = g_dock_panel.x + dgap + i * (dw + dgap);
		g_dock_btn[i].x = dx;
		g_dock_btn[i].y = dy;
		g_dock_btn[i].w = dw;
		g_dock_btn[i].h = dh;
	}

	g_hint_y = g_dock_panel.y + g_dock_panel.h + 28;
}

static void menu_power_off(void)
{
	int i;

	nova_haptic_stop();
	gfx_clear_bg();
	gfx_draw_text_center(g_w / 2, g_h / 2 - 24, 3, gfx_theme()->text, "POWERING OFF...");
	gfx_present_full();

	rtc_bbpu_power_down();
	for (i = 0; i < 10; i++) {
		mdelay(100);
		if (pmic_chrdet_status() == KAL_TRUE)
			break;
	}
	mtk_arch_reset(0);
}

static void menu_draw_card(int idx, int selected)
{
	const struct nova_theme *t = gfx_theme();
	const struct nova_rect *r = &g_cards[idx];
	int compact = (r->h < 156);
	int isz = compact ? 88 : 98;
	int ix = r->x + 28;
	int iy = r->y + (r->h - isz) / 2;
	int tx = ix + isz + 28;
	int ty = compact ? r->y + 26 : r->y + 34;
	int pad = compact ? 28 : 34;

	gfx_draw_glass_panel(r, 28, selected ? 205 : 148, selected);
	if (selected)
		gfx_fill_rrect(r->x + 8, r->y + pad, 6, r->h - 2 * pad, 3, t->accent);

	gfx_draw_app_icon(ix, iy, isz, ui_entry[idx].icon,
			  ui_entry[idx].c_top, ui_entry[idx].c_bot, 0);

	gfx_draw_text_shadow(tx, ty, 3, 0xFFFFFF, ui_entry[idx].label);
	gfx_draw_text(tx, ty + (compact ? 54 : 56), 2, selected ? t->accent : t->text_dim,
		      ui_entry[idx].desc);

	if (selected)
		gfx_draw_icon(ICON_CHEVRON, r->x + r->w - 34, r->y + r->h / 2, 26, t->accent);
}

static void menu_draw_dock(int power_armed)
{
	const struct nova_theme *t = gfx_theme();
	int i;

	gfx_draw_glass_panel(&g_dock_panel, 38, 138, 0);

	for (i = 0; i < 4; i++) {
		const struct nova_rect *b = &g_dock_btn[i];
		const char *lbl = (i == 3 && power_armed) ? "CONFIRM" : g_dock[i].label;
		u32 fg = (i == 3 && power_armed) ? t->danger : 0xFFFFFF;

		gfx_draw_app_icon(b->x, b->y, b->w, g_dock[i].icon,
				  g_dock[i].c_top, g_dock[i].c_bot,
				  (i == 3 && power_armed));
		gfx_draw_text_center(b->x + b->w / 2, b->y + b->h + 10, 2, fg, lbl);
	}
}

static void menu_draw_all(int select, int power_armed, int timeout_rem_ms, int timeout_tot_ms,
			  int show_diag)
{
	const struct nova_theme *t = gfx_theme();
	int nova_w, lk_w, x, i;
	int pw, nw, cx;

	gfx_draw_wallpaper();
	gfx_draw_status_bar("BOOTLOADER", g_touch_ok);

	nova_w = gfx_text_width(5, "Nova");
	lk_w = gfx_text_width(5, "LK");
	x = (g_w - (nova_w + lk_w)) / 2;
	gfx_draw_text_shadow(x, g_brand_y, 5, t->accent, "Nova");
	gfx_draw_text_shadow(x + nova_w, g_brand_y, 5, 0xFFFFFF, "LK");

#ifdef TARGET_X665E_H6126
	gfx_draw_pill((g_w - 380) / 2, g_brand_y + 92, 380, 42,
		      0x142038, 0xE2ECFF, "INFINIX HOT 12i  -  X665E", 2);
#else
	gfx_draw_pill((g_w - 380) / 2, g_brand_y + 92, 380, 42,
		      0x142038, 0xE2ECFF, "REALME C21  -  RMX3201", 2);
#endif

	pw = gfx_text_width(2, NOVALK_CREDIT_PREFIX);
	nw = gfx_text_width(2, NOVALK_CREDIT_NAME);
	cx = (g_w - (pw + nw)) / 2;
	gfx_draw_text(cx, g_brand_y + 148, 2, t->text_dim, NOVALK_CREDIT_PREFIX);
	gfx_draw_text(cx + pw, g_brand_y + 148, 2, t->accent, NOVALK_CREDIT_NAME);

	gfx_fill_hgrad((g_w - 160) / 2, g_brand_y + 194, 160, 4, t->accent, 0x8B5CF6);

	for (i = 0; i < BOOT_MENU_ENTRIES; i++)
		menu_draw_card(i, i == select);

	if (timeout_tot_ms > 0 && timeout_rem_ms > 0) {
		char tb[48];
		int pct = (timeout_rem_ms * 100) / timeout_tot_ms;
		int sec = (timeout_rem_ms + 999) / 1000;
		struct nova_rect tr = { g_cards[0].x, g_timer_y, g_cards[0].w, 72 };

		gfx_draw_glass_panel(&tr, 20, 145, 0);
		snprintf(tb, sizeof(tb), "Auto-booting System in %ds", sec);
		gfx_draw_text_center(g_w / 2, tr.y + 12, 2, 0xFFFFFF, tb);
		gfx_draw_progress(tr.x + 28, tr.y + 50, tr.w - 56, 10, pct,
				  t->border, t->accent);
	}

	if (g_touch_ok) {
		menu_draw_dock(power_armed);
		gfx_draw_text_center(g_w / 2, g_hint_y, 2, t->text_dim,
				     "Tap card twice or use VOL / POWER");
	} else {
		gfx_draw_text_center(g_w / 2, g_hint_y, 2, t->text_dim,
				     "VOL+/- move    POWER confirm");
	}

#ifdef MTK_TPD_SUPPORT
	if (show_diag) {
		char dl[104];

		tpd_diag_line(0, dl, sizeof(dl));
		gfx_draw_text_center(g_w / 2, g_hint_y + 38, 1, t->accent, dl);
	}
#else
	(void)show_diag;
#endif
}

void boot_menu_select(void)
{
	struct novalk_prefs prefs;
	struct nova_input in;
	int select = BOOT_MENU_DEFAULT_ENTRY;
	int power_armed = 0;
	ulong power_armed_at = 0;
	int timeout_tot_ms = 0;
	int timeout_active = 0;
	ulong timeout_start = 0;
	ulong last_tick = 0;
	int x = 0, y = 0, touching;
	int i;

	dprintf(INFO, "\n[BOOTMENU] NovaLK 3.0 boot menu\n");

#ifdef MTK_KPD_CTRL_SUPPORT
	mtk_keypad_init();
#endif

#ifdef MTK_TPD_SUPPORT
	if (tpd_init() == 0) {
		g_touch_ok = 1;
		dprintf(INFO, "[BOOTMENU] touch: %s\n", tpd_name());
	} else {
		g_touch_ok = 0;
		dprintf(INFO, "[BOOTMENU] touch: not available\n");
	}
#else
	g_touch_ok = 0;
#endif

	lockstore_init();
	lockstore_get_prefs(&prefs);
	gfx_set_theme(prefs.theme_id);
	nova_haptic_set_enabled(prefs.haptics);
	novalk_backlight_set_percent(prefs.brightness);

	if (gfx_init(1) != 0)
		return;

	novalk_lock_gate(g_touch_ok);

	lockstore_get_prefs(&prefs);
	gfx_set_theme(prefs.theme_id);
	nova_haptic_set_enabled(prefs.haptics);
	novalk_backlight_set_percent(prefs.brightness);

	menu_layout();
	nova_input_wait_release(g_touch_ok, 1000);
	nova_input_init(&in, g_touch_ok);

	if (prefs.boot_timeout > 0) {
		timeout_tot_ms = (int)prefs.boot_timeout * 1000;
		timeout_active = 1;
		timeout_start = get_timer(0);
	}

	menu_draw_all(select, power_armed, timeout_tot_ms, timeout_tot_ms,
		      prefs.touch_diag);
	gfx_present_full();
	last_tick = get_timer(0);

	while (1) {
		int ev = nova_input_poll(&in, &x, &y, &touching);
		int redraw = 0;

		if (ev & (NEV_TAP | NEV_VOLUP | NEV_VOLDN | NEV_PWR)) {
			if (timeout_active) {
				timeout_active = 0;
				redraw = 1;
			}
		}

		if (ev & NEV_VOLUP) {
			select = (select + BOOT_MENU_ENTRIES - 1) % BOOT_MENU_ENTRIES;
			nova_haptic_tick();
			redraw = 1;
		}
		if (ev & NEV_VOLDN) {
			select = (select + 1) % BOOT_MENU_ENTRIES;
			nova_haptic_tick();
			redraw = 1;
		}
		if (ev & NEV_PWR) {
			nova_haptic_confirm();
			break;
		}

		if (ev & NEV_TAP) {
			int handled = 0;

			if (g_touch_ok) {
				for (i = 0; i < 4; i++) {
					struct nova_rect hitr = g_dock_btn[i];
					hitr.h += 42;
					if (!nova_inside(&hitr, x, y))
						continue;

					handled = 1;
					if (i == 3) {
						if (power_armed) {
							nova_haptic_confirm();
							menu_power_off();
						} else {
							nova_haptic_tick();
							power_armed = 1;
							power_armed_at = get_timer(0);
							redraw = 1;
						}
						break;
					}

					power_armed = 0;
					nova_haptic_tick();
					if (i == 0) {
						int req = novalk_os_run_ex(g_touch_ok);
						if (req >= 0) {
							g_boot_mode = (BOOTMODE)req;
							goto done_direct;
						}
					} else if (i == 1) {
						novalk_pacman_play(g_touch_ok);
					} else if (i == 2) {
						novalk_lock_settings(g_touch_ok);
					}

					lockstore_get_prefs(&prefs);
					gfx_set_theme(prefs.theme_id);
					nova_haptic_set_enabled(prefs.haptics);
					novalk_backlight_set_percent(prefs.brightness);
					menu_layout();
					nova_input_wait_release(g_touch_ok, 800);
					nova_input_init(&in, g_touch_ok);
					menu_draw_all(select, 0, 0, 0, prefs.touch_diag);
					gfx_transition_slide(-1);
					last_tick = get_timer(0);
					break;
				}
			}

			if (!handled) {
				power_armed = 0;
				for (i = 0; i < BOOT_MENU_ENTRIES; i++) {
					if (!nova_inside(&g_cards[i], x, y))
						continue;

					if (i == select) {
						nova_haptic_confirm();
						gfx_draw_glass_panel(&g_cards[i], 28, 240, 1);
						gfx_present();
						mdelay(60);
						goto confirm_boot;
					}
					select = i;
					nova_haptic_tick();
					redraw = 1;
					break;
				}
			}
		}

		if (power_armed && get_timer(power_armed_at) >= 3500) {
			power_armed = 0;
			redraw = 1;
		}

		if (timeout_active) {
			ulong elapsed = get_timer(timeout_start);
			if ((int)elapsed >= timeout_tot_ms) {
				select = BOOT_MENU_DEFAULT_ENTRY;
				nova_haptic_confirm();
				break;
			}
			if (get_timer(last_tick) >= 120) {
				last_tick = get_timer(0);
				menu_draw_all(select, power_armed,
					      timeout_tot_ms - (int)elapsed,
					      timeout_tot_ms, prefs.touch_diag);
				gfx_present();
				continue;
			}
		} else if (get_timer(last_tick) >= 1000) {
			last_tick = get_timer(0);
			gfx_draw_status_bar("BOOTLOADER", g_touch_ok);
			gfx_present();
		}

		if (redraw) {
			menu_draw_all(select, power_armed, 0, 0, prefs.touch_diag);
			gfx_present();
		}

		mdelay(8);
	}

confirm_boot:
	g_boot_mode = ui_entry[select].boot_mode;
	dprintf(INFO, "[BOOTMENU] selected: %s\n", ui_entry[select].label);

done_direct:
	nova_haptic_stop();
	gfx_shutdown();
	video_clean_screen();
}
