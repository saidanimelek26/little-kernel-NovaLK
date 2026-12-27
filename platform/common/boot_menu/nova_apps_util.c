#include <string.h>
#include <printf.h>
#include <sys/types.h>
#include <platform/mt_typedefs.h>
#include <platform/boot_mode.h>
#include <platform/mt_gpt.h>
#include <platform/mt_rtc.h>
#include <platform/mtk_wdt.h>
#include <platform/timer.h>
#include <boot_menu.h>
#include "lock_store.h"
#include "nova_gfx.h"
#include "nova_input.h"
#include "nova_apps.h"

extern kal_bool pmic_chrdet_status(void);

static void util_frame_bg(const char *title, struct nova_rect *back_btn, int touch_ok)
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

static int util_back(int ev, int x, int y, const struct nova_rect *back_btn)
{
	if (ev & NEV_PWR)
		return 1;
	if ((ev & NEV_TAP) && nova_inside(back_btn, x, y)) {
		nova_haptic_tick();
		return 1;
	}
	return 0;
}

static void draw_analog_dial(int cx, int cy, int rad, int h, int m, int s)
{
	const struct nova_theme *t = gfx_theme();
	int hi = gfx_is_fhd();
	int i, hx, hy, mx, my, sx, sy, hidx;

	gfx_fill_circle(cx, cy, rad + (hi ? 6 : 4), 0x0B1528);
	gfx_draw_circle(cx, cy, rad + (hi ? 6 : 4), hi ? 4 : 3, t->border_hi);

	for (i = 0; i < 60; i += 5) {
		int x0 = cx + (gfx_sin60(i) * (rad - (hi ? 26 : 18))) / 1024;
		int y0 = cy - (gfx_cos60(i) * (rad - (hi ? 26 : 18))) / 1024;
		int x1 = cx + (gfx_sin60(i) * (rad - (hi ? 7 : 5))) / 1024;
		int y1 = cy - (gfx_cos60(i) * (rad - (hi ? 7 : 5))) / 1024;

		gfx_draw_line(x0, y0, x1, y1, (i % 15 == 0) ? (hi ? 6 : 4) : (hi ? 3 : 2),
			      (i % 15 == 0) ? t->accent : t->text_dim);
	}

	hidx = ((h % 12) * 5 + m / 12) % 60;
	hx = cx + (gfx_sin60(hidx) * ((rad * 52) / 100)) / 1024;
	hy = cy - (gfx_cos60(hidx) * ((rad * 52) / 100)) / 1024;
	gfx_draw_line(cx, cy, hx, hy, hi ? 9 : 6, 0xFFFFFF);

	mx = cx + (gfx_sin60(m) * ((rad * 74) / 100)) / 1024;
	my = cy - (gfx_cos60(m) * ((rad * 74) / 100)) / 1024;
	gfx_draw_line(cx, cy, mx, my, hi ? 6 : 4, t->accent);

	sx = cx + (gfx_sin60(s) * ((rad * 84) / 100)) / 1024;
	sy = cy - (gfx_cos60(s) * ((rad * 84) / 100)) / 1024;
	gfx_draw_line(cx, cy, sx, sy, hi ? 3 : 2, 0xFF5470);

	gfx_fill_circle(cx, cy, hi ? 12 : 8, 0xFF5470);
	gfx_fill_circle(cx, cy, hi ? 6 : 4, 0xFFFFFF);
}

