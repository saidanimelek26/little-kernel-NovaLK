#include <string.h>
#include <printf.h>
#include <sys/types.h>
#include <platform/mt_typedefs.h>
#include <platform/mt_leds.h>
#include <platform/boot_mode.h>
#include <video.h>
#include <boot_menu.h>
#include <platform/mt_rtc.h>
#include <platform/mtk_wdt.h>
#include <platform/timer.h>
#include <dev/udc.h>
#ifdef MTK_TPD_SUPPORT
#include <kernel/thread.h>
#include <dev/tpd.h>
#include <target/cust_tpd.h>
#endif
#include "lock_store.h"
#include "nova_gfx.h"
#include "nova_input.h"

extern char sn_buf[];
extern int get_bat_volt(int times);
extern unsigned get_unlocked_status(void);
extern kal_bool pmic_chrdet_status(void);

#define FB_INFO_MAX	7
#define FB_LOG_MAX	3

struct fb_info_row {
	const char *label;
	char value[40];
	u32 color;
};

enum { FB_BTN_SYSTEM = 0, FB_BTN_RECOVERY = 1, FB_BTN_POWEROFF = 2, FB_BTN_COUNT = 3 };

static int g_ui_shown;
static int g_ui_usb;
static int g_w, g_h, g_hi;

static struct fb_info_row g_info[FB_INFO_MAX];
static int g_info_count;

static char g_cmd_log[FB_LOG_MAX][44];
static int g_cmd_count;

static struct nova_rect g_hero_r;
static struct nova_rect g_info_r;
static struct nova_rect g_usb_r;
static struct nova_rect g_log_r;
static struct nova_rect g_btn_r[FB_BTN_COUNT];

static void fb_copy_str(char *out, int out_len, const char *in, int in_len)
{
	int i;

	for (i = 0; i < in_len && i < out_len - 1; i++) {
		char c = in[i];

		if (!c)
			break;
		if (c < 0x20 || c > 0x7e)
			c = ' ';
		out[i] = c;
	}
	while (i > 0 && out[i - 1] == ' ')
		i--;
	out[i] = '\0';
}

static void fb_info_add(const char *label, const char *val, u32 col)
{
	if (g_info_count >= FB_INFO_MAX || !val || !val[0])
		return;
	g_info[g_info_count].label = label;
	g_info[g_info_count].color = col;
	snprintf(g_info[g_info_count].value, sizeof(g_info[g_info_count].value), "%s", val);
	g_info_count++;
}

static void fb_info_collect(void)
{
	const struct nova_theme *t = gfx_theme();
	char buf[48];
	unsigned unlocked;
	u32 hw, ram;
	int mv, pct;

	g_info_count = 0;

	unlocked = get_unlocked_status();
	if (unlocked <= 1)
		fb_info_add("BOOTLOADER", unlocked ? "UNLOCKED" : "LOCKED",
			    unlocked ? t->ok : t->warn);

	if (sn_buf[0] && strcmp(sn_buf, "0123456789ABCDEF") != 0)
		fb_info_add("SERIAL", sn_buf, 0xFFFFFF);

	if (g_boot_arg) {
		fb_copy_str(buf, sizeof(buf), g_boot_arg->pl_version,
			    sizeof(g_boot_arg->pl_version));
		if (buf[0])
			fb_info_add("PRELOADER", buf, 0xFFFFFF);
	}

	ram = nova_ram_total_mb();
	if (ram > 0) {
		snprintf(buf, sizeof(buf), "%u MB LPDDR", (unsigned)ram);
		fb_info_add("MEMORY", buf, 0xFFFFFF);
	}

	hw = mt_get_chip_hw_ver();
	if (hw) {
		snprintf(buf, sizeof(buf), "%s  0x%04X / 0x%04X",
			 NOVALK_SOC_NAME, hw, mt_get_chip_sw_ver());
		fb_info_add("CHIPSET", buf, 0xFFFFFF);
	}

	mv = get_bat_volt(1);
	if (mv > 0) {
		pct = nova_battery_percent(mv);
		snprintf(buf, sizeof(buf), "%d mV (%d%%)%s", mv, pct,
			 pmic_chrdet_status() == KAL_TRUE ? " CHG" : "");
		fb_info_add("BATTERY", buf,
			    pmic_chrdet_status() == KAL_TRUE ? t->ok : 0xFFFFFF);
	}

	fb_info_add("MENU LOCK",
		    lockstore_enabled() ?
		    (lockstore_type() == LOCK_PATTERN ? "PATTERN" : "PIN") : "DISABLED",
		    lockstore_enabled() ? t->ok : t->text_dim);
}

