#include <string.h>
#include <printf.h>
#include <sys/types.h>
#include <platform/mt_typedefs.h>
#include <platform/boot_mode.h>
#include <platform/mtk_key.h>
#include <platform/mt_leds.h>
#include <platform/mt_gpt.h>
#include <platform/mt_rtc.h>
#include <platform/timer.h>
#include <target/cust_key.h>
#include <boot_menu.h>
#include <log_store_lk.h>
#ifdef MTK_TPD_SUPPORT
#include <dev/tpd.h>
#include <target/cust_tpd.h>
#endif
#include "lock_store.h"
#include "nova_gfx.h"
#include "nova_input.h"
#include "nova_apps.h"

#ifndef MTK_PMIC_PWR_KEY
#define MTK_PMIC_PWR_KEY 8
#endif

extern char sn_buf[];
extern int get_bat_volt(int times);
extern unsigned get_unlocked_status(void);
extern kal_bool pmic_chrdet_status(void);
extern int partition_get_name(int index, char **p_name);
extern u64 partition_get_size(int index);
extern ssize_t partition_read(const char *part_name, off_t offset, u8 *data, size_t size);

static void app_frame_bg(const char *title, struct nova_rect *back_btn, int touch_ok)
{
	const struct nova_theme *t = gfx_theme();
	int hi = gfx_is_fhd();
	int hy = NOVA_STATUS_BAR_H + (hi ? 22 : 14);

	gfx_draw_wallpaper();
	gfx_draw_status_bar(NULL, touch_ok);

	back_btn->x = hi ? 36 : 22;
	back_btn->y = hy;
	back_btn->w = hi ? 196 : 136;
	back_btn->h = hi ? 76 : 56;
	gfx_draw_glass_panel(back_btn, hi ? 24 : 18, 175, 0);
	gfx_draw_icon(ICON_BACK, back_btn->x + (hi ? 40 : 28),
		      back_btn->y + back_btn->h / 2, hi ? 30 : 22, t->accent);
	gfx_draw_text(back_btn->x + (hi ? 68 : 48),
		      back_btn->y + (back_btn->h - (hi ? 48 : 32)) / 2,
		      hi ? 3 : 2, 0xFFFFFF, "BACK");

	if (hi)
		gfx_draw_text_shadow(gfx_width() / 2 - gfx_text_width(4, title) / 2,
				     hy + 6, 4, 0xFFFFFF, title);
	else
		gfx_draw_text_shadow(gfx_width() / 2 - gfx_text_width(3, title) / 2 + 44,
				     hy + 5, 3, 0xFFFFFF, title);
}

static int check_back(int ev, int x, int y, const struct nova_rect *back_btn)
{
	if (ev & NEV_PWR)
		return 1;
	if ((ev & NEV_TAP) && nova_inside(back_btn, x, y)) {
		nova_haptic_tick();
		return 1;
	}
	return 0;
}

static void info_draw_row(const struct nova_rect *c, int y, int hi,
			  const char *label, const char *val, u32 col)
{
	const struct nova_theme *t = gfx_theme();
	int pad = hi ? 36 : 24;
	int sc = hi ? 3 : 2;
	int vsc = (hi && gfx_text_width(3, val) > c->w - 340) ? 2 : sc;

	gfx_draw_text(c->x + pad, y, sc, t->text_dim, label);
	gfx_draw_text_right(c->x + c->w - pad, y + (sc - vsc) * 8, vsc, col, val);
}