void nova_app_clock(int touch_ok)
{
	struct nova_input in;
	struct nova_rect back_btn, clk_card, sw_card, btn_run, btn_lap, btn_rst;
	int W = gfx_width();
	int hi = gfx_is_fhd();
	int mx = hi ? 40 : 24;
	int sc = hi ? 3 : 2;
	int running = 0, first = 1;
	ulong t_start = 0, acc_ms = 0, last_draw = 0;
	ulong laps[4];
	int lap_n = 0;
	int x = 0, y = 0, touching;

	clk_card.x = mx; clk_card.y = hi ? 228 : 160;
	clk_card.w = W - 2 * mx; clk_card.h = hi ? 620 : 460;

	sw_card.x = mx; sw_card.y = clk_card.y + clk_card.h + (hi ? 36 : 24);
	sw_card.w = W - 2 * mx; sw_card.h = hi ? 960 : 640;

	btn_run.w = btn_lap.w = btn_rst.w = hi ? 286 : 196;
	btn_run.h = btn_lap.h = btn_rst.h = hi ? 116 : 84;
	btn_run.y = btn_lap.y = btn_rst.y = sw_card.y + (hi ? 270 : 186);
	btn_run.x = sw_card.x + (hi ? 36 : 24);
	btn_lap.x = W / 2 - btn_lap.w / 2;
	btn_rst.x = sw_card.x + sw_card.w - (hi ? 36 : 24) - btn_rst.w;

	nova_input_init(&in, touch_ok);

	for (;;) {
		int ev = 0;
		int force_draw = first;

		if (!first) {
			ev = nova_input_poll(&in, &x, &y, &touching);
			if (util_back(ev, x, y, &back_btn))
				return;
		}

		if (ev & NEV_TAP) {
			if (nova_inside(&btn_run, x, y)) {
				nova_haptic_tick();
				if (running) {
					acc_ms += get_timer(t_start);
					running = 0;
				} else {
					t_start = get_timer(0);
					running = 1;
				}
				force_draw = 1;
			} else if (nova_inside(&btn_lap, x, y)) {
				ulong ms = acc_ms + (running ? get_timer(t_start) : 0);
				if (ms > 0) {
					int k;
					nova_haptic_tick();
					if (lap_n < 4) {
						laps[lap_n++] = ms;
					} else {
						for (k = 0; k < 3; k++)
							laps[k] = laps[k + 1];
						laps[3] = ms;
					}
					force_draw = 1;
				}
			} else if (nova_inside(&btn_rst, x, y)) {
				nova_haptic_tick();
				running = 0;
				acc_ms = 0;
				lap_n = 0;
				force_draw = 1;
			}
		}

		if (first || force_draw || get_timer(last_draw) >= (running ? 100u : 500u)) {
			const struct nova_theme *t = gfx_theme();
			struct rtc_time tm;
			ulong ms = acc_ms + (running ? get_timer(t_start) : 0);
			char line[48], up[20];
			int i;

			last_draw = get_timer(0);
			util_frame_bg("CLOCK", &back_btn, touch_ok);

			memset(&tm, 0, sizeof(tm));
			rtc_get_time(&tm);

			gfx_draw_glass_panel(&clk_card, hi ? 38 : 28, 182, 0);
			draw_analog_dial(clk_card.x + (hi ? 244 : 170),
					 clk_card.y + (hi ? 310 : 230),
					 hi ? 192 : 134,
					 (int)tm.tm_hour, (int)tm.tm_min, (int)tm.tm_sec);

			snprintf(line, sizeof(line), "%02u:%02u:%02u",
				 (unsigned)tm.tm_hour, (unsigned)tm.tm_min, (unsigned)tm.tm_sec);
			gfx_draw_text_shadow(clk_card.x + (hi ? 488 : 332),
					     clk_card.y + (hi ? 186 : 126),
					     hi ? 4 : 3, 0xFFFFFF, line);

			snprintf(line, sizeof(line), "%04u-%02u-%02u",
				 (unsigned)tm.tm_year, (unsigned)tm.tm_mon, (unsigned)tm.tm_mday);
			gfx_draw_text(clk_card.x + (hi ? 488 : 332),
				      clk_card.y + (hi ? 286 : 198), sc, t->accent, line);

			nova_fmt_hms(up, sizeof(up), nova_uptime_s());
			snprintf(line, sizeof(line), "UP %s", up);
			gfx_draw_text(clk_card.x + (hi ? 488 : 332),
				      clk_card.y + (hi ? 366 : 252), sc, t->text_dim, line);

			gfx_draw_glass_panel(&sw_card, hi ? 38 : 28, 182, 0);
			gfx_draw_text_center(W / 2, sw_card.y + (hi ? 34 : 24), sc, t->accent, "STOPWATCH");

			snprintf(line, sizeof(line), "%02u:%02u.%u",
				 (unsigned)(ms / 60000u),
				 (unsigned)((ms / 1000u) % 60u),
				 (unsigned)((ms / 100u) % 10u));
			gfx_draw_text_shadow(W / 2 - gfx_text_width(hi ? 7 : 5, line) / 2,
					     sw_card.y + (hi ? 112 : 74),
					     hi ? 7 : 5, 0xFFFFFF, line);

			gfx_draw_button(&btn_run, running ? "STOP" : "START", sc, 0, !running, 0);
			gfx_draw_button(&btn_lap, "LAP", sc, 0, 0, ms == 0);
			gfx_draw_button(&btn_rst, "RESET", sc, 0, 0, 0);

			for (i = 0; i < lap_n; i++) {
				int ly = sw_card.y + (hi ? 448 : 306) + i * (hi ? 88 : 56);
				snprintf(line, sizeof(line), "LAP %d", i + 1);
				gfx_draw_text(sw_card.x + (hi ? 48 : 36), ly, sc, t->text_dim, line);
				snprintf(line, sizeof(line), "%02u:%02u.%u",
					 (unsigned)(laps[i] / 60000u),
					 (unsigned)((laps[i] / 1000u) % 60u),
					 (unsigned)((laps[i] / 100u) % 10u));
				gfx_draw_text_right(sw_card.x + sw_card.w - (hi ? 48 : 36), ly, sc,
						    t->accent, line);
			}

			if (first) {
				first = 0;
				gfx_transition_slide(1);
			} else {
				gfx_present();
			}
		}

		mdelay(10);
	}
}

#define CALC_SCALE	10000LL
#define CALC_MAX	99999999999LL

struct calc_key {
	const char *label;
	int col, row, cs, rs;
	char code;
	int kind;
};