static void fb_card_solid(const struct nova_rect *r, int rad, int highlighted)
{
	const struct nova_theme *t = gfx_theme();
	u32 top = highlighted ? t->surface_sel : t->surface_hi;
	u32 bot = highlighted ? t->surface : t->bg_bot;

	gfx_fill_rrect_vgrad(r->x, r->y, r->w, r->h, rad, top, bot);
	gfx_fill_rrect_alpha(r->x + 2, r->y + 2, r->w - 4, r->h / 3,
			     rad > 2 ? rad - 2 : 0, 0xFFFFFF, 14);
	gfx_stroke_rrect(r->x, r->y, r->w, r->h, rad,
			 highlighted ? 2 : 1, highlighted ? t->accent : 0x5B7399);
}

static void fb_paint_usb(int online)
{
	const struct nova_theme *t = gfx_theme();
	const struct nova_rect *r = &g_usb_r;
	u32 dot_col = online ? t->ok : t->text_dim;
	int sc = g_hi ? 3 : 2;

	fb_card_solid(r, g_hi ? 34 : 24, online);
	gfx_fill_circle(r->x + (g_hi ? 58 : 42), r->y + r->h / 2,
			g_hi ? 20 : 14, online ? 0x0D4029 : 0x1E293B);
	gfx_fill_circle(r->x + (g_hi ? 58 : 42), r->y + r->h / 2,
			g_hi ? 11 : 8, dot_col);

	gfx_draw_text(r->x + (g_hi ? 104 : 76), r->y + (g_hi ? 32 : 22), sc,
		      online ? t->ok : 0xFFFFFF,
		      online ? "USB HOST CONNECTED" : "WAITING FOR USB CABLE");
	gfx_draw_text(r->x + (g_hi ? 104 : 76), r->y + (g_hi ? 94 : 62), sc,
		      t->text_dim,
		      online ? "Ready for fastboot commands"
			     : "Connect phone to PC via USB");
}

static void fb_paint_console(void)
{
	const struct nova_theme *t = gfx_theme();
	const struct nova_rect *r = &g_log_r;
	int sc = g_hi ? 3 : 2;
	int pad = g_hi ? 36 : 24;
	int step = g_hi ? 58 : 36;
	int y0 = r->y + (g_hi ? 96 : 56);
	int i;

	fb_card_solid(r, g_hi ? 34 : 24, 0);
	gfx_draw_text(r->x + pad, r->y + (g_hi ? 28 : 18), sc, t->accent, "ACTIVITY CONSOLE");

	if (!g_cmd_count) {
		gfx_draw_text(r->x + pad, y0 + (g_hi ? 8 : 6), sc, t->text_dim,
			      "> fastboot devices");
		gfx_draw_text(r->x + pad, y0 + step + (g_hi ? 8 : 6), sc, t->text_dim,
			      "> fastboot oem novalk-info");
		return;
	}

	for (i = 0; i < g_cmd_count && i < FB_LOG_MAX; i++) {
		char line[50];
		int is_latest = (i == g_cmd_count - 1);

		snprintf(line, sizeof(line), "> %s", g_cmd_log[i]);
		gfx_draw_text_clip(r->x + pad, y0 + i * step, r->w - 2 * pad, sc,
				   is_latest ? t->ok : t->text_dim, line);
	}
}

static void fb_paint_button(int idx, int pressed)
{
	static const char *const lbl[FB_BTN_COUNT] = { "SYSTEM", "RECOVERY", "POWER OFF" };
	static const int ico[FB_BTN_COUNT] = { ICON_SYSTEM, ICON_RECOVERY, ICON_POWER };
	static const u32 top[FB_BTN_COUNT] = { 0x22C55E, 0xF59E0B, 0xEF4444 };
	static const u32 bot[FB_BTN_COUNT] = { 0x059669, 0xEA580C, 0xB91C1C };
	const struct nova_rect *r = &g_btn_r[idx];
	int isz = g_hi ? 104 : 64;

	fb_card_solid(r, g_hi ? 34 : 24, pressed);
	gfx_draw_app_icon(r->x + (r->w - isz) / 2, r->y + (g_hi ? 26 : 16), isz,
			  ico[idx], top[idx], bot[idx], pressed);
	gfx_draw_text_center(r->x + r->w / 2, r->y + (g_hi ? 148 : 92),
			     g_hi ? 3 : 2, 0xFFFFFF, lbl[idx]);
}

