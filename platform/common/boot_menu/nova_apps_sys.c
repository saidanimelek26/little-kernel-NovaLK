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
	int hy = NOVA_STATUS_BAR_H + 14;

	gfx_draw_wallpaper();
	gfx_draw_status_bar(NULL, touch_ok);

	back_btn->x = 22;
	back_btn->y = hy;
	back_btn->w = 136;
	back_btn->h = 56;
	gfx_draw_glass_panel(back_btn, 18, 175, 0);
	gfx_draw_icon(ICON_BACK, back_btn->x + 28, back_btn->y + back_btn->h / 2, 22, t->accent);
	gfx_draw_text(back_btn->x + 48, back_btn->y + 12, 2, 0xFFFFFF, "BACK");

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

static void info_draw_all(struct nova_rect *back_btn, int touch_ok)
{
	const struct nova_theme *t = gfx_theme();
	int W = gfx_width();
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

	c1.x = 24; c1.y = 160; c1.w = W - 48; c1.h = 174;
	gfx_draw_glass_panel(&c1, 26, 185, 0);
	gfx_draw_text(c1.x + 24, c1.y + 18, 2, t->accent, "POWER & BATTERY");
	if (pct < 0)
		pct = 0;
	snprintf(buf, sizeof(buf), "%d%%", pct);
	gfx_draw_text_shadow(c1.x + 24, c1.y + 58, 4, chg ? t->ok : 0xFFFFFF, buf);
	snprintf(buf, sizeof(buf), "%d mV   %s", mv > 0 ? mv : 0,
		 chg ? "CHARGING" : "DISCHARGING");
	gfx_draw_text_right(c1.x + c1.w - 24, c1.y + 72, 2,
			    chg ? t->ok : t->text_dim, buf);
	gfx_draw_progress(c1.x + 24, c1.y + 136, c1.w - 48, 16, pct,
			  t->border, chg ? t->ok : t->accent);

	c2.x = 24; c2.y = 356; c2.w = W - 48; c2.h = 446;
	gfx_draw_glass_panel(&c2, 26, 180, 0);
	gfx_draw_text(c2.x + 24, c2.y + 18, 2, t->accent, "HARDWARE & PLATFORM");

	y = c2.y + 66;
	gfx_draw_text(c2.x + 24, y, 2, t->text_dim, "DEVICE");
#ifdef TARGET_X665E_H6126
	gfx_draw_text_right(c2.x + c2.w - 24, y, 2, 0xFFFFFF, "Infinix Hot 12i (X665E)");
#else
	gfx_draw_text_right(c2.x + c2.w - 24, y, 2, 0xFFFFFF, "Realme C21 (RMX3201)");
#endif
	y += 50;

	gfx_draw_text(c2.x + 24, y, 2, t->text_dim, "SOC / REV");
	snprintf(buf, sizeof(buf), "MT6765  0x%04X / 0x%04X",
		 mt_get_chip_hw_ver(), mt_get_chip_sw_ver());
	gfx_draw_text_right(c2.x + c2.w - 24, y, 2, 0xFFFFFF, buf);
	y += 50;

	gfx_draw_text(c2.x + 24, y, 2, t->text_dim, "MEMORY");
	snprintf(buf, sizeof(buf), "%u MB RAM", (unsigned)ram);
	gfx_draw_text_right(c2.x + c2.w - 24, y, 2, 0xFFFFFF, buf);
	y += 50;

	gfx_draw_text(c2.x + 24, y, 2, t->text_dim, "BOOTLOADER");
	gfx_draw_text_right(c2.x + c2.w - 24, y, 2,
			    unlocked ? t->ok : t->warn,
			    unlocked ? "UNLOCKED" : "LOCKED");
	y += 50;

	pl[0] = '\0';
	if (g_boot_arg) {
		for (i = 0; i < (int)sizeof(pl) - 1 &&
			    i < (int)sizeof(g_boot_arg->pl_version) &&
			    g_boot_arg->pl_version[i] >= 0x20 &&
			    g_boot_arg->pl_version[i] < 0x7f; i++)
			pl[i] = (char)g_boot_arg->pl_version[i];
		pl[i] = '\0';
	}
	gfx_draw_text(c2.x + 24, y, 2, t->text_dim, "PRELOADER");
	gfx_draw_text_right(c2.x + c2.w - 24, y, 2, 0xFFFFFF, pl[0] ? pl : "N/A");
	y += 50;

	gfx_draw_text(c2.x + 24, y, 2, t->text_dim, "SERIAL");
	gfx_draw_text_right(c2.x + c2.w - 24, y, 2, 0xFFFFFF,
			    (sn_buf[0] && strcmp(sn_buf, "0123456789ABCDEF") != 0) ?
			    sn_buf : "UNAVAILABLE");
	y += 50;

	gfx_draw_text(c2.x + 24, y, 2, t->text_dim, "DISPLAY");
	snprintf(buf, sizeof(buf), "%d x %d  %d%% BL",
		 W, gfx_height(), novalk_backlight_get_percent());
	gfx_draw_text_right(c2.x + c2.w - 24, y, 2, 0xFFFFFF, buf);

	c3.x = 24; c3.y = 824; c3.w = W - 48; c3.h = 310;
	gfx_draw_glass_panel(&c3, 26, 180, 0);
	gfx_draw_text(c3.x + 24, c3.y + 18, 2, t->accent, "RUNTIME & SECURITY");

	y = c3.y + 66;
	gfx_draw_text(c3.x + 24, y, 2, t->text_dim, "TOUCH IC");
#ifdef MTK_TPD_SUPPORT
	if (tpd_available()) {
		snprintf(buf, sizeof(buf), "%s  %s", tpd_name(),
			 tpd_get_diag()->handshake_ok ? "OK" : "ACTIVE");
		gfx_draw_text_right(c3.x + c3.w - 24, y, 2, t->ok, buf);
	} else {
		gfx_draw_text_right(c3.x + c3.w - 24, y, 2, t->danger, "OFFLINE");
	}
#else
	gfx_draw_text_right(c3.x + c3.w - 24, y, 2, t->text_dim, "DISABLED");
#endif
	y += 50;

	gfx_draw_text(c3.x + 24, y, 2, t->text_dim, "MENU LOCK");
	gfx_draw_text_right(c3.x + c3.w - 24, y, 2,
			    lockstore_enabled() ? t->ok : t->text_dim,
			    lockstore_enabled() ?
			    (lockstore_type() == LOCK_PATTERN ? "PATTERN" : "PIN") : "OFF");
	y += 50;

	gfx_draw_text(c3.x + 24, y, 2, t->text_dim, "UPTIME");
	nova_fmt_hms(buf, sizeof(buf), nova_uptime_s());
	gfx_draw_text_right(c3.x + c3.w - 24, y, 2, 0xFFFFFF, buf);
	y += 50;

	memset(&tm, 0, sizeof(tm));
	rtc_get_time(&tm);
	gfx_draw_text(c3.x + 24, y, 2, t->text_dim, "RTC CLOCK");
	snprintf(buf, sizeof(buf), "%04u-%02u-%02u %02u:%02u:%02u",
		 (unsigned)tm.tm_year, (unsigned)tm.tm_mon, (unsigned)tm.tm_mday,
		 (unsigned)tm.tm_hour, (unsigned)tm.tm_min, (unsigned)tm.tm_sec);
	gfx_draw_text_right(c3.x + c3.w - 24, y, 2, t->accent, buf);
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
#define PART_ROW_H	64

static void storage_inspect_part(const char *name, u64 size, int touch_ok)
{
	static u8 dump[128] __attribute__((aligned(64)));
	struct nova_input in;
	struct nova_rect back_btn, meta, hex;
	int W = gfx_width();
	ssize_t rd;
	char buf[64];
	int r, c, x = 0, y = 0, touching;

	memset(dump, 0, sizeof(dump));
	rd = partition_read(name, 0, dump, sizeof(dump));

	app_frame_bg("INSPECT", &back_btn, touch_ok);

	meta.x = 24; meta.y = 160; meta.w = W - 48; meta.h = 220;
	gfx_draw_glass_panel(&meta, 24, 185, 1);
	gfx_draw_text(meta.x + 24, meta.y + 20, 3, gfx_theme()->accent, name);
	nova_fmt_size(buf, sizeof(buf), size);
	gfx_draw_text(meta.x + 24, meta.y + 84, 2, 0xFFFFFF, "SIZE");
	gfx_draw_text_right(meta.x + meta.w - 24, meta.y + 84, 2, 0xFFFFFF, buf);
	snprintf(buf, sizeof(buf), "%llu bytes", (unsigned long long)size);
	gfx_draw_text(meta.x + 24, meta.y + 126, 2, gfx_theme()->text_dim, "EXACT");
	gfx_draw_text_right(meta.x + meta.w - 24, meta.y + 126, 2, gfx_theme()->text_dim, buf);
	snprintf(buf, sizeof(buf), "%llu sectors (512B)", (unsigned long long)(size / 512ULL));
	gfx_draw_text(meta.x + 24, meta.y + 168, 2, gfx_theme()->text_dim, "BLOCKS");
	gfx_draw_text_right(meta.x + meta.w - 24, meta.y + 168, 2, gfx_theme()->text_dim, buf);

	hex.x = 24; hex.y = 404; hex.w = W - 48; hex.h = 620;
	gfx_draw_glass_panel(&hex, 24, 190, 0);
	gfx_draw_text(hex.x + 24, hex.y + 18, 2, gfx_theme()->accent,
		      "HEADER HEX DUMP (FIRST 128 BYTES)");

	if (rd <= 0) {
		gfx_draw_text_center(W / 2, hex.y + 260, 2, gfx_theme()->danger,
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
			gfx_draw_text(hex.x + 24, hex.y + 68 + r * 32, 1, 0xE2ECFF, line);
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

	list_card.x = 24;
	list_card.y = 216;
	list_card.w = W - 48;
	list_card.h = H - 366;
	rows_vis = (list_card.h - 24) / PART_ROW_H;

	up_btn.w = dn_btn.w = 240;
	up_btn.h = dn_btn.h = 74;
	up_btn.y = dn_btn.y = H - 120;
	up_btn.x = W / 2 - 240 - 16;
	dn_btn.x = W / 2 + 16;

	nova_input_init(&in, touch_ok);

	for (i = 0; ; i++) {
		int r;
		const struct nova_theme *t = gfx_theme();

		app_frame_bg("STORAGE", &back_btn, touch_ok);
		gfx_draw_text_center(W / 2, 166, 2, t->text_dim, summary);
		gfx_draw_glass_panel(&list_card, 26, 178, 0);

		for (r = 0; r < rows_vis && top + r < count; r++) {
			int idx = top + r;
			int ry = list_card.y + 14 + r * PART_ROW_H;
			char szb[24];

			gfx_draw_text_clip(list_card.x + 26, ry + 14, 340, 2, 0xFFFFFF, names[idx]);
			nova_fmt_size(szb, sizeof(szb), sizes[idx]);
			gfx_draw_text_right(list_card.x + list_card.w - 44, ry + 14, 2, t->accent, szb);
			if (r + 1 < rows_vis && top + r + 1 < count)
				gfx_fill_rect(list_card.x + 24, ry + PART_ROW_H - 2,
					      list_card.w - 60, 1, t->border);
		}

		if (count > rows_vis) {
			int sb_h = list_card.h - 48;
			int thumb_h = (sb_h * rows_vis) / count;
			int thumb_y;

			if (thumb_h < 36) thumb_h = 36;
			thumb_y = list_card.y + 24 +
				  ((sb_h - thumb_h) * top) / (count - rows_vis);
			gfx_fill_rrect(list_card.x + list_card.w - 18, list_card.y + 24,
				       6, sb_h, 3, t->border);
			gfx_fill_rrect(list_card.x + list_card.w - 18, thumb_y,
				       6, thumb_h, 3, t->accent);
		}

		gfx_draw_button(&up_btn, "PAGE UP", 2, 0, 0, top <= 0);
		gfx_draw_button(&dn_btn, "PAGE DOWN", 2, 0, 0, top + rows_vis >= count);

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
					int row = (y - (list_card.y + 14)) / PART_ROW_H;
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
				if (dy <= -PART_ROW_H && top + rows_vis < count) {
					top++;
					drag_y = y;
					break;
				} else if (dy >= PART_ROW_H && top > 0) {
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

	card.x = 20;
	card.y = 160;
	card.w = W - 40;
	card.h = H - 300;
	vis = (card.h - 32) / 24;

	btn_up.w = btn_dn.w = btn_end.w = 196;
	btn_up.h = btn_dn.h = btn_end.h = 72;
	btn_up.y = btn_dn.y = btn_end.y = H - 114;
	btn_up.x = 34;
	btn_dn.x = 34 + 196 + 32;
	btn_end.x = W - 34 - 196;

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
		gfx_draw_glass_panel(&card, 22, 215, 0);

		if (stored == 0) {
			gfx_draw_text_center(W / 2, card.y + card.h / 2 - 16, 2,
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

				gfx_draw_text_clip(card.x + 18, card.y + 18 + r * 24,
						   card.w - 36, 1, col, s);
			}
		}

		gfx_draw_button(&btn_up, "UP", 2, 0, 0, top <= 0);
		gfx_draw_button(&btn_dn, "DOWN", 2, 0, 0, top + vis >= stored);
		gfx_draw_button(&btn_end, "LATEST", 2, 0, 1, 0);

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
			int r, c;
			for (r = 0; r < H; r += 80)
				for (c = 0; c < W; c += 80)
					gfx_fill_rect(c, r, 80, 80,
						      (((r / 80) + (c / 80)) & 1) ? 0xFFFFFF : 0x111827);
		}
		gfx_draw_pill((W - 360) / 2, H - 120, 360, 56, 0x0B1324, 0xFFFFFF,
			      "TAP NEXT  -  POWER EXIT", 2);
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
	int tab = 0, first = 1;
	int px = -1, py = -1, last_x = -1, last_y = -1;
	int x = 0, y = 0, touching;
	ulong last_hw = 0;
	int i;

	for (i = 0; i < 3; i++) {
		tabs[i].w = (W - 48 - 24) / 3;
		tabs[i].h = 62;
		tabs[i].x = 24 + i * (tabs[i].w + 12);
		tabs[i].y = 158;
	}

	canvas.x = 24;
	canvas.y = 242;
	canvas.w = W - 48;
	canvas.h = H - 480;

	btn_clr.w = 240; btn_clr.h = 66;
	btn_clr.x = (W - 240) / 2; btn_clr.y = H - 110;

	btn_lcd.w = W - 96; btn_lcd.h = 110;
	btn_lcd.x = 48; btn_lcd.y = 320;

	btn_vib.w = W - 96; btn_vib.h = 110;
	btn_vib.x = 48; btn_vib.y = 740;

	nova_input_init(&in, touch_ok);

	for (;;) {
		const struct nova_theme *t = gfx_theme();
		static const char *const tlbl[3] = { "TOUCH", "DISPLAY", "HARDWARE" };

		app_frame_bg("DIAGNOSTICS", &back_btn, touch_ok);
		for (i = 0; i < 3; i++)
			gfx_draw_button(&tabs[i], tlbl[i], 2, 0, i == tab, 0);

		if (tab == 0) {
			char l0[104], l1[104];

			gfx_draw_glass_panel(&canvas, 24, 195, 0);
			gfx_draw_text_center(W / 2, canvas.y + 20, 2, t->text_dim,
					     "Touch or drag anywhere inside box");
#ifdef MTK_TPD_SUPPORT
			tpd_diag_line(0, l0, sizeof(l0));
			tpd_diag_line(1, l1, sizeof(l1));
			gfx_draw_text_center(W / 2, canvas.y + canvas.h + 18, 2, t->accent, l0);
			gfx_draw_text_clip(24, canvas.y + canvas.h + 60, W - 48, 1, t->text_dim, l1);
#else
			(void)l0; (void)l1;
#endif
			gfx_draw_button(&btn_clr, "CLEAR CANVAS", 2, 0, 0, 0);
			px = -1; py = -1;
		} else if (tab == 1) {
			struct nova_rect card = { 24, 242, W - 48, 300 };

			gfx_draw_glass_panel(&card, 26, 180, 0);
			gfx_draw_text_center(W / 2, 268, 2, t->text_dim,
					     "Full-screen RGB, gradient & grid check");
			gfx_draw_button(&btn_lcd, "START DISPLAY TEST", 3, 0, 1, 0);
		} else {
			struct nova_rect card = { 24, 242, W - 48, 450 };
			int up_k = mtk_detect_key(MT65XX_MENU_SELECT_KEY);
			int dn_k = mtk_detect_key(MT65XX_MENU_OK_KEY);
			int pw_k = mtk_detect_key(MTK_PMIC_PWR_KEY);
			int mv = get_bat_volt(1);
			char b[48];

			gfx_draw_glass_panel(&card, 26, 180, 0);
			gfx_draw_text(card.x + 28, card.y + 24, 2, t->accent, "LIVE HARDWARE KEYS");
			gfx_draw_pill(card.x + 28, card.y + 76, 186, 62,
				      up_k ? t->ok : t->surface_hi, 0xFFFFFF, "VOL +", 2);
			gfx_draw_pill(card.x + 242, card.y + 76, 186, 62,
				      dn_k ? t->ok : t->surface_hi, 0xFFFFFF, "VOL -", 2);
			gfx_draw_pill(card.x + 456, card.y + 76, 186, 62,
				      pw_k ? t->ok : t->surface_hi, 0xFFFFFF, "POWER", 2);

			gfx_draw_text(card.x + 28, card.y + 188, 2, t->accent, "PMIC SENSORS");
			snprintf(b, sizeof(b), "Battery: %d mV (%d%%)", mv, nova_battery_percent(mv));
			gfx_draw_text(card.x + 28, card.y + 236, 2, 0xFFFFFF, b);
			snprintf(b, sizeof(b), "Charger: %s",
				 pmic_chrdet_status() == KAL_TRUE ? "CONNECTED" : "DISCONNECTED");
			gfx_draw_text(card.x + 28, card.y + 284, 2,
				      pmic_chrdet_status() == KAL_TRUE ? t->ok : t->text_dim, b);
			snprintf(b, sizeof(b), "Backlight DBV: %d%%", novalk_backlight_get_percent());
			gfx_draw_text(card.x + 28, card.y + 332, 2, 0xFFFFFF, b);

			gfx_draw_button(&btn_vib, "TEST HAPTIC MOTOR", 3, 0, 1, 0);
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
					gfx_draw_capsule(px, py, x, y, 5, t->accent);
				else
					gfx_fill_circle(x, y, 6, 0xFFFFFF);
				px = x;
				py = y;
				last_x = x;
				last_y = y;

				gfx_fill_rect(canvas.x + 12, canvas.y + canvas.h - 42,
					      canvas.w - 24, 34, 0x0B1324);
				snprintf(pt, sizeof(pt), "X=%d   Y=%d", last_x, last_y);
				gfx_draw_text_center(W / 2, canvas.y + canvas.h - 40, 2, 0xFFFFFF, pt);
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
	int W = gfx_width();
	int first = 1, i;
	int x = 0, y = 0, touching;
	int dragging_bl = 0;

	lockstore_get_prefs(&prefs);

	for (i = 0; i < NOVALK_THEME_COUNT; i++) {
		int sw_w = 104;
		int gap = (W - 96 - NOVALK_THEME_COUNT * sw_w) / (NOVALK_THEME_COUNT - 1);
		sw[i].x = 48 + i * (sw_w + gap);
		sw[i].y = 256;
		sw[i].w = sw_w;
		sw[i].h = 104;
	}

	slider_r.x = 48; slider_r.y = 492; slider_r.w = W - 96; slider_r.h = 64;

	row_hap.x = 24; row_hap.y = 626; row_hap.w = W - 48; row_hap.h = 108;
	row_tmo.x = 24; row_tmo.y = 754; row_tmo.w = W - 48; row_tmo.h = 108;
	row_diag.x = 24; row_diag.y = 882; row_diag.w = W - 48; row_diag.h = 108;

	nova_input_init(&in, touch_ok);

	for (;;) {
		const struct nova_theme *t = gfx_theme();
		struct nova_rect theme_card = { 24, 160, W - 48, 232 };
		struct nova_rect bl_card = { 24, 412, W - 48, 194 };
		char b[32];

		app_frame_bg("SETTINGS", &back_btn, touch_ok);

		gfx_draw_glass_panel(&theme_card, 26, 180, 0);
		gfx_draw_text(theme_card.x + 24, theme_card.y + 20, 2, t->accent,
			      "WALLPAPER & ACCENT THEME");
		gfx_draw_text_right(theme_card.x + theme_card.w - 24, theme_card.y + 20,
				    2, 0xFFFFFF, t->name);
		for (i = 0; i < NOVALK_THEME_COUNT; i++) {
			const struct nova_theme *ti = gfx_theme_by_id(i);
			int sel = (i == (int)prefs.theme_id);

			gfx_fill_rrect_vgrad(sw[i].x, sw[i].y, sw[i].w, sw[i].h, 24,
					     ti->accent, ti->accent_dim);
			gfx_stroke_rrect(sw[i].x, sw[i].y, sw[i].w, sw[i].h, 24,
					 sel ? 4 : 1, sel ? 0xFFFFFF : ti->border_hi);
			if (sel)
				gfx_fill_circle(sw[i].x + sw[i].w / 2,
						sw[i].y + sw[i].h / 2, 12, 0xFFFFFF);
		}

		gfx_draw_glass_panel(&bl_card, 26, 180, 0);
		gfx_draw_text(bl_card.x + 24, bl_card.y + 20, 2, t->accent, "SCREEN BRIGHTNESS");
		snprintf(b, sizeof(b), "%u%%", (unsigned)prefs.brightness);
		gfx_draw_text_right(bl_card.x + bl_card.w - 24, bl_card.y + 20, 2, 0xFFFFFF, b);
		gfx_draw_slider(slider_r.x, slider_r.y, slider_r.w, slider_r.h,
				(int)prefs.brightness);

		gfx_draw_glass_panel(&row_hap, 24, 180, 0);
		gfx_draw_text(row_hap.x + 26, row_hap.y + 22, 2, 0xFFFFFF, "Haptic Feedback");
		gfx_draw_text(row_hap.x + 26, row_hap.y + 58, 2, t->text_dim,
			      "PMIC vibration on touch");
		gfx_draw_toggle(row_hap.x + row_hap.w - 116, row_hap.y + 30,
				90, 48, prefs.haptics);

		gfx_draw_glass_panel(&row_tmo, 24, 180, 0);
		gfx_draw_text(row_tmo.x + 26, row_tmo.y + 22, 2, 0xFFFFFF, "Auto-Boot Timer");
		gfx_draw_text(row_tmo.x + 26, row_tmo.y + 58, 2, t->text_dim,
			      "Boot Android automatically");
		if (prefs.boot_timeout)
			snprintf(b, sizeof(b), "%u SEC", (unsigned)prefs.boot_timeout);
		else
			snprintf(b, sizeof(b), "OFF");
		gfx_draw_pill(row_tmo.x + row_tmo.w - 140, row_tmo.y + 28, 114, 52,
			      prefs.boot_timeout ? t->accent : t->surface_hi,
			      prefs.boot_timeout ? t->bg_top : 0xFFFFFF, b, 2);

		gfx_draw_glass_panel(&row_diag, 24, 180, 0);
		gfx_draw_text(row_diag.x + 26, row_diag.y + 22, 2, 0xFFFFFF, "Boot Touch Diag");
		gfx_draw_text(row_diag.x + 26, row_diag.y + 58, 2, t->text_dim,
			      "Show sensor line on boot menu");
		gfx_draw_toggle(row_diag.x + row_diag.w - 116, row_diag.y + 30,
				90, 48, prefs.touch_diag);

		gfx_draw_text_center(W / 2, 1030, 2, t->text_dim,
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

void nova_app_wifi(int touch_ok)
{
	static char lines[20][46];
	struct nova_input in;
	struct nova_rect back_btn, card, btn[4];
	int stage_ok[4] = { -1, -1, -1, -1 };
	const char *title = NULL;
	int W = gfx_width(), H = gfx_height();
	int count = 0, ran = 0, ok = 0, first = 1;
	int x = 0, y = 0, touching, i;

	card.x = 24;
	card.y = 228;
	card.w = W - 48;
	card.h = H - 560;

	for (i = 0; i < 4; i++) {
		btn[i].w = (W - 48 - 20) / 2;
		btn[i].h = 92;
		btn[i].x = 24 + (i % 2) * (btn[i].w + 20);
		btn[i].y = H - 252 + (i / 2) * 112;
	}

	nova_input_init(&in, touch_ok);

	for (;;) {
		const struct nova_theme *t = gfx_theme();
		static const char *const slbl[4] = {
			"STAGE 1: PROBE", "STAGE 2: MCU", "STAGE 3: BTIF", "STAGE 4: WIFI ON"
		};

		app_frame_bg("WI-FI CONSYS", &back_btn, touch_ok);

		for (i = 0; i < 4; i++) {
			int pw = (W - 48 - 36) / 4;
			int px = 24 + i * (pw + 12);
			char tag[12];
			u32 bg = stage_ok[i] == 1 ? t->ok :
				 (stage_ok[i] == 0 ? t->danger : t->surface_hi);
			u32 fg = stage_ok[i] >= 0 ? t->bg_top : t->text_dim;

			snprintf(tag, sizeof(tag), "S%d", i + 1);
			gfx_draw_pill(px, 160, pw, 48, bg, fg, tag, 2);
		}

		gfx_draw_glass_panel(&card, 24, 195, 0);
		if (!ran) {
			gfx_draw_text_center(W / 2, card.y + 42, 3, t->warn, "CONNSYS BRING-UP");
			gfx_draw_text_center(W / 2, card.y + 112, 2, 0xFFFFFF,
					     "S1  Power connectivity & read ID");
			gfx_draw_text_center(W / 2, card.y + 154, 2, 0xFFFFFF,
					     "S2  Load ROM patches & start MCU");
			gfx_draw_text_center(W / 2, card.y + 196, 2, 0xFFFFFF,
					     "S3  Open BTIF & send STP query");
			gfx_draw_text_center(W / 2, card.y + 238, 2, 0xFFFFFF,
					     "S4  Send WMT Wi-Fi FUNC_ON");
			gfx_draw_text_center(W / 2, card.y + 320, 2, t->danger,
					     "Hold POWER 10s if hardware stalls");
		} else {
			gfx_draw_text_center(W / 2, card.y + 22, 3, ok ? t->ok : t->danger, title);
			for (i = 0; i < count; i++) {
				u32 col = 0xE2ECFF;

				if (strstr(lines[i], "SUCCESS") || strstr(lines[i], "ALIVE") ||
				    strstr(lines[i], "READY") || strstr(lines[i], "ANSWERED") ||
				    strstr(lines[i], "POWERED ON"))
					col = t->ok;
				else if (strstr(lines[i], "FAIL") || strstr(lines[i], "TIMEOUT") ||
					 strstr(lines[i], "NO "))
					col = t->danger;
				gfx_draw_text_clip(card.x + 20, card.y + 84 + i * 32,
						   card.w - 40, 2, col, lines[i]);
			}
		}

		for (i = 0; i < 4; i++)
			gfx_draw_button(&btn[i], slbl[i], 2, 0, i == 3, 0);

		if (first) {
			first = 0;
			gfx_transition_slide(1);
		} else {
			gfx_present();
		}

		for (;;) {
			int ev = nova_input_poll(&in, &x, &y, &touching);
			int run = 0;

			if (check_back(ev, x, y, &back_btn))
				return;

			if (ev & NEV_TAP) {
				for (i = 0; i < 4; i++) {
					if (nova_inside(&btn[i], x, y)) {
						nova_haptic_tick();
						run = i + 1;
						break;
					}
				}
			}

			if (run) {
				gfx_draw_pill((W - 260) / 2, H - 318, 260, 48,
					      t->accent, t->bg_top, "RUNNING...", 2);
				gfx_present();

				count = 0;
				if (run == 1) {
					ok = novalk_consys_probe(lines, 20, &count);
					title = ok ? "CONNSYS ALIVE" : "NO VALID ID";
				} else if (run == 2) {
					ok = novalk_consys_stage2(lines, 20, &count);
					title = ok ? "MCU RUNNING" : "MCU NOT READY";
				} else if (run == 3) {
					ok = novalk_consys_stage3(lines, 20, &count);
					title = ok ? "MCU ANSWERED" : "NO ANSWER YET";
				} else {
					ok = novalk_consys_stage4(lines, 20, &count);
					title = ok ? "WIFI CORE ON" : "FUNC_ON FAILED";
				}
				stage_ok[run - 1] = ok ? 1 : 0;
				if (ok)
					nova_haptic_confirm();
				else
					nova_haptic_error();
				ran = 1;
				nova_input_init(&in, touch_ok);
				break;
			}

			mdelay(10);
		}
	}
}