static const struct calc_key g_calc_keys[] = {
	{ "C",   0, 0, 1, 1, 'C', 2 }, { "DEL", 1, 0, 1, 1, 'D', 2 },
	{ "%",   2, 0, 1, 1, '%', 2 }, { "/",   3, 0, 1, 1, '/', 1 },
	{ "7",   0, 1, 1, 1, '7', 0 }, { "8",   1, 1, 1, 1, '8', 0 },
	{ "9",   2, 1, 1, 1, '9', 0 }, { "*",   3, 1, 1, 1, '*', 1 },
	{ "4",   0, 2, 1, 1, '4', 0 }, { "5",   1, 2, 1, 1, '5', 0 },
	{ "6",   2, 2, 1, 1, '6', 0 }, { "-",   3, 2, 1, 1, '-', 1 },
	{ "1",   0, 3, 1, 1, '1', 0 }, { "2",   1, 3, 1, 1, '2', 0 },
	{ "3",   2, 3, 1, 1, '3', 0 }, { "+",   3, 3, 1, 1, '+', 1 },
	{ "+/-", 0, 4, 1, 1, 'N', 2 }, { "0",   1, 4, 1, 1, '0', 0 },
	{ ".",   2, 4, 1, 1, '.', 0 }, { "=",   3, 4, 1, 1, '=', 3 },
};

#define CALC_NKEYS	((int)(sizeof(g_calc_keys) / sizeof(g_calc_keys[0])))

static s64 calc_parse(const char *s)
{
	s64 ip = 0, fp = 0;
	int fd = 0, dot = 0, neg = 0;

	if (*s == '-') {
		neg = 1;
		s++;
	}
	for (; *s; s++) {
		if (*s == '.') {
			dot = 1;
		} else if (!dot) {
			ip = ip * 10 + (*s - '0');
		} else if (fd < 4) {
			fp = fp * 10 + (*s - '0');
			fd++;
		}
	}
	while (fd++ < 4)
		fp *= 10;
	return neg ? -(ip * CALC_SCALE + fp) : (ip * CALC_SCALE + fp);
}

static void calc_format(char *buf, int len, s64 v)
{
	char frac[8];
	s64 a = v < 0 ? -v : v;
	int n;

	snprintf(frac, sizeof(frac), "%04d", (int)(a % CALC_SCALE));
	n = (int)strlen(frac);
	while (n > 0 && frac[n - 1] == '0')
		frac[--n] = '\0';

	if (n)
		snprintf(buf, len, "%s%lld.%s", v < 0 ? "-" : "",
			 (long long)(a / CALC_SCALE), frac);
	else
		snprintf(buf, len, "%s%lld", v < 0 ? "-" : "",
			 (long long)(a / CALC_SCALE));
}

static int calc_apply(s64 a, char op, s64 b, s64 *out)
{
	s64 r;

	switch (op) {
	case '+':
		r = a + b;
		break;
	case '-':
		r = a - b;
		break;
	case '*':
		r = (a / CALC_SCALE) * b + ((a % CALC_SCALE) * b) / CALC_SCALE;
		break;
	case '/':
		if (b == 0)
			return -1;
		r = (a / b) * CALC_SCALE + ((a % b) * CALC_SCALE) / b;
		break;
	default:
		r = b;
		break;
	}
	if (r > CALC_MAX || r < -CALC_MAX)
		return -1;
	*out = r;
	return 0;
}

static void draw_calc_key(const struct nova_rect *r, const struct calc_key *k, int pressed)
{
	u32 top, bot, fg = 0xFFFFFF;
	int hi = gfx_is_fhd();
	int sc = (int)strlen(k->label) > 1 ? (hi ? 3 : 2) : (hi ? 5 : 4);
	int rad = hi ? 38 : 28;

	if (pressed) {
		top = 0xFFFFFF;
		bot = 0xCBD5E1;
		fg = 0x0F172A;
	} else if (k->kind == 3) {
		top = 0xF97316;
		bot = 0xEA580C;
	} else if (k->kind == 1) {
		top = 0x334155;
		bot = 0x1E293B;
		fg = 0xF97316;
	} else if (k->kind == 2) {
		top = 0x263449;
		bot = 0x182234;
		fg = gfx_theme()->accent;
	} else {
		top = 0x1A253B;
		bot = 0x121B2D;
	}

	gfx_fill_rrect_vgrad(r->x, r->y, r->w, r->h, rad, top, bot);
	gfx_stroke_rrect(r->x, r->y, r->w, r->h, rad, 1,
			 k->kind == 3 ? 0xFDBA74 : 0x475569);
	gfx_draw_text_center(r->x + r->w / 2, r->y + (r->h - 16 * sc) / 2, sc, fg, k->label);
}