#ifdef MTK_TPD_SUPPORT
static void fb_action(int idx)
{
	int i;

	nova_haptic_confirm();
	udc_stop();
	mdelay(400);

	if (idx == FB_BTN_SYSTEM) {
		Set_Clr_RTC_PDN1_bit13(false);
		Set_RTC_Recovery_Mode(false);
		mtk_arch_reset(1);
		return;
	}

	if (idx == FB_BTN_RECOVERY) {
		Set_RTC_Recovery_Mode(1);
		Set_Clr_RTC_PDN1_bit13(true);
		mtk_arch_reset(1);
		return;
	}

	rtc_bbpu_power_down();
	for (i = 0; i < 10; i++) {
		mdelay(100);
		if (pmic_chrdet_status() == KAL_TRUE)
			break;
	}
	mtk_arch_reset(0);
}

static int fb_touch_thread(void *arg)
{
	int latched = 1;
	int miss = 0;
	int tx, ty, i;

	(void)arg;

	if (tpd_init() != 0)
		return 0;

	for (;;) {
		nova_haptic_service();
		if (tpd_read(&tx, &ty) == 1) {
			miss = 0;
			if (!latched) {
				int sx = tx * g_w / TPD_PANEL_WIDTH;
				int sy = ty * g_h / TPD_PANEL_HEIGHT;

				latched = 1;
				for (i = 0; i < FB_BTN_COUNT; i++) {
					if (!nova_inside(&g_btn_r[i], sx, sy))
						continue;
					fb_paint_button(i, 1);
					gfx_present();
					fb_action(i);
					break;
				}
			}
		} else if (latched && ++miss >= 2) {
			latched = 0;
		}
		thread_sleep(10);
	}

	return 0;
}

static void fb_touch_start(void)
{
	static int started;
	thread_t *t;

	if (started)
		return;

	t = thread_create("novalk_fb_touch", fb_touch_thread, NULL,
			  DEFAULT_PRIORITY, 16 * 1024);
	if (!t)
		return;

	started = 1;
	thread_resume(t);
}
#endif

