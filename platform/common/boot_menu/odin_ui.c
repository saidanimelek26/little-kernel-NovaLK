#include <string.h>
#include <printf.h>
#include <sys/types.h>
#include <platform/mt_typedefs.h>
#include <platform/mt_leds.h>
#include <platform/boot_mode.h>
#include <video.h>
#include <boot_menu.h>
#include <platform/mt_rtc.h>
#ifdef CFG_MTK_WDT_COMMON
#include <mtk_wdt.h>
#else
#include <platform/mtk_wdt.h>
#endif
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
extern void mtk_wdt_fastboot_set(int fastboot_en) __attribute__((weak));

#define ODIN_INFO_MAX	6
#define ODIN_LOG_MAX	3

struct odin_info_row {
	const char *label;
	char value[40];
	u32 color;
};

enum {
	ODIN_BTN_SYSTEM = 0,
	ODIN_BTN_FASTBOOT = 1,
	ODIN_BTN_POWEROFF = 2,
	ODIN_BTN_COUNT = 3
};

static int g_odin_ui_shown;
static int g_odin_usb;
static volatile int g_odin_busy;
static int g_odin_pct = -1;
static int g_odin_err;
static char g_odin_status[48] = "Waiting for USB cable";
static char g_odin_part[36] = "";
static int g_w, g_h, g_hi;

static struct odin_info_row g_info[ODIN_INFO_MAX];
static int g_info_count;

static char g_log[ODIN_LOG_MAX][44];
static int g_log_count;

static struct nova_rect g_hero_r;
static struct nova_rect g_info_r;
static struct nova_rect g_usb_r;
static struct nova_rect g_log_r;
static struct nova_rect g_btn_r[ODIN_BTN_COUNT];

static void odin_info_add(const char *label, const char *val, u32 col)
{
	if (g_info_count >= ODIN_INFO_MAX || !val || !val[0])
		return;
	g_info[g_info_count].label = label;
	g_info[g_info_count].color = col;
	snprintf(g_info[g_info_count].value, sizeof(g_info[g_info_count].value), "%s", val);
	g_info_count++;
}

static void odin_info_collect(void)
{
	const struct nova_theme *t = gfx_theme();
	char buf[48];
	unsigned unlocked;
	u32 hw, ram;
	int mv, pct;

	g_info_count = 0;

#ifdef SAMSUNG_ODIN_MODEL
	odin_info_add("MODEL", SAMSUNG_ODIN_MODEL, 0x38BDF8);
#else
	odin_info_add("MODEL", NOVALK_ODIN_MODEL_STR, 0x38BDF8);
#endif

	unlocked = get_unlocked_status();
	if (unlocked <= 1)
		odin_info_add("BOOTLOADER", unlocked ? "UNLOCKED" : "LOCKED",
			      unlocked ? t->ok : t->warn);

	if (sn_buf[0] && strcmp(sn_buf, "0123456789ABCDEF") != 0)
		odin_info_add("SERIAL", sn_buf, 0xFFFFFF);

	hw = mt_get_chip_hw_ver();
	if (hw) {
		snprintf(buf, sizeof(buf), "%s  0x%04X / 0x%04X",
			 NOVALK_SOC_NAME, hw, mt_get_chip_sw_ver());
		odin_info_add("CHIPSET", buf, 0xFFFFFF);
	}

	ram = nova_ram_total_mb();
	if (ram > 0) {
		snprintf(buf, sizeof(buf), "%u MB LPDDR", (unsigned)ram);
		odin_info_add("MEMORY", buf, 0xFFFFFF);
	}

	mv = get_bat_volt(1);
	if (mv > 0) {
		pct = nova_battery_percent(mv);
		snprintf(buf, sizeof(buf), "%d mV (%d%%)%s", mv, pct,
			 pmic_chrdet_status() == KAL_TRUE ? " CHG" : "");
		odin_info_add("BATTERY", buf,
			      pmic_chrdet_status() == KAL_TRUE ? t->ok : 0xFFFFFF);
	}
}