void nova_app_calc(int touch_ok)
{
	struct nova_input in;
	struct nova_rect back_btn, disp, keyr[CALC_NKEYS];
	int W = gfx_width();
	int hi = gfx_is_fhd();
	char entry[20], hist[36], shown[24];
	s64 acc = 0;
	char op = 0;
	int fresh = 1, error = 0, first = 1;
	int cw = hi ? 228 : 152;
	int ch = hi ? 204 : 132;
	int gap = hi ? 24 : 16;
	int gx = (W - (4 * cw + 3 * gap)) / 2;
	int gy = hi ? 640 : 434;
	int x = 0, y = 0, touching, i;

	strcpy(entry, "0");
	hist[0] = '\0';

	disp.x = gx; disp.y = hi ? 228 : 160;
	disp.w = 4 * cw + 3 * gap; disp.h = hi ? 372 : 248;
	for (i = 0; i < CALC_NKEYS; i++) {
		keyr[i].x = gx + g_calc_keys[i].col * (cw + gap);
		keyr[i].y = gy + g_calc_keys[i].row * (ch + gap);
		keyr[i].w = g_calc_keys[i].cs * cw + (g_calc_keys[i].cs - 1) * gap;
		keyr[i].h = g_calc_keys[i].rs * ch + (g_calc_keys[i].rs - 1) * gap;
	}

	nova_input_init(&in, touch_ok);

	for (;;) {
		int sc = hi ? 8 : 6;

		util_frame_bg("CALCULATOR", &back_btn, touch_ok);
		gfx_draw_glass_panel(&disp, hi ? 42 : 30, 195, 0);

		if (hist[0])
			gfx_draw_text_right(disp.x + disp.w - (hi ? 40 : 28),
					    disp.y + (hi ? 48 : 34), hi ? 3 : 2,
					    gfx_theme()->accent, hist);
		snprintf(shown, sizeof(shown), "%s", error ? "ERROR" : entry);
		if ((int)strlen(shown) > 10)
			sc = hi ? 6 : 4;
		else if ((int)strlen(shown) > 8)
			sc = hi ? 7 : 5;
		gfx_draw_text_right(disp.x + disp.w - (hi ? 40 : 28),
				    disp.y + (hi ? 172 : 114), sc,
				    error ? gfx_theme()->danger : 0xFFFFFF, shown);

		for (i = 0; i < CALC_NKEYS; i++)
			draw_calc_key(&keyr[i], &g_calc_keys[i], 0);

		if (first) {
			first = 0;
			gfx_transition_slide(1);
		} else {
			gfx_present();
		}

		for (;;) {
			int ev = nova_input_poll(&in, &x, &y, &touching);
			int hit = -1;

			if (util_back(ev, x, y, &back_btn))
				return;

			if (!(ev & NEV_TAP)) {
				mdelay(10);
				continue;
			}

			for (i = 0; i < CALC_NKEYS; i++) {
				if (nova_inside(&keyr[i], x, y)) {
					hit = i;
					break;
				}
			}
			if (hit < 0)
				continue;

			nova_haptic_tick();
			draw_calc_key(&keyr[hit], &g_calc_keys[hit], 1);
			gfx_present();
			mdelay(38);

			{
				char c = g_calc_keys[hit].code;

				if (c == 'C') {
					strcpy(entry, "0");
					hist[0] = '\0';
					acc = 0;
					op = 0;
					fresh = 1;
					error = 0;
				} else if (error) {
				} else if (c == 'D') {
					int n = (int)strlen(entry);
					if (!fresh && n > 1)
						entry[n - 1] = '\0';
					else if (!fresh)
						strcpy(entry, "0");
				} else if (c == 'N') {
					s64 cur = calc_parse(entry);
					calc_format(entry, sizeof(entry), -cur);
				} else if (c == '%') {
					s64 cur = calc_parse(entry);
					calc_format(entry, sizeof(entry), cur / 100);
					fresh = 1;
				} else if ((c >= '0' && c <= '9') || c == '.') {
					int n = (int)strlen(entry);
					const char *dot = strchr(entry, '.');
					int ipd = dot ? (int)(dot - entry) : n;
					int fd = dot ? n - ipd - 1 : 0;

					if (fresh) {
						if (c == '.') {
							strcpy(entry, "0.");
						} else {
							entry[0] = c;
							entry[1] = '\0';
						}
						fresh = 0;
					} else if (c == '.') {
						if (!dot && n < 13) {
							entry[n] = '.';
							entry[n + 1] = '\0';
						}
					} else if (!dot && ipd >= 7) {
					} else if (dot && fd >= 4) {
					} else if (n < 14) {
						if (strcmp(entry, "0") == 0) {
							entry[0] = c;
						} else {
							entry[n] = c;
							entry[n + 1] = '\0';
						}
					}
				} else {
					s64 cur = calc_parse(entry);

					if (op && !fresh) {
						if (calc_apply(acc, op, cur, &acc)) {
							error = 1;
							op = 0;
							hist[0] = '\0';
							nova_haptic_error();
						}
					} else if (!op) {
						acc = cur;
					}

					if (!error) {
						calc_format(entry, sizeof(entry), acc);
						if (c == '=') {
							hist[0] = '\0';
							op = 0;
						} else {
							snprintf(hist, sizeof(hist), "%s %c", entry, c);
							op = c;
						}
						fresh = 1;
					}
				}
			}
			break;
		}
	}
}