void novalk_fastboot_ui_show(void)
{
	const struct nova_theme *t;
	struct novalk_prefs prefs;
	int mx, cw, y, i;
	int bw, bh, gap, btn_y;

	mt65xx_backlight_on();
	lockstore_init();
	lockstore_get_prefs(&prefs);
	gfx_set_theme(prefs.theme_id);
	nova_haptic_set_enabled(prefs.haptics);
	novalk_backlight_set_percent(prefs.brightness);

	if (gfx_init(1) != 0)
		return;

	t = gfx_theme();
	g_w = gfx_width();
	g_h = gfx_height();
	g_hi = gfx_is_fhd();
	mx = g_hi ? 44 : 32;
	gap = g_hi ? 24 : 16;
	cw = g_w - 2 * mx;

	fb_info_collect();

	gfx_draw_wallpaper();
	gfx_draw_status_bar("FASTBOOT", 0);

	y = NOVA_STATUS_BAR_H + (g_hi ? 34 : 22);
	{
		int bsc = g_hi ? 6 : 4;
		int csc = g_hi ? 3 : 2;
		int nw = gfx_text_width(bsc, "Nova");
		int lw = gfx_text_width(bsc, "LK");
		int bx = (g_w - (nw + lw)) / 2;
		int pw = gfx_text_width(csc, NOVALK_CREDIT_PREFIX);
		int cw2 = gfx_text_width(csc, NOVALK_CREDIT_NAME);
		int cx = (g_w - (pw + cw2)) / 2;

		gfx_draw_text_shadow(bx, y, bsc, t->accent, "Nova");
		gfx_draw_text_shadow(bx + nw, y, bsc, 0xFFFFFF, "LK");
		y += g_hi ? 108 : 72;
		gfx_draw_text(cx, y, csc, t->text_dim, NOVALK_CREDIT_PREFIX);
		gfx_draw_text(cx + pw, y, csc, t->accent, NOVALK_CREDIT_NAME);
		y += g_hi ? 74 : 46;
	}

	g_hero_r.x = mx;
	g_hero_r.y = y;
	g_hero_r.w = cw;
	g_hero_r.h = g_hi ? 200 : 136;
	gfx_draw_glass_panel(&g_hero_r, g_hi ? 36 : 26, 195, 1);
	if (g_hi) {
		gfx_draw_app_icon(g_hero_r.x + 36, g_hero_r.y + 34, 132,
				  ICON_FASTBOOT, 0x2563EB, 0x06B6D4, 0);
		gfx_draw_text_shadow(g_hero_r.x + 196, g_hero_r.y + 40, 4, 0xFFFFFF, "FASTBOOT MODE");
		gfx_draw_text(g_hero_r.x + 196, g_hero_r.y + 120, 3, t->accent,
			      NOVALK_DEVICE_SHORT "  -  USB FASTBOOT");
	} else {
		gfx_draw_app_icon(g_hero_r.x + 24, g_hero_r.y + 24, 88,
				  ICON_FASTBOOT, 0x2563EB, 0x06B6D4, 0);
		gfx_draw_text_shadow(g_hero_r.x + 134, g_hero_r.y + 26, 3, 0xFFFFFF, "FASTBOOT MODE");
		gfx_draw_text(g_hero_r.x + 134, g_hero_r.y + 82, 2, t->accent,
			      NOVALK_DEVICE_SHORT "  -  USB FASTBOOT");
	}
	y += g_hero_r.h + (g_hi ? 34 : 22);

	g_info_r.x = mx;
	g_info_r.y = y;
	g_info_r.w = cw;
	g_info_r.h = g_hi ? (96 + g_info_count * 64 + 26) : (68 + g_info_count * 42 + 16);
	gfx_draw_glass_panel(&g_info_r, g_hi ? 36 : 26, 175, 0);
	gfx_draw_text(g_info_r.x + (g_hi ? 36 : 24), g_info_r.y + (g_hi ? 28 : 20),
		      g_hi ? 3 : 2, t->accent, "DEVICE TELEMETRY");
	for (i = 0; i < g_info_count; i++) {
		int pad = g_hi ? 36 : 24;
		int sc = g_hi ? 3 : 2;
		int ry = g_info_r.y + (g_hi ? 94 : 64) + i * (g_hi ? 64 : 42);
		int vsc = (g_hi && gfx_text_width(3, g_info[i].value) > cw - 340) ? 2 : sc;

		gfx_draw_text(g_info_r.x + pad, ry, sc, t->text_dim, g_info[i].label);
		gfx_draw_text_right(g_info_r.x + g_info_r.w - pad,
				    ry + (sc - vsc) * 8, vsc,
				    g_info[i].color, g_info[i].value);
	}
	y += g_info_r.h + (g_hi ? 34 : 22);

	g_usb_r.x = mx;
	g_usb_r.y = y;
	g_usb_r.w = cw;
	g_usb_r.h = g_hi ? 170 : 114;
	fb_paint_usb(g_ui_usb);
	y += g_usb_r.h + (g_hi ? 34 : 22);

	bh = g_hi ? 216 : 136;
	btn_y = g_hi ? (g_h - bh - 76) : (y + 176 + 26);

	g_log_r.x = mx;
	g_log_r.y = y;
	g_log_r.w = cw;
	g_log_r.h = g_hi ? (btn_y - y - 40) : 176;
	if (g_log_r.h < (g_hi ? 280 : 176))
		g_log_r.h = g_hi ? 280 : 176;
	fb_paint_console();

	if (btn_y < g_log_r.y + g_log_r.h + (g_hi ? 36 : 26))
		btn_y = g_log_r.y + g_log_r.h + (g_hi ? 36 : 26);

	bw = (cw - (FB_BTN_COUNT - 1) * gap) / FB_BTN_COUNT;
	for (i = 0; i < FB_BTN_COUNT; i++) {
		g_btn_r[i].x = mx + i * (bw + gap);
		g_btn_r[i].y = btn_y;
		g_btn_r[i].w = bw;
		g_btn_r[i].h = bh;
		fb_paint_button(i, 0);
	}

	gfx_present_full();
	g_ui_shown = 1;

#ifdef MTK_TPD_SUPPORT
	fb_touch_start();
#endif
}

void novalk_fastboot_ui_usb(int online)
{
	if (!g_ui_shown)
		return;

	online = online ? 1 : 0;
	if (online == g_ui_usb)
		return;

	g_ui_usb = online;
	fb_paint_usb(online);
	gfx_present();
}

void novalk_fastboot_ui_cmd(const char *cmd)
{
	int i;

	if (!cmd || !cmd[0])
		return;

	if (g_cmd_count < FB_LOG_MAX) {
		snprintf(g_cmd_log[g_cmd_count], sizeof(g_cmd_log[0]), "%s", cmd);
		g_cmd_count++;
	} else {
		for (i = 0; i < FB_LOG_MAX - 1; i++)
			memcpy(g_cmd_log[i], g_cmd_log[i + 1], sizeof(g_cmd_log[0]));
		snprintf(g_cmd_log[FB_LOG_MAX - 1], sizeof(g_cmd_log[0]), "%s", cmd);
	}

	if (!g_ui_shown)
		return;

	fb_paint_console();
	gfx_present();
}