static void odin_card_solid(const struct nova_rect *r, int rad, int highlighted)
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

static void odin_paint_usb(void)
{
	const struct nova_theme *t = gfx_theme();
	const struct nova_rect *r = &g_usb_r;
	u32 dot_col = g_odin_err ? t->danger : (g_odin_usb ? t->ok : t->text_dim);
	u32 ring_col = g_odin_err ? 0x45121A : (g_odin_usb ? 0x0D4029 : 0x1E293B);
	char right_lbl[16];
	char part_lbl[52];
	int pct = (g_odin_pct < 0) ? 0 : (g_odin_pct > 100 ? 100 : g_odin_pct);
	int sc = g_hi ? 3 : 2;
	int pad = g_hi ? 36 : 24;

	odin_card_solid(r, g_hi ? 34 : 24, g_odin_usb);
	gfx_fill_circle(r->x + (g_hi ? 58 : 42), r->y + (g_hi ? 68 : 48),
			g_hi ? 20 : 14, ring_col);
	gfx_fill_circle(r->x + (g_hi ? 58 : 42), r->y + (g_hi ? 68 : 48),
			g_hi ? 11 : 8, dot_col);

	gfx_draw_text_clip(r->x + (g_hi ? 104 : 76), r->y + (g_hi ? 24 : 18),
			   r->w - (g_hi ? 140 : 100), sc,
			   g_odin_err ? t->danger : (g_odin_usb ? t->ok : 0xFFFFFF),
			   g_odin_usb ? "USB HOST CONNECTED (COM)" : "WAITING FOR USB CABLE");
	gfx_draw_text_clip(r->x + (g_hi ? 104 : 76), r->y + (g_hi ? 82 : 54),
			   r->w - (g_hi ? 140 : 100), sc,
			   g_odin_err ? t->danger : t->text_dim, g_odin_status);

	if (g_odin_part[0])
		snprintf(part_lbl, sizeof(part_lbl), "PARTITION: %s", g_odin_part);
	else
		snprintf(part_lbl, sizeof(part_lbl), "PROTOCOL: ODIN v2.0 / AT");

	gfx_draw_text_clip(r->x + pad, r->y + (g_hi ? 148 : 104),
			   r->w - (g_hi ? 180 : 130), sc, 0x38BDF8, part_lbl);

	if (g_odin_pct >= 0) {
		snprintf(right_lbl, sizeof(right_lbl), "%d%%", pct);
		gfx_draw_text_right(r->x + r->w - pad, r->y + (g_hi ? 148 : 104), sc,
				    g_odin_err ? t->danger : t->ok, right_lbl);
	}

	gfx_draw_progress(r->x + pad, r->y + (g_hi ? 210 : 142),
			  r->w - 2 * pad, g_hi ? 20 : 14, pct,
			  t->border, g_odin_err ? t->danger : 0x0EA5E9);
}

static void odin_paint_console(void)
{
	const struct nova_theme *t = gfx_theme();
	const struct nova_rect *r = &g_log_r;
	int sc = g_hi ? 3 : 2;
	int pad = g_hi ? 36 : 24;
	int step = g_hi ? 58 : 36;
	int y0 = r->y + (g_hi ? 96 : 56);
	int i;

	odin_card_solid(r, g_hi ? 34 : 24, 0);
	gfx_draw_text(r->x + pad, r->y + (g_hi ? 28 : 18), sc, t->accent, "ODIN / AT CONSOLE");

	if (!g_log_count) {
		gfx_draw_text(r->x + pad, y0 + (g_hi ? 8 : 6), sc, t->text_dim,
			      "> ODIN3 / Heimdall / Thor");
		gfx_draw_text(r->x + pad, y0 + step + (g_hi ? 8 : 6), sc, t->text_dim,
			      "> AT+DEVCONINFO / AT+HELP");
		return;
	}

	for (i = 0; i < g_log_count && i < ODIN_LOG_MAX; i++) {
		char line[50];
		int is_latest = (i == g_log_count - 1);

		snprintf(line, sizeof(line), "> %s", g_log[i]);
		gfx_draw_text_clip(r->x + pad, y0 + i * step, r->w - 2 * pad, sc,
				   is_latest ? t->ok : t->text_dim, line);
	}
}