static void info_draw_all(struct nova_rect *back_btn, int touch_ok)
{
	const struct nova_theme *t = gfx_theme();
	int W = gfx_width();
	int hi = gfx_is_fhd();
	int mx = hi ? 40 : 24;
	int pad = hi ? 36 : 24;
	int sc = hi ? 3 : 2;
	int step = hi ? 78 : 50;
	int mv = get_bat_volt(1);
	int pct = nova_battery_percent(mv);
	int chg = (pmic_chrdet_status() == KAL_TRUE);
	u32 ram = nova_ram_total_mb();
	unsigned unlocked = get_unlocked_status();
	struct rtc_time tm;
	struct nova_rect c1, c2, c3;
	char buf[48], pl[16];
	int y, i;

	app_frame_bg("SYSTEM INFO", back_btn, touch_ok);

	c1.x = mx; c1.y = hi ? 228 : 160; c1.w = W - 2 * mx; c1.h = hi ? 256 : 174;
	gfx_draw_glass_panel(&c1, hi ? 36 : 26, 185, 0);
	gfx_draw_text(c1.x + pad, c1.y + (hi ? 26 : 18), sc, t->accent, "POWER & BATTERY");
	if (pct < 0)
		pct = 0;
	snprintf(buf, sizeof(buf), "%d%%", pct);
	gfx_draw_text_shadow(c1.x + pad, c1.y + (hi ? 88 : 58), hi ? 6 : 4,
			     chg ? t->ok : 0xFFFFFF, buf);
	snprintf(buf, sizeof(buf), "%d mV   %s", mv > 0 ? mv : 0,
		 chg ? "CHARGING" : "DISCHARGING");
	gfx_draw_text_right(c1.x + c1.w - pad, c1.y + (hi ? 110 : 72), sc,
			    chg ? t->ok : t->text_dim, buf);
	gfx_draw_progress(c1.x + pad, c1.y + (hi ? 200 : 136), c1.w - 2 * pad,
			  hi ? 24 : 16, pct, t->border, chg ? t->ok : t->accent);

	c2.x = mx; c2.y = c1.y + c1.h + (hi ? 34 : 22); c2.w = W - 2 * mx; c2.h = hi ? 660 : 446;
	gfx_draw_glass_panel(&c2, hi ? 36 : 26, 180, 0);
	gfx_draw_text(c2.x + pad, c2.y + (hi ? 26 : 18), sc, t->accent, "HARDWARE & PLATFORM");

	y = c2.y + (hi ? 100 : 66);
	info_draw_row(&c2, y, hi, "DEVICE", NOVALK_DEVICE_MODEL, 0xFFFFFF);
	y += step;

	snprintf(buf, sizeof(buf), "%s  0x%04X / 0x%04X",
		 NOVALK_SOC_NAME, mt_get_chip_hw_ver(), mt_get_chip_sw_ver());
	info_draw_row(&c2, y, hi, "SOC / REV", buf, 0xFFFFFF);
	y += step;

	snprintf(buf, sizeof(buf), "%u MB RAM", (unsigned)ram);
	info_draw_row(&c2, y, hi, "MEMORY", buf, 0xFFFFFF);
	y += step;

	info_draw_row(&c2, y, hi, "BOOTLOADER",
		      unlocked ? "UNLOCKED" : "LOCKED",
		      unlocked ? t->ok : t->warn);
	y += step;

	pl[0] = '\0';
	if (g_boot_arg) {
		for (i = 0; i < (int)sizeof(pl) - 1 &&
			    i < (int)sizeof(g_boot_arg->pl_version) &&
			    g_boot_arg->pl_version[i] >= 0x20 &&
			    g_boot_arg->pl_version[i] < 0x7f; i++)
			pl[i] = (char)g_boot_arg->pl_version[i];
		pl[i] = '\0';
	}
	info_draw_row(&c2, y, hi, "PRELOADER", pl[0] ? pl : "N/A", 0xFFFFFF);
	y += step;

	info_draw_row(&c2, y, hi, "SERIAL",
		      (sn_buf[0] && strcmp(sn_buf, "0123456789ABCDEF") != 0) ?
		      sn_buf : "UNAVAILABLE", 0xFFFFFF);
	y += step;

	snprintf(buf, sizeof(buf), "%d x %d  %d%% BL",
		 W, gfx_height(), novalk_backlight_get_percent());
	info_draw_row(&c2, y, hi, "DISPLAY", buf, 0xFFFFFF);

	c3.x = mx; c3.y = c2.y + c2.h + (hi ? 34 : 22); c3.w = W - 2 * mx; c3.h = hi ? 440 : 310;
	gfx_draw_glass_panel(&c3, hi ? 36 : 26, 180, 0);
	gfx_draw_text(c3.x + pad, c3.y + (hi ? 26 : 18), sc, t->accent, "RUNTIME & SECURITY");

	y = c3.y + (hi ? 100 : 66);
#ifdef MTK_TPD_SUPPORT
	if (tpd_available()) {
		snprintf(buf, sizeof(buf), "%s  %s", tpd_name(),
			 tpd_get_diag()->handshake_ok ? "OK" : "ACTIVE");
		info_draw_row(&c3, y, hi, "TOUCH IC", buf, t->ok);
	} else {
		info_draw_row(&c3, y, hi, "TOUCH IC", "OFFLINE", t->danger);
	}
#else
	info_draw_row(&c3, y, hi, "TOUCH IC", "DISABLED", t->text_dim);
#endif
	y += step;

	info_draw_row(&c3, y, hi, "MENU LOCK",
		      lockstore_enabled() ?
		      (lockstore_type() == LOCK_PATTERN ? "PATTERN" : "PIN") : "OFF",
		      lockstore_enabled() ? t->ok : t->text_dim);
	y += step;

	nova_fmt_hms(buf, sizeof(buf), nova_uptime_s());
	info_draw_row(&c3, y, hi, "UPTIME", buf, 0xFFFFFF);
	y += step;

	memset(&tm, 0, sizeof(tm));
	rtc_get_time(&tm);
	snprintf(buf, sizeof(buf), "%04u-%02u-%02u %02u:%02u:%02u",
		 (unsigned)tm.tm_year, (unsigned)tm.tm_mon, (unsigned)tm.tm_mday,
		 (unsigned)tm.tm_hour, (unsigned)tm.tm_min, (unsigned)tm.tm_sec);
	info_draw_row(&c3, y, hi, "RTC CLOCK", buf, t->accent);
}

void nova_app_info(int touch_ok)
{
	struct nova_input in;
	struct nova_rect back_btn;
	int x = 0, y = 0, touching;
	ulong last = get_timer(0);

	nova_input_init(&in, touch_ok);
	info_draw_all(&back_btn, touch_ok);
	gfx_transition_slide(1);

	while (1) {
		int ev = nova_input_poll(&in, &x, &y, &touching);

		if (check_back(ev, x, y, &back_btn))
			return;
		if (get_timer(last) >= 1000) {
			last = get_timer(0);
			info_draw_all(&back_btn, touch_ok);
			gfx_present();
		}
		mdelay(10);
	}
}

#define PART_MAX	128