void nova_app_paint(int touch_ok)
{
	static const u32 pal[8] = {
		0x38BDF8, 0xFFFFFF, 0xF43F5E, 0x22C55E,
		0xFACC15, 0xA855F7, 0xFB923C, 0x0F172A
	};
	static const int brush_r_hd[3] = { 4, 9, 16 };
	static const int brush_r_fhd[3] = { 6, 14, 24 };
	static const char *const brush_lbl[3] = { "S", "M", "L" };
	struct nova_input in;
	struct nova_rect back_btn, canvas, sw[8], sz_btn[3], clr_btn;
	int W = gfx_width(), H = gfx_height();
	int hi = gfx_is_fhd();
	const int *brush_r = hi ? brush_r_fhd : brush_r_hd;
	int sc = hi ? 3 : 2;
	int cur = 0, bsize = 1, first = 1;
	int px = 0, py = 0, have_prev = 0, miss = 0;
	int x = 0, y = 0, touching, i;

	canvas.x = hi ? 36 : 20;
	canvas.y = hi ? 226 : 158;
	canvas.w = W - 2 * canvas.x;
	canvas.h = H - (hi ? 570 : 392);

	for (i = 0; i < 8; i++) {
		int bw = hi ? 104 : 72;
		int mx = hi ? 36 : 24;
		int gap = (W - 2 * mx - 8 * bw) / 7;
		sw[i].x = mx + i * (bw + gap);
		sw[i].y = H - (hi ? 304 : 208);
		sw[i].w = bw;
		sw[i].h = bw;
	}

	for (i = 0; i < 3; i++) {
		sz_btn[i].x = (hi ? 36 : 24) + i * (hi ? 148 : 102);
		sz_btn[i].y = H - (hi ? 160 : 110);
		sz_btn[i].w = hi ? 128 : 88;
		sz_btn[i].h = hi ? 96 : 68;
	}

	clr_btn.w = hi ? 340 : 240;
	clr_btn.h = hi ? 96 : 68;
	clr_btn.x = W - (hi ? 36 : 24) - clr_btn.w;
	clr_btn.y = H - (hi ? 160 : 110);

	util_frame_bg("PAINT STUDIO", &back_btn, touch_ok);
	gfx_fill_rrect(canvas.x, canvas.y, canvas.w, canvas.h, hi ? 34 : 24, 0x0F172A);
	gfx_stroke_rrect(canvas.x, canvas.y, canvas.w, canvas.h, hi ? 34 : 24, 2,
			 gfx_theme()->border_hi);

	nova_input_init(&in, touch_ok);

	for (;;) {
		for (i = 0; i < 8; i++) {
			int cx = sw[i].x + sw[i].w / 2;
			int cy = sw[i].y + sw[i].h / 2;
			int rr = hi ? 44 : 30;

			gfx_fill_circle(cx, cy, rr, pal[i]);
			gfx_draw_circle(cx, cy, rr + 2,
					i == cur ? (hi ? 5 : 4) : 2,
					i == cur ? 0xFFFFFF : 0x475569);
			if (i == 7)
				gfx_draw_text_center(cx, cy - (hi ? 16 : 8), hi ? 2 : 1,
						     0xFFFFFF, "ER");
		}
		for (i = 0; i < 3; i++)
			gfx_draw_button(&sz_btn[i], brush_lbl[i], sc, 0, i == bsize, 0);
		gfx_draw_button(&clr_btn, "CLEAR", sc, 0, 0, 0);

		if (first) {
			first = 0;
			gfx_transition_slide(1);
		} else {
			gfx_present();
		}

		for (;;) {
			int ev = nova_input_poll(&in, &x, &y, &touching);
			int ui_dirty = 0;

			if (util_back(ev, x, y, &back_btn))
				return;

			if (ev & NEV_TAP) {
				for (i = 0; i < 8; i++) {
					if (nova_inside(&sw[i], x, y)) {
						cur = i;
						nova_haptic_tick();
						ui_dirty = 1;
						break;
					}
				}
				for (i = 0; i < 3 && !ui_dirty; i++) {
					if (nova_inside(&sz_btn[i], x, y)) {
						bsize = i;
						nova_haptic_tick();
						ui_dirty = 1;
						break;
					}
				}
				if (!ui_dirty && nova_inside(&clr_btn, x, y)) {
					nova_haptic_tick();
					gfx_fill_rrect(canvas.x, canvas.y, canvas.w, canvas.h,
						       hi ? 34 : 24, 0x0F172A);
					gfx_stroke_rrect(canvas.x, canvas.y, canvas.w, canvas.h,
							 hi ? 34 : 24, 2, gfx_theme()->border_hi);
					gfx_present();
					have_prev = 0;
				}
			}
			if (ui_dirty)
				break;

			if (touching &&
			    x >= canvas.x + brush_r[bsize] + 4 &&
			    x < canvas.x + canvas.w - brush_r[bsize] - 4 &&
			    y >= canvas.y + brush_r[bsize] + 4 &&
			    y < canvas.y + canvas.h - brush_r[bsize] - 4) {
				miss = 0;
				if (have_prev)
					gfx_draw_capsule(px, py, x, y, brush_r[bsize], pal[cur]);
				else
					gfx_fill_circle(x, y, brush_r[bsize], pal[cur]);
				px = x;
				py = y;
				have_prev = 1;
				gfx_present();
			} else if (!touching && have_prev && ++miss >= 4) {
				have_prev = 0;
			}

			mdelay(6);
		}
	}
}