static void odin_paint_button(int idx, int pressed)
{
	static const char *const lbl[ODIN_BTN_COUNT] = { "SYSTEM", "FASTBOOT", "POWER OFF" };
	static const int ico[ODIN_BTN_COUNT] = { ICON_SYSTEM, ICON_FASTBOOT, ICON_POWER };
	static const u32 top[ODIN_BTN_COUNT] = { 0x22C55E, 0x2563EB, 0xEF4444 };
	static const u32 bot[ODIN_BTN_COUNT] = { 0x059669, 0x06B6D4, 0xB91C1C };
	const struct nova_rect *r = &g_btn_r[idx];
	u32 fg = g_odin_busy ? gfx_theme()->text_dim : 0xFFFFFF;
	int isz = g_hi ? 104 : 64;

	odin_card_solid(r, g_hi ? 34 : 24, pressed && !g_odin_busy);
	gfx_draw_app_icon(r->x + (r->w - isz) / 2, r->y + (g_hi ? 26 : 16), isz,
			  ico[idx],
			  g_odin_busy ? 0x334155 : top[idx],
			  g_odin_busy ? 0x1E293B : bot[idx],
			  pressed && !g_odin_busy);
	gfx_draw_text_center(r->x + r->w / 2, r->y + (g_hi ? 148 : 92),
			     g_hi ? 3 : 2, fg, lbl[idx]);
}