static void storage_inspect_part(const char *name, u64 size, int touch_ok)
{
	static u8 dump[128] __attribute__((aligned(64)));
	struct nova_input in;
	struct nova_rect back_btn, meta, hex;
	int W = gfx_width(), H = gfx_height();
	int hi = gfx_is_fhd();
	int mx = hi ? 40 : 24;
	int pad = hi ? 36 : 24;
	int sc = hi ? 3 : 2;
	ssize_t rd;
	char buf[64];
	int r, c, x = 0, y = 0, touching;

	memset(dump, 0, sizeof(dump));
	rd = partition_read(name, 0, dump, sizeof(dump));

	app_frame_bg("INSPECT", &back_btn, touch_ok);

	meta.x = mx; meta.y = hi ? 228 : 160; meta.w = W - 2 * mx; meta.h = hi ? 320 : 220;
	gfx_draw_glass_panel(&meta, hi ? 34 : 24, 185, 1);
	gfx_draw_text(meta.x + pad, meta.y + (hi ? 28 : 20), hi ? 4 : 3, gfx_theme()->accent, name);
	nova_fmt_size(buf, sizeof(buf), size);
	gfx_draw_text(meta.x + pad, meta.y + (hi ? 120 : 84), sc, 0xFFFFFF, "SIZE");
	gfx_draw_text_right(meta.x + meta.w - pad, meta.y + (hi ? 120 : 84), sc, 0xFFFFFF, buf);
	snprintf(buf, sizeof(buf), "%llu bytes", (unsigned long long)size);
	gfx_draw_text(meta.x + pad, meta.y + (hi ? 184 : 126), sc, gfx_theme()->text_dim, "EXACT");
	gfx_draw_text_right(meta.x + meta.w - pad, meta.y + (hi ? 184 : 126), sc,
			    gfx_theme()->text_dim, buf);
	snprintf(buf, sizeof(buf), "%llu sectors (512B)", (unsigned long long)(size / 512ULL));
	gfx_draw_text(meta.x + pad, meta.y + (hi ? 248 : 168), sc, gfx_theme()->text_dim, "BLOCKS");
	gfx_draw_text_right(meta.x + meta.w - pad, meta.y + (hi ? 248 : 168), sc,
			    gfx_theme()->text_dim, buf);

	hex.x = mx; hex.y = meta.y + meta.h + (hi ? 34 : 24);
	hex.w = W - 2 * mx; hex.h = hi ? (H - hex.y - 64) : 620;
	gfx_draw_glass_panel(&hex, hi ? 34 : 24, 190, 0);
	gfx_draw_text(hex.x + pad, hex.y + (hi ? 28 : 18), sc, gfx_theme()->accent,
		      "HEADER HEX DUMP (FIRST 128 BYTES)");

	if (rd <= 0) {
		gfx_draw_text_center(W / 2, hex.y + hex.h / 2 - 20, sc, gfx_theme()->danger,
				     "Partition read unavailable");
	} else {
		for (r = 0; r < 16; r++) {
			char line[64];
			int o = 0;

			o += snprintf(line + o, sizeof(line) - o, "%02X: ", r * 8);
			for (c = 0; c < 8; c++)
				o += snprintf(line + o, sizeof(line) - o, "%02X ", dump[r * 8 + c]);
			o += snprintf(line + o, sizeof(line) - o, " ");
			for (c = 0; c < 8 && o < (int)sizeof(line) - 2; c++) {
				u8 v = dump[r * 8 + c];
				line[o++] = (v >= 0x20 && v < 0x7f) ? (char)v : '.';
			}
			line[o] = '\0';
			gfx_draw_text_clip(hex.x + pad, hex.y + (hi ? 104 : 68) + r * (hi ? 52 : 32),
					   hex.w - 2 * pad, hi ? 2 : 1, 0xE2ECFF, line);
		}
	}

	gfx_transition_slide(1);
	nova_input_init(&in, touch_ok);

	while (1) {
		int ev = nova_input_poll(&in, &x, &y, &touching);
		if (check_back(ev, x, y, &back_btn))
			return;
		mdelay(10);
	}
}