static u32 g2048_rng = 0x7A4E2193;

static u32 g2048_rand(void)
{
	g2048_rng ^= g2048_rng << 13;
	g2048_rng ^= g2048_rng >> 17;
	g2048_rng ^= g2048_rng << 5;
	return g2048_rng;
}

static u32 g2048_tile_color(int val)
{
	switch (val) {
	case 0:    return 0x162238;
	case 2:    return 0x334155;
	case 4:    return 0x475569;
	case 8:    return 0xF59E0B;
	case 16:   return 0xF97316;
	case 32:   return 0xEF4444;
	case 64:   return 0xDC2626;
	case 128:  return 0xEAB308;
	case 256:  return 0xCA8A04;
	case 512:  return 0x10B981;
	case 1024: return 0x06B6D4;
	default:   return 0x8B5CF6;
	}
}

static int g2048_spawn(int b[4][4])
{
	int empty[16], n = 0, r, c, idx;

	for (r = 0; r < 4; r++)
		for (c = 0; c < 4; c++)
			if (b[r][c] == 0)
				empty[n++] = r * 4 + c;
	if (!n)
		return 0;
	idx = empty[g2048_rand() % (u32)n];
	b[idx / 4][idx % 4] = (g2048_rand() % 10u == 0u) ? 4 : 2;
	return 1;
}

static int g2048_slide_line(int ln[4], int *pts)
{
	int tmp[4] = { 0, 0, 0, 0 };
	int out[4] = { 0, 0, 0, 0 };
	int i, j = 0, k = 0, moved = 0;

	for (i = 0; i < 4; i++)
		if (ln[i])
			tmp[j++] = ln[i];

	for (i = 0; i < j; i++) {
		if (i + 1 < j && tmp[i] == tmp[i + 1]) {
			out[k++] = tmp[i] * 2;
			*pts += tmp[i] * 2;
			i++;
		} else {
			out[k++] = tmp[i];
		}
	}

	for (i = 0; i < 4; i++) {
		if (ln[i] != out[i])
			moved = 1;
		ln[i] = out[i];
	}
	return moved;
}

static int g2048_move(int b[4][4], int dir, int *pts)
{
	int r, c, moved = 0, ln[4];

	for (r = 0; r < 4; r++) {
		if (dir == 0) {
			for (c = 0; c < 4; c++) ln[c] = b[c][r];
			moved |= g2048_slide_line(ln, pts);
			for (c = 0; c < 4; c++) b[c][r] = ln[c];
		} else if (dir == 2) {
			for (c = 0; c < 4; c++) ln[c] = b[3 - c][r];
			moved |= g2048_slide_line(ln, pts);
			for (c = 0; c < 4; c++) b[3 - c][r] = ln[c];
		} else if (dir == 3) {
			for (c = 0; c < 4; c++) ln[c] = b[r][c];
			moved |= g2048_slide_line(ln, pts);
			for (c = 0; c < 4; c++) b[r][c] = ln[c];
		} else {
			for (c = 0; c < 4; c++) ln[c] = b[r][3 - c];
			moved |= g2048_slide_line(ln, pts);
			for (c = 0; c < 4; c++) b[r][3 - c] = ln[c];
		}
	}
	return moved;
}

static int g2048_has_moves(int b[4][4])
{
	int r, c;

	for (r = 0; r < 4; r++) {
		for (c = 0; c < 4; c++) {
			if (b[r][c] == 0)
				return 1;
			if (r + 1 < 4 && b[r][c] == b[r + 1][c])
				return 1;
			if (c + 1 < 4 && b[r][c] == b[r][c + 1])
				return 1;
		}
	}
	return 0;
}