#ifdef MTK_TPD_SUPPORT
static void odin_btn_action(int idx)
{
	int i;

	nova_haptic_confirm();
	udc_stop();
	mdelay(300);

	if (idx == ODIN_BTN_SYSTEM) {
		Set_Clr_RTC_PDN1_bit13(false);
		Set_RTC_Recovery_Mode(false);
		if (mtk_wdt_fastboot_set)
			mtk_wdt_fastboot_set(0);
		mtk_arch_reset(1);
		return;
	}

	if (idx == ODIN_BTN_FASTBOOT) {
		Set_RTC_Recovery_Mode(false);
		Set_Clr_RTC_PDN1_bit13(true);
		if (mtk_wdt_fastboot_set)
			mtk_wdt_fastboot_set(1);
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

static int odin_touch_thread(void *arg)
{
	int latched = 1;
	int miss = 0;
	int tx, ty, i;

	(void)arg;

	if (tpd_init() != 0)
		return 0;

	for (;;) {
		nova_haptic_service();
		if (!g_odin_busy && tpd_read(&tx, &ty) == 1) {
			miss = 0;
			if (!latched) {
				int sx = tx * g_w / TPD_PANEL_WIDTH;
				int sy = ty * g_h / TPD_PANEL_HEIGHT;

				latched = 1;
				for (i = 0; i < ODIN_BTN_COUNT; i++) {
					if (!nova_inside(&g_btn_r[i], sx, sy))
						continue;
					odin_paint_button(i, 1);
					gfx_present();
					odin_btn_action(i);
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

static void odin_touch_start(void)
{
	static int started;
	thread_t *t;

	if (started)
		return;

	t = thread_create("novalk_odin_touch", odin_touch_thread, NULL,
			  DEFAULT_PRIORITY, 16 * 1024);
	if (!t)
		return;

	started = 1;
	thread_resume(t);
}
#endif

void novalk_odin_ui_show(void)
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

	odin_info_collect();

	gfx_draw_wallpaper();
	gfx_draw_status_bar("ODIN DOWNLOAD", 0);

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
				  ICON_DOWNLOAD, 0x0284C7, 0x0EA5E9, 0);
		gfx_draw_text_shadow(g_hero_r.x + 196, g_hero_r.y + 40, 4, 0xFFFFFF, "DOWNLOAD MODE");
		gfx_draw_text(g_hero_r.x + 196, g_hero_r.y + 120, 3, 0x38BDF8,
			      NOVALK_DEVICE_SHORT "  -  ODIN / AT");
	} else {
		gfx_draw_app_icon(g_hero_r.x + 24, g_hero_r.y + 24, 88,
				  ICON_DOWNLOAD, 0x0284C7, 0x0EA5E9, 0);
		gfx_draw_text_shadow(g_hero_r.x + 134, g_hero_r.y + 26, 3, 0xFFFFFF, "DOWNLOAD MODE");
		gfx_draw_text(g_hero_r.x + 134, g_hero_r.y + 82, 2, 0x38BDF8,
			      NOVALK_DEVICE_SHORT "  -  ODIN / AT");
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
	g_usb_r.h = g_hi ? 258 : 176;
	odin_paint_usb();
	y += g_usb_r.h + (g_hi ? 34 : 22);

	bh = g_hi ? 216 : 136;
	btn_y = g_hi ? (g_h - bh - 76) : (y + 176 + 26);

	g_log_r.x = mx;
	g_log_r.y = y;
	g_log_r.w = cw;
	g_log_r.h = g_hi ? (btn_y - y - 40) : 176;
	if (g_log_r.h < (g_hi ? 280 : 176))
		g_log_r.h = g_hi ? 280 : 176;
	odin_paint_console();

	if (btn_y < g_log_r.y + g_log_r.h + (g_hi ? 36 : 26))
		btn_y = g_log_r.y + g_log_r.h + (g_hi ? 36 : 26);

	bw = (cw - (ODIN_BTN_COUNT - 1) * gap) / ODIN_BTN_COUNT;
	for (i = 0; i < ODIN_BTN_COUNT; i++) {
		g_btn_r[i].x = mx + i * (bw + gap);
		g_btn_r[i].y = btn_y;
		g_btn_r[i].w = bw;
		g_btn_r[i].h = bh;
		odin_paint_button(i, 0);
	}

	gfx_present_full();
	g_odin_ui_shown = 1;

#ifdef MTK_TPD_SUPPORT
	odin_touch_start();
#endif
}

void novalk_odin_ui_usb(int online)
{
	if (!g_odin_ui_shown)
		return;

	online = online ? 1 : 0;
	if (online == g_odin_usb)
		return;

	g_odin_usb = online;
	odin_paint_usb();
	gfx_present();
}

void novalk_odin_ui_status(const char *status, const char *part, int pct, int is_err)
{
	int changed = 0;

	if (status && strcmp(g_odin_status, status) != 0) {
		snprintf(g_odin_status, sizeof(g_odin_status), "%s", status);
		changed = 1;
	}
	if (part && strcmp(g_odin_part, part) != 0) {
		snprintf(g_odin_part, sizeof(g_odin_part), "%s", part);
		changed = 1;
	}
	if (pct != g_odin_pct) {
		g_odin_pct = pct;
		changed = 1;
	}
	if (is_err != g_odin_err) {
		g_odin_err = is_err;
		changed = 1;
	}

	if (!g_odin_ui_shown || !changed)
		return;

	odin_paint_usb();
	gfx_present();
}

void novalk_odin_ui_log(const char *msg)
{
	int i;

	if (!msg || !msg[0])
		return;

	if (g_log_count < ODIN_LOG_MAX) {
		snprintf(g_log[g_log_count], sizeof(g_log[0]), "%s", msg);
		g_log_count++;
	} else {
		for (i = 0; i < ODIN_LOG_MAX - 1; i++)
			memcpy(g_log[i], g_log[i + 1], sizeof(g_log[0]));
		snprintf(g_log[ODIN_LOG_MAX - 1], sizeof(g_log[0]), "%s", msg);
	}

	if (!g_odin_ui_shown)
		return;

	odin_paint_console();
	gfx_present();
}

void novalk_odin_ui_set_busy(int busy)
{
	int i;

	busy = busy ? 1 : 0;
	if (busy == g_odin_busy)
		return;

	g_odin_busy = busy;
	if (!g_odin_ui_shown)
		return;

	for (i = 0; i < ODIN_BTN_COUNT; i++)
		odin_paint_button(i, 0);
	gfx_present();
}