void nova_app_storage(int touch_ok)
{
	static char names[PART_MAX][28];
	static u64 sizes[PART_MAX];
	struct nova_input in;
	struct nova_rect back_btn, list_card, up_btn, dn_btn;
	int W = gfx_width(), H = gfx_height();
	int hi = gfx_is_fhd();
	int mx = hi ? 40 : 24;
	int row_h = hi ? 92 : 64;
	int sc = hi ? 3 : 2;
	int count = 0, top = 0, rows_vis, i;
	int drag_y = 0, dragging = 0;
	int x = 0, y = 0, touching;
	u64 total = 0;
	char summary[48], tot[24];

	for (i = 0; i < PART_MAX; i++) {
		char *nm = NULL;
		if (partition_get_name(i, &nm) != 0 || !nm)
			continue;
		snprintf(names[count], sizeof(names[count]), "%s", nm);
		sizes[count] = partition_get_size(i);
		if ((s64)sizes[count] < 0)
			sizes[count] = 0;
		total += sizes[count];
		count++;
	}

	nova_fmt_size(tot, sizeof(tot), total);
	snprintf(summary, sizeof(summary), "%d GPT partitions   Total %s", count, tot);

	list_card.x = mx;
	list_card.y = hi ? 298 : 216;
	list_card.w = W - 2 * mx;
	list_card.h = H - (hi ? 500 : 366);
	rows_vis = (list_card.h - (hi ? 36 : 24)) / row_h;

	up_btn.w = dn_btn.w = hi ? 360 : 240;
	up_btn.h = dn_btn.h = hi ? 104 : 74;
	up_btn.y = dn_btn.y = H - (hi ? 164 : 120);
	up_btn.x = W / 2 - up_btn.w - (hi ? 24 : 16);
	dn_btn.x = W / 2 + (hi ? 24 : 16);

	nova_input_init(&in, touch_ok);

	for (i = 0; ; i++) {
		int r;
		const struct nova_theme *t = gfx_theme();

		app_frame_bg("STORAGE", &back_btn, touch_ok);
		gfx_draw_text_center(W / 2, hi ? 228 : 166, sc, t->text_dim, summary);
		gfx_draw_glass_panel(&list_card, hi ? 36 : 26, 178, 0);

		for (r = 0; r < rows_vis && top + r < count; r++) {
			int idx = top + r;
			int ry = list_card.y + (hi ? 20 : 14) + r * row_h;
			char szb[24];

			gfx_draw_text_clip(list_card.x + (hi ? 36 : 26), ry + (hi ? 22 : 14),
					   hi ? 540 : 340, sc, 0xFFFFFF, names[idx]);
			nova_fmt_size(szb, sizeof(szb), sizes[idx]);
			gfx_draw_text_right(list_card.x + list_card.w - (hi ? 60 : 44),
					    ry + (hi ? 22 : 14), sc, t->accent, szb);
			if (r + 1 < rows_vis && top + r + 1 < count)
				gfx_fill_rect(list_card.x + (hi ? 36 : 24), ry + row_h - 2,
					      list_card.w - (hi ? 88 : 60), 1, t->border);
		}

		if (count > rows_vis) {
			int sb_h = list_card.h - (hi ? 64 : 48);
			int thumb_h = (sb_h * rows_vis) / count;
			int thumb_y;

			if (thumb_h < (hi ? 54 : 36)) thumb_h = hi ? 54 : 36;
			thumb_y = list_card.y + (hi ? 32 : 24) +
				  ((sb_h - thumb_h) * top) / (count - rows_vis);
			gfx_fill_rrect(list_card.x + list_card.w - (hi ? 24 : 18),
				       list_card.y + (hi ? 32 : 24),
				       hi ? 8 : 6, sb_h, hi ? 4 : 3, t->border);
			gfx_fill_rrect(list_card.x + list_card.w - (hi ? 24 : 18), thumb_y,
				       hi ? 8 : 6, thumb_h, hi ? 4 : 3, t->accent);
		}

		gfx_draw_button(&up_btn, "PAGE UP", sc, 0, 0, top <= 0);
		gfx_draw_button(&dn_btn, "PAGE DOWN", sc, 0, 0, top + rows_vis >= count);

		if (i == 0)
			gfx_transition_slide(1);
		else
			gfx_present();

		for (;;) {
			int ev = nova_input_poll(&in, &x, &y, &touching);

			if (check_back(ev, x, y, &back_btn))
				return;

			if (ev & NEV_VOLUP && top > 0) {
				top--;
				break;
			}
			if (ev & NEV_VOLDN && top + rows_vis < count) {
				top++;
				break;
			}

			if (ev & NEV_TAP) {
				dragging = 1;
				drag_y = y;

				if (nova_inside(&up_btn, x, y) && top > 0) {
					nova_haptic_tick();
					top -= rows_vis - 1;
					if (top < 0) top = 0;
					break;
				}
				if (nova_inside(&dn_btn, x, y) && top + rows_vis < count) {
					nova_haptic_tick();
					top += rows_vis - 1;
					if (top + rows_vis > count) top = count - rows_vis;
					if (top < 0) top = 0;
					break;
				}
			} else if (ev & NEV_RELEASE) {
				int dy = y - drag_y;
				if (dragging && dy > -22 && dy < 22 &&
				    nova_inside(&list_card, x, y)) {
					int row = (y - (list_card.y + (hi ? 20 : 14))) / row_h;
					if (row >= 0 && row < rows_vis && top + row < count) {
						nova_haptic_tick();
						storage_inspect_part(names[top + row],
								     sizes[top + row], touch_ok);
						nova_input_init(&in, touch_ok);
						i = 1;
						break;
					}
				}
				dragging = 0;
			} else if (touching && dragging) {
				int dy = y - drag_y;
				if (dy <= -row_h && top + rows_vis < count) {
					top++;
					drag_y = y;
					break;
				} else if (dy >= row_h && top > 0) {
					top--;
					drag_y = y;
					break;
				}
			}
			mdelay(10);
		}
	}
}

#define LOG_MAX_LINES	180
#define LOG_LINE_LEN	76