void nova_app_2048(int touch_ok)
{
	struct novalk_prefs prefs;
	struct nova_input in;
	struct nova_rect back_btn, board_r, btn_new, btn_dir[4];
	int b[4][4];
	int W = gfx_width(), H = gfx_height();
	int hi = gfx_is_fhd();
	int mx = hi ? 40 : 24;
	int score = 0, best, over = 0, first = 1;
	int x = 0, y = 0, touching, r, c, i;

	g2048_rng ^= (u32)get_timer(0) * 2654435761u;
	lockstore_get_prefs(&prefs);
	best = (int)prefs.game2048_best;

	board_r.w = hi ? 964 : 640;
	board_r.h = board_r.w;
	board_r.x = (W - board_r.w) / 2;
	board_r.y = hi ? 470 : 320;

	btn_new.w = hi ? 240 : 180;
	btn_new.h = hi ? 88 : 62;
	btn_new.x = W - mx - btn_new.w;
	btn_new.y = hi ? 310 : 220;

	for (i = 0; i < 4; i++) {
		int gap = hi ? 24 : 16;
		int bw = (W - 2 * mx - 3 * gap) / 4;
		btn_dir[i].x = mx + i * (bw + gap);
		btn_dir[i].y = H - (hi ? 248 : 170);
		btn_dir[i].w = bw;
		btn_dir[i].h = hi ? 148 : 100;
	}

	memset(b, 0, sizeof(b));
	g2048_spawn(b);
	g2048_spawn(b);
	nova_input_init(&in, touch_ok);

	for (;;) {
		char sb[32];
		int cell = hi ? 212 : 140;
		int gap = hi ? 22 : 16;
		int bpad = hi ? 25 : 16;
		int sc = hi ? 3 : 2;

		util_frame_bg("2048", &back_btn, touch_ok);

		snprintf(sb, sizeof(sb), "SCORE %d", score);
		gfx_draw_pill(mx, btn_new.y, hi ? 344 : 220, btn_new.h, 0x162238, 0xFFFFFF, sb, sc);
		snprintf(sb, sizeof(sb), "BEST %d", best);
		gfx_draw_pill(mx + (hi ? 368 : 236), btn_new.y, hi ? 344 : 220, btn_new.h,
			      0x162238, gfx_theme()->accent, sb, sc);
		gfx_draw_button(&btn_new, "NEW", sc, 0, 1, 0);

		gfx_draw_glass_panel(&board_r, hi ? 38 : 28, 190, 0);
		for (r = 0; r < 4; r++) {
			for (c = 0; c < 4; c++) {
				int tx = board_r.x + bpad + c * (cell + gap);
				int ty = board_r.y + bpad + r * (cell + gap);
				int val = b[r][c];

				gfx_fill_rrect(tx, ty, cell, cell, hi ? 26 : 18, g2048_tile_color(val));
				if (val > 0) {
					int tsc;
					if (hi)
						tsc = val >= 1000 ? 4 : (val >= 100 ? 5 : 7);
					else
						tsc = val >= 1000 ? 3 : (val >= 100 ? 4 : 5);
					snprintf(sb, sizeof(sb), "%d", val);
					gfx_draw_text_center(tx + cell / 2,
							     ty + (cell - 16 * tsc) / 2,
							     tsc, 0xFFFFFF, sb);
				}
			}
		}

		if (over) {
			struct nova_rect ov = {
				hi ? 140 : 100, board_r.y + board_r.h / 2 - (hi ? 160 : 110),
				W - (hi ? 280 : 200), hi ? 320 : 220
			};
			gfx_draw_glass_panel(&ov, hi ? 36 : 26, 232, 1);
			gfx_draw_text_center(W / 2, ov.y + (hi ? 74 : 46), hi ? 5 : 4,
					     gfx_theme()->danger, "NO MOVES");
			gfx_draw_text_center(W / 2, ov.y + (hi ? 196 : 132), sc, 0xFFFFFF,
					     "Tap NEW to restart");
		}

		for (i = 0; i < 4; i++) {
			int cx = btn_dir[i].x + btn_dir[i].w / 2;
			int cy = btn_dir[i].y + btn_dir[i].h / 2;
			int s = hi ? 26 : 18;
			int d1 = hi ? 12 : 8;
			int d2 = hi ? 14 : 10;
			int th = hi ? 7 : 5;

			gfx_draw_button(&btn_dir[i], NULL, sc, 0, 0, 0);
			if (i == 0) {
				gfx_draw_line(cx - s, cy + d1, cx, cy - d2, th, 0xFFFFFF);
				gfx_draw_line(cx, cy - d2, cx + s, cy + d1, th, 0xFFFFFF);
			} else if (i == 2) {
				gfx_draw_line(cx - s, cy - d1, cx, cy + d2, th, 0xFFFFFF);
				gfx_draw_line(cx, cy + d2, cx + s, cy - d1, th, 0xFFFFFF);
			} else if (i == 3) {
				gfx_draw_line(cx + d1, cy - s, cx - d2, cy, th, 0xFFFFFF);
				gfx_draw_line(cx - d2, cy, cx + d1, cy + s, th, 0xFFFFFF);
			} else {
				gfx_draw_line(cx - d1, cy - s, cx + d2, cy, th, 0xFFFFFF);
				gfx_draw_line(cx + d2, cy, cx - d1, cy + s, th, 0xFFFFFF);
			}
		}

		if (first) {
			first = 0;
			gfx_transition_slide(1);
		} else {
			gfx_present();
		}

		for (;;) {
			int ev = nova_input_poll(&in, &x, &y, &touching);
			int dir = -1;

			if (util_back(ev, x, y, &back_btn))
				return;

			if (ev & NEV_SWIPE_UP) dir = 0;
			else if (ev & NEV_SWIPE_RIGHT) dir = 1;
			else if (ev & NEV_SWIPE_DOWN) dir = 2;
			else if (ev & NEV_SWIPE_LEFT) dir = 3;

			if (ev & NEV_TAP) {
				if (nova_inside(&btn_new, x, y)) {
					nova_haptic_confirm();
					memset(b, 0, sizeof(b));
					score = 0;
					over = 0;
					g2048_spawn(b);
					g2048_spawn(b);
					break;
				}
				for (i = 0; i < 4; i++) {
					if (nova_inside(&btn_dir[i], x, y)) {
						dir = i;
						break;
					}
				}
			}

			if (dir >= 0 && !over) {
				int gained = 0;
				if (g2048_move(b, dir, &gained)) {
					score += gained;
					if (score > best) {
						best = score;
						prefs.game2048_best = (u16)(best > 65535 ? 65535 : best);
						lockstore_save_prefs(&prefs);
					}
					g2048_spawn(b);
					nova_haptic_tick();
					if (!g2048_has_moves(b)) {
						over = 1;
						nova_haptic_error();
					}
					break;
				}
			}

			mdelay(8);
		}
	}
}

static void power_exec(int is_reboot)
{
	int i;

	nova_haptic_confirm();
	nova_haptic_stop();

	if (is_reboot) {
		Set_Clr_RTC_PDN1_bit13(false);
		Set_RTC_Recovery_Mode(false);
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

int nova_app_power(int touch_ok)
{
	struct pwr_item {
		const char *title;
		const char *sub;
		int icon;
		u32 top;
		u32 bot;
		int action;
	};
	static const struct pwr_item items[] = {
		{ "Boot to Android",  "Exit NovaOS and start OS",  ICON_SYSTEM,   0x22C55E, 0x059669, NORMAL_BOOT },
		{ "Fastboot Mode",    "Enter USB bootloader mode", ICON_FASTBOOT, 0x2563EB, 0x06B6D4, FASTBOOT },
		{ "Recovery Mode",    "Boot Android recovery",     ICON_RECOVERY, 0xF59E0B, 0xEA580C, RECOVERY_BOOT },
#ifdef SAMSUNG_ODIN_SUPPORT
		{ "Download Mode",    "Samsung ODIN & AT mode",    ICON_DOWNLOAD, 0x0284C7, 0x0EA5E9, DOWNLOAD_BOOT },
#endif
		{ "Reboot Device",    "Restart system cleanly",    ICON_REBOOT,   0x8B5CF6, 0x6366F1, -1 },
		{ "Power Off",        "Shut down hardware now",    ICON_POWER,    0xEF4444, 0xB91C1C, -2 },
	};
	const int count = (int)(sizeof(items) / sizeof(items[0]));
	struct nova_input in;
	struct nova_rect back_btn, cards[6];
	int W = gfx_width();
	int hi = gfx_is_fhd();
	int mx = hi ? 44 : 32;
	int ch = hi ? 256 : 148;
	int step = hi ? 294 : 172;
	int y0 = hi ? 316 : 228;
	int armed = -1, first = 1, i;
	ulong armed_at = 0;
	int x = 0, y = 0, touching;

	for (i = 0; i < count; i++) {
		cards[i].x = mx;
		cards[i].y = y0 + i * step;
		cards[i].w = W - 2 * mx;
		cards[i].h = ch;
	}

	nova_input_init(&in, touch_ok);

	for (;;) {
		const struct nova_theme *t = gfx_theme();

		util_frame_bg("POWER", &back_btn, touch_ok);
		gfx_draw_text_center(W / 2, hi ? 236 : 168, hi ? 3 : 2, t->text_dim,
				     "Tap twice to confirm action");

		for (i = 0; i < count; i++) {
			int is_armed = (armed == i);
			int isz = hi ? 144 : 92;
			int ix = cards[i].x + (hi ? 38 : 24);
			int iy = cards[i].y + (cards[i].h - isz) / 2;
			int tx = ix + isz + (hi ? 38 : 24);

			gfx_draw_glass_panel(&cards[i], hi ? 36 : 26, is_armed ? 225 : 170, is_armed);
			gfx_draw_app_icon(ix, iy, isz,
					  items[i].icon, items[i].top, items[i].bot, is_armed);
			gfx_draw_text_shadow(tx, cards[i].y + (hi ? 52 : 30), hi ? 4 : 3,
					     is_armed ? t->danger : 0xFFFFFF,
					     is_armed ? "TAP AGAIN" : items[i].title);
			gfx_draw_text(tx, cards[i].y + (hi ? 142 : 88), hi ? 3 : 2,
				      is_armed ? 0xFFFFFF : t->text_dim, items[i].sub);
		}

		if (first) {
			first = 0;
			gfx_transition_slide(1);
		} else {
			gfx_present();
		}

		for (;;) {
			int ev = nova_input_poll(&in, &x, &y, &touching);

			if (util_back(ev, x, y, &back_btn))
				return -1;

			if (armed >= 0 && get_timer(armed_at) > 3200) {
				armed = -1;
				break;
			}

			if (ev & NEV_TAP) {
				for (i = 0; i < count; i++) {
					if (!nova_inside(&cards[i], x, y))
						continue;
					if (armed == i) {
						if (items[i].action >= 0)
							return items[i].action;
						power_exec(items[i].action == -1);
						armed = -1;
						break;
					}
					nova_haptic_tick();
					armed = i;
					armed_at = get_timer(0);
					break;
				}
				if (armed >= 0)
					break;
			}

			mdelay(8);
		}
	}
}