void nova_app_logs(int touch_ok)
{
	static char lines[LOG_MAX_LINES][LOG_LINE_LEN];
	struct nova_input in;
	struct nova_rect back_btn, card, btn_up, btn_dn, btn_end;
	int W = gfx_width(), H = gfx_height();
	int hi = gfx_is_fhd();
	int line_h = hi ? 38 : 24;
	int total = 0, top = 0, vis, first = 1;
	int x = 0, y = 0, touching;

#ifdef LOG_STORE_SUPPORT
	{
		u32 addr = current_buf_addr_get();
		u32 sz = current_buf_pl_lk_log_size_get();

		if (addr >= 0x40000000u && addr < 0xF0000000u && sz > 0 && sz <= 0x200000u) {
			const char *p = (const char *)(unsigned long)addr;
			u32 pos = 0;
			int col = 0;

			if (sz > 32768u)
				pos = sz - 32768u;

			while (pos < sz) {
				char ch = p[pos++];

				if (ch == '\r')
					continue;
				if (ch == '\n' || col >= LOG_LINE_LEN - 1) {
					if (col > 0) {
						lines[total % LOG_MAX_LINES][col] = '\0';
						total++;
						col = 0;
					}
					if (ch != '\n' && ch >= 0x20 && ch < 0x7f)
						lines[total % LOG_MAX_LINES][col++] = ch;
				} else if (ch >= 0x20 && ch < 0x7f) {
					lines[total % LOG_MAX_LINES][col++] = ch;
				}
			}
			if (col > 0) {
				lines[total % LOG_MAX_LINES][col] = '\0';
				total++;
			}
		}
	}
#endif

	card.x = hi ? 36 : 20;
	card.y = hi ? 228 : 160;
	card.w = W - 2 * card.x;
	card.h = H - (hi ? 426 : 300);
	vis = (card.h - (hi ? 48 : 32)) / line_h;

	{
		int gap = hi ? 32 : 32;
		int mx = hi ? 40 : 34;
		int bw = hi ? (W - 2 * mx - 2 * gap) / 3 : 196;

		btn_up.w = btn_dn.w = btn_end.w = bw;
		btn_up.h = btn_dn.h = btn_end.h = hi ? 104 : 72;
		btn_up.y = btn_dn.y = btn_end.y = H - (hi ? 160 : 114);
		btn_up.x = mx;
		btn_dn.x = mx + bw + gap;
		btn_end.x = W - mx - bw;
	}

	{
		int stored = total > LOG_MAX_LINES ? LOG_MAX_LINES : total;
		top = stored > vis ? stored - vis : 0;
	}

	nova_input_init(&in, touch_ok);

	for (;;) {
		const struct nova_theme *t = gfx_theme();
		int stored = total > LOG_MAX_LINES ? LOG_MAX_LINES : total;
		int base = total > LOG_MAX_LINES ? (total - LOG_MAX_LINES) : 0;
		int r;

		app_frame_bg("BOOT LOGS", &back_btn, touch_ok);
		gfx_draw_glass_panel(&card, hi ? 32 : 22, 215, 0);

		if (stored == 0) {
			gfx_draw_text_center(W / 2, card.y + card.h / 2 - 20, hi ? 3 : 2,
					     t->text_dim, "No RAM boot log available");
		} else {
			for (r = 0; r < vis && top + r < stored; r++) {
				const char *s = lines[(base + top + r) % LOG_MAX_LINES];
				u32 col = 0xD8E4F8;

				if (strstr(s, "ERR") || strstr(s, "FAIL") || strstr(s, "fail"))
					col = t->danger;
				else if (strstr(s, "NOVALK") || strstr(s, "BOOTMENU"))
					col = t->accent;
				else if (strstr(s, "OK") || strstr(s, "READY"))
					col = t->ok;

				gfx_draw_text_clip(card.x + (hi ? 26 : 18),
						   card.y + (hi ? 26 : 18) + r * line_h,
						   card.w - (hi ? 52 : 36), hi ? 2 : 1, col, s);
			}
		}

		gfx_draw_button(&btn_up, "UP", hi ? 3 : 2, 0, 0, top <= 0);
		gfx_draw_button(&btn_dn, "DOWN", hi ? 3 : 2, 0, 0, top + vis >= stored);
		gfx_draw_button(&btn_end, "LATEST", hi ? 3 : 2, 0, 1, 0);

		if (first) {
			first = 0;
			gfx_transition_slide(1);
		} else {
			gfx_present();
		}

		for (;;) {
			int ev = nova_input_poll(&in, &x, &y, &touching);

			if (check_back(ev, x, y, &back_btn))
				return;
			if ((ev & NEV_VOLUP) && top > 0) {
				top = top > 8 ? top - 8 : 0;
				break;
			}
			if ((ev & NEV_VOLDN) && top + vis < stored) {
				top += 8;
				if (top + vis > stored) top = stored - vis;
				break;
			}
			if (ev & NEV_TAP) {
				if (nova_inside(&btn_up, x, y) && top > 0) {
					nova_haptic_tick();
					top -= vis - 4;
					if (top < 0) top = 0;
					break;
				}
				if (nova_inside(&btn_dn, x, y) && top + vis < stored) {
					nova_haptic_tick();
					top += vis - 4;
					if (top + vis > stored) top = stored - vis;
					break;
				}
				if (nova_inside(&btn_end, x, y)) {
					nova_haptic_tick();
					top = stored > vis ? stored - vis : 0;
					break;
				}
			}
			mdelay(10);
		}
	}
}

static void diag_display_test(int touch_ok)
{
	static const u32 cols[5] = { 0xFF0000, 0x00FF00, 0x0000FF, 0xFFFFFF, 0x000000 };
	struct nova_input in;
	int W = gfx_width(), H = gfx_height();
	int hi = gfx_is_fhd();
	int mode = 0;
	int x = 0, y = 0, touching;

	nova_input_init(&in, touch_ok);

	while (mode < 7) {
		if (mode < 5) {
			gfx_fill_rect(0, 0, W, H, cols[mode]);
		} else if (mode == 5) {
			gfx_fill_vgrad(0, 0, W, H / 2, 0x2563EB, 0xEC4899);
			gfx_fill_vgrad(0, H / 2, W, H - H / 2, 0xEC4899, 0xFACC15);
		} else {
			int r, c, step = hi ? 120 : 80;
			for (r = 0; r < H; r += step)
				for (c = 0; c < W; c += step)
					gfx_fill_rect(c, r, step, step,
						      (((r / step) + (c / step)) & 1) ? 0xFFFFFF : 0x111827);
		}
		{
			int pw = hi ? 640 : 360;
			int ph = hi ? 84 : 56;
			gfx_draw_pill((W - pw) / 2, H - (hi ? 168 : 120), pw, ph, 0x0B1324, 0xFFFFFF,
				      "TAP NEXT  -  POWER EXIT", hi ? 3 : 2);
		}
		gfx_present_full();

		for (;;) {
			int ev = nova_input_poll(&in, &x, &y, &touching);
			if (ev & NEV_PWR)
				return;
			if (ev & (NEV_TAP | NEV_VOLUP | NEV_VOLDN)) {
				nova_haptic_tick();
				mode++;
				break;
			}
			mdelay(10);
		}
	}
}

void nova_app_diag(int touch_ok)
{
	struct nova_input in;
	struct nova_rect back_btn, tabs[3], canvas, btn_lcd, btn_vib, btn_clr;
	int W = gfx_width(), H = gfx_height();
	int hi = gfx_is_fhd();
	int mx = hi ? 40 : 24;
	int sc = hi ? 3 : 2;
	int tab = 0, first = 1;
	int px = -1, py = -1, last_x = -1, last_y = -1;
	int x = 0, y = 0, touching;
	ulong last_hw = 0;
	int i;

	for (i = 0; i < 3; i++) {
		int gap = hi ? 20 : 12;
		tabs[i].w = (W - 2 * mx - 2 * gap) / 3;
		tabs[i].h = hi ? 88 : 62;
		tabs[i].x = mx + i * (tabs[i].w + gap);
		tabs[i].y = hi ? 226 : 158;
	}

	canvas.x = mx;
	canvas.y = tabs[0].y + tabs[0].h + (hi ? 32 : 22);
	canvas.w = W - 2 * mx;
	canvas.h = H - (hi ? 680 : 480);

	btn_clr.w = hi ? 380 : 240;
	btn_clr.h = hi ? 96 : 66;
	btn_clr.x = (W - btn_clr.w) / 2;
	btn_clr.y = H - (hi ? 156 : 110);

	btn_lcd.w = W - 2 * (hi ? 72 : 48);
	btn_lcd.h = hi ? 156 : 110;
	btn_lcd.x = (W - btn_lcd.w) / 2;
	btn_lcd.y = canvas.y + (hi ? 132 : 78);

	btn_vib.w = W - 2 * (hi ? 72 : 48);
	btn_vib.h = hi ? 156 : 110;
	btn_vib.x = (W - btn_vib.w) / 2;
	btn_vib.y = canvas.y + (hi ? 700 : 498);

	nova_input_init(&in, touch_ok);

	for (;;) {
		const struct nova_theme *t = gfx_theme();
		static const char *const tlbl[3] = { "TOUCH", "DISPLAY", "HARDWARE" };

		app_frame_bg("DIAGNOSTICS", &back_btn, touch_ok);
		for (i = 0; i < 3; i++)
			gfx_draw_button(&tabs[i], tlbl[i], sc, 0, i == tab, 0);

		if (tab == 0) {
			char l0[104], l1[104];

			gfx_draw_glass_panel(&canvas, hi ? 34 : 24, 195, 0);
			gfx_draw_text_center(W / 2, canvas.y + (hi ? 28 : 20), sc, t->text_dim,
					     "Touch or drag anywhere inside box");
#ifdef MTK_TPD_SUPPORT
			tpd_diag_line(0, l0, sizeof(l0));
			tpd_diag_line(1, l1, sizeof(l1));
			gfx_draw_text_center(W / 2, canvas.y + canvas.h + (hi ? 28 : 18),
					     hi ? 2 : 2, t->accent, l0);
			gfx_draw_text_clip(mx, canvas.y + canvas.h + (hi ? 82 : 60),
					   W - 2 * mx, hi ? 2 : 1, t->text_dim, l1);
#else
			(void)l0; (void)l1;
#endif
			gfx_draw_button(&btn_clr, "CLEAR CANVAS", sc, 0, 0, 0);
			px = -1; py = -1;
		} else if (tab == 1) {
			struct nova_rect card = { mx, canvas.y, W - 2 * mx, hi ? 400 : 300 };

			gfx_draw_glass_panel(&card, hi ? 36 : 26, 180, 0);
			gfx_draw_text_center(W / 2, card.y + (hi ? 44 : 26), sc, t->text_dim,
					     "Full-screen RGB, gradient & grid check");
			gfx_draw_button(&btn_lcd, "START DISPLAY TEST", hi ? 4 : 3, 0, 1, 0);
		} else {
			struct nova_rect card = { mx, canvas.y, W - 2 * mx, hi ? 640 : 450 };
			int pad = hi ? 38 : 28;
			int pg = hi ? 28 : 28;
			int pw = (card.w - 2 * pad - 2 * pg) / 3;
			int ph = hi ? 88 : 62;
			int up_k = mtk_detect_key(MT65XX_MENU_SELECT_KEY);
			int dn_k = mtk_detect_key(MT65XX_MENU_OK_KEY);
			int pw_k = mtk_detect_key(MTK_PMIC_PWR_KEY);
			int mv = get_bat_volt(1);
			char b[48];

			gfx_draw_glass_panel(&card, hi ? 36 : 26, 180, 0);
			gfx_draw_text(card.x + pad, card.y + (hi ? 34 : 24), sc, t->accent,
				      "LIVE HARDWARE KEYS");
			gfx_draw_pill(card.x + pad, card.y + (hi ? 106 : 76), pw, ph,
				      up_k ? t->ok : t->surface_hi, 0xFFFFFF, "VOL +", sc);
			gfx_draw_pill(card.x + pad + pw + pg, card.y + (hi ? 106 : 76), pw, ph,
				      dn_k ? t->ok : t->surface_hi, 0xFFFFFF, "VOL -", sc);
			gfx_draw_pill(card.x + pad + 2 * (pw + pg), card.y + (hi ? 106 : 76), pw, ph,
				      pw_k ? t->ok : t->surface_hi, 0xFFFFFF, "POWER", sc);

			gfx_draw_text(card.x + pad, card.y + (hi ? 260 : 188), sc, t->accent,
				      "PMIC SENSORS");
			snprintf(b, sizeof(b), "Battery: %d mV (%d%%)", mv, nova_battery_percent(mv));
			gfx_draw_text(card.x + pad, card.y + (hi ? 334 : 236), sc, 0xFFFFFF, b);
			snprintf(b, sizeof(b), "Charger: %s",
				 pmic_chrdet_status() == KAL_TRUE ? "CONNECTED" : "DISCONNECTED");
			gfx_draw_text(card.x + pad, card.y + (hi ? 410 : 284), sc,
				      pmic_chrdet_status() == KAL_TRUE ? t->ok : t->text_dim, b);
			snprintf(b, sizeof(b), "Backlight DBV: %d%%", novalk_backlight_get_percent());
			gfx_draw_text(card.x + pad, card.y + (hi ? 486 : 332), sc, 0xFFFFFF, b);

			gfx_draw_button(&btn_vib, "TEST HAPTIC MOTOR", hi ? 4 : 3, 0, 1, 0);
		}

		if (first) {
			first = 0;
			gfx_transition_slide(1);
		} else {
			gfx_present();
		}

		for (;;) {
			int ev = nova_input_poll(&in, &x, &y, &touching);

			if (check_back(ev, x, y, &back_btn))
				return;

			if (ev & NEV_TAP) {
				int switched = 0;
				for (i = 0; i < 3; i++) {
					if (nova_inside(&tabs[i], x, y) && i != tab) {
						tab = i;
						nova_haptic_tick();
						switched = 1;
						break;
					}
				}
				if (switched)
					break;

				if (tab == 0 && nova_inside(&btn_clr, x, y)) {
					nova_haptic_tick();
					break;
				}
				if (tab == 1 && nova_inside(&btn_lcd, x, y)) {
					nova_haptic_tick();
					diag_display_test(touch_ok);
					nova_input_init(&in, touch_ok);
					break;
				}
				if (tab == 2 && nova_inside(&btn_vib, x, y)) {
					nova_haptic_pulse(90);
				}
			}

			if (tab == 0 && touching && nova_inside(&canvas, x, y)) {
				char pt[40];

				if (px >= 0)
					gfx_draw_capsule(px, py, x, y, hi ? 7 : 5, t->accent);
				else
					gfx_fill_circle(x, y, hi ? 9 : 6, 0xFFFFFF);
				px = x;
				py = y;
				last_x = x;
				last_y = y;

				gfx_fill_rect(canvas.x + 16, canvas.y + canvas.h - (hi ? 62 : 42),
					      canvas.w - 32, hi ? 50 : 34, 0x0B1324);
				snprintf(pt, sizeof(pt), "X=%d   Y=%d", last_x, last_y);
				gfx_draw_text_center(W / 2, canvas.y + canvas.h - (hi ? 58 : 40),
						     sc, 0xFFFFFF, pt);
				gfx_present();
			} else if (tab == 0 && !touching) {
				px = -1;
				py = -1;
			}

			if (tab == 2 && get_timer(last_hw) >= 150) {
				last_hw = get_timer(0);
				break;
			}
			mdelay(8);
		}
	}
}

void nova_app_settings(int touch_ok)
{
	struct novalk_prefs prefs;
	struct nova_input in;
	struct nova_rect back_btn, sw[NOVALK_THEME_COUNT];
	struct nova_rect slider_r, row_hap, row_tmo, row_diag;
	struct nova_rect theme_card, bl_card;
	int W = gfx_width();
	int hi = gfx_is_fhd();
	int mx = hi ? 40 : 24;
	int pad = hi ? 36 : 24;
	int sc = hi ? 3 : 2;
	int first = 1, i;
	int x = 0, y = 0, touching;
	int dragging_bl = 0;

	lockstore_get_prefs(&prefs);

	theme_card.x = mx; theme_card.y = hi ? 228 : 160;
	theme_card.w = W - 2 * mx; theme_card.h = hi ? 326 : 232;

	for (i = 0; i < NOVALK_THEME_COUNT; i++) {
		int sw_w = hi ? 156 : 104;
		int smx = hi ? 76 : 48;
		int gap = (W - 2 * smx - NOVALK_THEME_COUNT * sw_w) / (NOVALK_THEME_COUNT - 1);
		sw[i].x = smx + i * (sw_w + gap);
		sw[i].y = theme_card.y + (hi ? 128 : 96);
		sw[i].w = sw_w;
		sw[i].h = sw_w;
	}

	bl_card.x = mx; bl_card.y = theme_card.y + theme_card.h + (hi ? 32 : 20);
	bl_card.w = W - 2 * mx; bl_card.h = hi ? 270 : 194;

	slider_r.x = hi ? 76 : 48; slider_r.y = bl_card.y + (hi ? 120 : 80);
	slider_r.w = W - 2 * slider_r.x; slider_r.h = hi ? 92 : 64;

	row_hap.x = mx; row_hap.y = bl_card.y + bl_card.h + (hi ? 32 : 20);
	row_hap.w = W - 2 * mx; row_hap.h = hi ? 160 : 108;

	row_tmo.x = mx; row_tmo.y = row_hap.y + row_hap.h + (hi ? 28 : 20);
	row_tmo.w = W - 2 * mx; row_tmo.h = hi ? 160 : 108;

	row_diag.x = mx; row_diag.y = row_tmo.y + row_tmo.h + (hi ? 28 : 20);
	row_diag.w = W - 2 * mx; row_diag.h = hi ? 160 : 108;

	nova_input_init(&in, touch_ok);

	for (;;) {
		const struct nova_theme *t = gfx_theme();
		char b[32];

		app_frame_bg("SETTINGS", &back_btn, touch_ok);

		gfx_draw_glass_panel(&theme_card, hi ? 36 : 26, 180, 0);
		gfx_draw_text(theme_card.x + pad, theme_card.y + (hi ? 28 : 20), sc, t->accent,
			      "WALLPAPER & ACCENT THEME");
		gfx_draw_text_right(theme_card.x + theme_card.w - pad, theme_card.y + (hi ? 28 : 20),
				    sc, 0xFFFFFF, t->name);
		for (i = 0; i < NOVALK_THEME_COUNT; i++) {
			const struct nova_theme *ti = gfx_theme_by_id(i);
			int sel = (i == (int)prefs.theme_id);

			gfx_fill_rrect_vgrad(sw[i].x, sw[i].y, sw[i].w, sw[i].h, hi ? 34 : 24,
					     ti->accent, ti->accent_dim);
			gfx_stroke_rrect(sw[i].x, sw[i].y, sw[i].w, sw[i].h, hi ? 34 : 24,
					 sel ? (hi ? 6 : 4) : 1, sel ? 0xFFFFFF : ti->border_hi);
			if (sel)
				gfx_fill_circle(sw[i].x + sw[i].w / 2,
						sw[i].y + sw[i].h / 2, hi ? 18 : 12, 0xFFFFFF);
		}

		gfx_draw_glass_panel(&bl_card, hi ? 36 : 26, 180, 0);
		gfx_draw_text(bl_card.x + pad, bl_card.y + (hi ? 28 : 20), sc, t->accent,
			      "SCREEN BRIGHTNESS");
		snprintf(b, sizeof(b), "%u%%", (unsigned)prefs.brightness);
		gfx_draw_text_right(bl_card.x + bl_card.w - pad, bl_card.y + (hi ? 28 : 20),
				    sc, 0xFFFFFF, b);
		gfx_draw_slider(slider_r.x, slider_r.y, slider_r.w, slider_r.h,
				(int)prefs.brightness);

		gfx_draw_glass_panel(&row_hap, hi ? 34 : 24, 180, 0);
		gfx_draw_text(row_hap.x + pad, row_hap.y + (hi ? 30 : 22), sc, 0xFFFFFF,
			      "Haptic Feedback");
		gfx_draw_text(row_hap.x + pad, row_hap.y + (hi ? 94 : 58), hi ? 2 : 2, t->text_dim,
			      "PMIC vibration on touch");
		gfx_draw_toggle(row_hap.x + row_hap.w - (hi ? 168 : 116),
				row_hap.y + (row_hap.h - (hi ? 68 : 48)) / 2,
				hi ? 132 : 90, hi ? 68 : 48, prefs.haptics);

		gfx_draw_glass_panel(&row_tmo, hi ? 34 : 24, 180, 0);
		gfx_draw_text(row_tmo.x + pad, row_tmo.y + (hi ? 30 : 22), sc, 0xFFFFFF,
			      "Auto-Boot Timer");
		gfx_draw_text(row_tmo.x + pad, row_tmo.y + (hi ? 94 : 58), hi ? 2 : 2, t->text_dim,
			      "Boot Android automatically");
		if (prefs.boot_timeout)
			snprintf(b, sizeof(b), "%u SEC", (unsigned)prefs.boot_timeout);
		else
			snprintf(b, sizeof(b), "OFF");
		gfx_draw_pill(row_tmo.x + row_tmo.w - (hi ? 220 : 140),
			      row_tmo.y + (row_tmo.h - (hi ? 74 : 52)) / 2,
			      hi ? 184 : 114, hi ? 74 : 52,
			      prefs.boot_timeout ? t->accent : t->surface_hi,
			      prefs.boot_timeout ? t->bg_top : 0xFFFFFF, b, sc);

		gfx_draw_glass_panel(&row_diag, hi ? 34 : 24, 180, 0);
		gfx_draw_text(row_diag.x + pad, row_diag.y + (hi ? 30 : 22), sc, 0xFFFFFF,
			      "Boot Touch Diag");
		gfx_draw_text(row_diag.x + pad, row_diag.y + (hi ? 94 : 58), hi ? 2 : 2, t->text_dim,
			      "Show sensor line on boot menu");
		gfx_draw_toggle(row_diag.x + row_diag.w - (hi ? 168 : 116),
				row_diag.y + (row_diag.h - (hi ? 68 : 48)) / 2,
				hi ? 132 : 90, hi ? 68 : 48, prefs.touch_diag);

		gfx_draw_text_center(W / 2, row_diag.y + row_diag.h + (hi ? 64 : 40), sc, t->text_dim,
				     lockstore_writable() ?
				     "Settings persist across reboots" :
				     "Session mode (flash read-only)");

		if (first) {
			first = 0;
			gfx_transition_slide(1);
		} else {
			gfx_present();
		}

		for (;;) {
			int ev = nova_input_poll(&in, &x, &y, &touching);

			if (check_back(ev, x, y, &back_btn)) {
				lockstore_save_prefs(&prefs);
				return;
			}

			if (ev & NEV_TAP) {
				int changed = 0;

				for (i = 0; i < NOVALK_THEME_COUNT; i++) {
					if (nova_inside(&sw[i], x, y)) {
						prefs.theme_id = (u8)i;
						gfx_set_theme(i);
						lockstore_save_prefs(&prefs);
						nova_haptic_tick();
						changed = 1;
						break;
					}
				}
				if (changed)
					break;

				if (nova_inside(&slider_r, x, y)) {
					dragging_bl = 1;
				} else if (nova_inside(&row_hap, x, y)) {
					prefs.haptics = prefs.haptics ? 0 : 1;
					nova_haptic_set_enabled(prefs.haptics);
					if (prefs.haptics)
						nova_haptic_confirm();
					lockstore_save_prefs(&prefs);
					break;
				} else if (nova_inside(&row_tmo, x, y)) {
					if (prefs.boot_timeout == 0) prefs.boot_timeout = 5;
					else if (prefs.boot_timeout == 5) prefs.boot_timeout = 10;
					else if (prefs.boot_timeout == 10) prefs.boot_timeout = 15;
					else prefs.boot_timeout = 0;
					nova_haptic_tick();
					lockstore_save_prefs(&prefs);
					break;
				} else if (nova_inside(&row_diag, x, y)) {
					prefs.touch_diag = prefs.touch_diag ? 0 : 1;
					nova_haptic_tick();
					lockstore_save_prefs(&prefs);
					break;
				}
			}

			if (dragging_bl && touching) {
				int pct = 15 + ((x - slider_r.x) * 85) / slider_r.w;
				if (pct < 15) pct = 15;
				if (pct > 100) pct = 100;
				if (pct != (int)prefs.brightness) {
					prefs.brightness = (u8)pct;
					novalk_backlight_set_percent(pct);
					break;
				}
			} else if (dragging_bl && !touching) {
				dragging_bl = 0;
				lockstore_save_prefs(&prefs);
			}

			mdelay(10);
		}
	}
}
