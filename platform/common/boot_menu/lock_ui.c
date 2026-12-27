#include <string.h>
#include <printf.h>
#include <sys/types.h>
#include <platform/mt_typedefs.h>
#include <platform/mt_gpt.h>
#include <platform/mt_rtc.h>
#include <platform/timer.h>
#include <video.h>
#include <boot_menu.h>
#include "lock_store.h"
#include "nova_gfx.h"
#include "nova_input.h"

#define FREE_TRIES	5
#define MAX_WAIT_S	600
#define VERIFY_TRIES	5

static int W, H, HI;
static int g_touch;
static struct nova_input g_in;

static void draw_lock_header(const char *heading, const char *sub,
			     const char *status, int is_err, int show_clock)
{
	const struct nova_theme *t = gfx_theme();
	int y = NOVA_STATUS_BAR_H + (HI ? 48 : 30);

	gfx_draw_wallpaper();
	gfx_draw_status_bar("SECURITY", g_touch);

	if (show_clock) {
		struct rtc_time tm;
		char clk[16];
		int sc = HI ? 8 : 6;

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
		gfx_draw_text_shadow((W - gfx_text_width(sc, clk)) / 2, y, sc, 0xFFFFFF, clk);
		y += HI ? 156 : 110;
	} else {
		int sc = HI ? 5 : 4;
		gfx_draw_text_shadow((W - gfx_text_width(sc, heading)) / 2, y + (HI ? 18 : 12),
				     sc, t->accent, heading);
		y += HI ? 128 : 92;
	}

	if (sub)
		gfx_draw_text_center(W / 2, y, HI ? 3 : 2, 0xE2ECFF, sub);
	if (status)
		gfx_draw_text_center(W / 2, y + (HI ? 156 : 108), HI ? 3 : 2,
				     is_err ? t->danger : t->text_dim, status);
}

static void draw_pin_dots(int len, int max, int y)
{
	const struct nova_theme *t = gfx_theme();
	int rad = HI ? 20 : 14;
	int step = HI ? 76 : 52;
	int total = (max - 1) * step;
	int x0 = (W - total) / 2;
	int i;

	for (i = 0; i < max; i++) {
		int cx = x0 + i * step;

		if (i < len) {
			gfx_fill_circle(cx, y, rad + (HI ? 5 : 3), t->accent_glow);
			gfx_fill_circle(cx, y, rad, t->accent);
		} else {
			gfx_draw_circle(cx, y, rad, HI ? 3 : 2, t->border_hi);
		}
	}
}

static void show_toast_screen(const char *title, const char *text, u32 color, int ms)
{
	struct nova_rect card;

	card.w = W - (HI ? 120 : 96);
	card.h = HI ? 340 : 240;
	card.x = (W - card.w) / 2;
	card.y = (H - card.h) / 2;

	gfx_draw_wallpaper();
	gfx_draw_status_bar("SECURITY", g_touch);
	gfx_draw_glass_panel(&card, HI ? 44 : 32, 210, 1);
	gfx_draw_text_center(W / 2, card.y + (HI ? 88 : 62), HI ? 4 : 3, color, title);
	if (text)
		gfx_draw_text_center(W / 2, card.y + (HI ? 200 : 144),
				     HI ? 3 : 2, gfx_theme()->text_dim, text);
	gfx_present_full();
	mdelay(ms);
}

static struct nova_rect g_keyr[12];
static struct nova_rect g_cancel;
static const char *const g_key_lbl[12] = {
	"1", "2", "3", "4", "5", "6", "7", "8", "9", "DEL", "0", "OK"
};

static void pin_layout(void)
{
	int sz = HI ? 204 : 142;
	int gap_x = HI ? 64 : 46;
	int gap_y = HI ? 42 : 28;
	int x0 = (W - (3 * sz + 2 * gap_x)) / 2;
	int y0 = HI ? 760 : 490;
	int i;

	for (i = 0; i < 12; i++) {
		g_keyr[i].x = x0 + (i % 3) * (sz + gap_x);
		g_keyr[i].y = y0 + (i / 3) * (sz + gap_y);
		g_keyr[i].w = sz;
		g_keyr[i].h = sz;
	}

	g_cancel.w = HI ? 400 : 280;
	g_cancel.h = HI ? 104 : 72;
	g_cancel.x = (W - g_cancel.w) / 2;
	g_cancel.y = y0 + 4 * (sz + gap_y) + (HI ? 56 : 32);
}

static void draw_pin_key(int idx, int pressed)
{
	const struct nova_theme *t = gfx_theme();
	const struct nova_rect *r = &g_keyr[idx];
	int cx = r->x + r->w / 2;
	int cy = r->y + r->h / 2;
	int rad = r->w / 2;
	int sc = (idx == 9 || idx == 11) ? (HI ? 3 : 2) : (HI ? 6 : 4);
	u32 fg = (idx == 11) ? t->ok : (idx == 9 ? t->warn : 0xFFFFFF);

	if (pressed) {
		gfx_fill_circle(cx, cy, rad, t->accent);
		fg = t->bg_top;
	} else {
		gfx_fill_rrect_alpha(r->x, r->y, r->w, r->h, rad, 0x0B1528, 165);
		gfx_draw_circle(cx, cy, rad, HI ? 3 : 2, (idx == 11) ? t->ok : 0x5B7399);
	}
	gfx_draw_text_center(cx, cy - 8 * sc, sc, fg, g_key_lbl[idx]);
}

static void draw_pin_screen(const char *heading, const char *sub,
			    const char *msg, int is_err, int len,
			    int cancellable, int show_clock, int pressed_key)
{
	int i;
	int dots_y = show_clock ?
		(NOVA_STATUS_BAR_H + (HI ? 290 : 196)) :
		(NOVA_STATUS_BAR_H + (HI ? 262 : 178));

	draw_lock_header(heading, sub, msg, is_err, show_clock);
	draw_pin_dots(len, LOCK_PIN_MAX, dots_y);
	for (i = 0; i < 12; i++)
		draw_pin_key(i, i == pressed_key);
	if (cancellable)
		gfx_draw_button(&g_cancel, "CANCEL", HI ? 3 : 2, 0, 0, 0);
	gfx_present_full();
}

static int pin_prompt_touch(const char *heading, const char *sub,
			    const char *status, int status_err,
			    int cancellable, int show_clock, char *out)
{
	int len = 0;
	const char *msg = status;
	int msg_err = status_err;
	int x = 0, y = 0, touching;

	pin_layout();
	out[0] = '\0';
	draw_pin_screen(heading, sub, msg, msg_err, len, cancellable, show_clock, -1);

	while (1) {
		int ev = nova_input_poll(&g_in, &x, &y, &touching);
		int i;

		if (ev & NEV_TAP) {
			if (cancellable && nova_inside(&g_cancel, x, y)) {
				nova_haptic_tick();
				gfx_draw_button(&g_cancel, "CANCEL", HI ? 3 : 2, 1, 0, 0);
				gfx_present();
				mdelay(45);
				out[0] = '\0';
				return 0;
			}

			for (i = 0; i < 12; i++) {
				if (!nova_inside(&g_keyr[i], x, y))
					continue;

				nova_haptic_tick();
				draw_pin_key(i, 1);
				gfx_present();
				mdelay(40);

				if (i == 9) {
					if (len > 0)
						out[--len] = '\0';
					msg = NULL;
				} else if (i == 11) {
					if (len >= LOCK_PIN_MIN) {
						nova_haptic_confirm();
						return 1;
					}
					nova_haptic_error();
					msg = "At least 4 digits";
					msg_err = 1;
				} else if (len < LOCK_PIN_MAX) {
					out[len++] = (i == 10) ? '0' : (char)('1' + i);
					out[len] = '\0';
					msg = NULL;
				}

				draw_pin_screen(heading, sub, msg, msg_err, len,
						cancellable, show_clock, -1);
				break;
			}
		}

		mdelay(8);
	}
}

static int pat_gap, pat_cx0, pat_cy0, pat_rad, pat_hit;

static void pat_layout(void)
{
	if (HI) {
		pat_rad = 64;
		pat_hit = 96;
		pat_gap = 290;
		pat_cx0 = W / 2 - pat_gap;
		pat_cy0 = 860;
		g_cancel.w = 400;
		g_cancel.h = 104;
		g_cancel.x = (W - g_cancel.w) / 2;
		g_cancel.y = pat_cy0 + 2 * pat_gap + pat_rad + 140;
		return;
	}

	pat_rad = 44;
	pat_hit = 66;
	pat_gap = (W - 220) / 2;
	if (pat_gap > 205)
		pat_gap = 205;
	pat_cx0 = W / 2 - pat_gap;
	pat_cy0 = 560;

	g_cancel.w = 280;
	g_cancel.h = 72;
	g_cancel.x = (W - g_cancel.w) / 2;
	g_cancel.y = pat_cy0 + 2 * pat_gap + pat_rad + 96;
}

static int node_x(int i)
{
	return pat_cx0 + (i % 3) * pat_gap;
}

static int node_y(int i)
{
	return pat_cy0 + (i / 3) * pat_gap;
}

static void draw_node(int i, int sel)
{
	const struct nova_theme *t = gfx_theme();
	int cx = node_x(i);
	int cy = node_y(i);

	if (sel) {
		gfx_fill_circle(cx, cy, pat_rad + (HI ? 12 : 8), t->accent_glow);
		gfx_fill_circle(cx, cy, pat_rad, t->surface_sel);
		gfx_draw_circle(cx, cy, pat_rad, HI ? 4 : 3, t->accent);
		gfx_fill_circle(cx, cy, HI ? 26 : 18, 0xFFFFFF);
	} else {
		gfx_fill_rrect_alpha(cx - pat_rad, cy - pat_rad,
				     pat_rad * 2, pat_rad * 2, pat_rad,
				     0x0B1528, 165);
		gfx_draw_circle(cx, cy, pat_rad, HI ? 3 : 2, 0x5B7399);
		gfx_fill_circle(cx, cy, HI ? 14 : 10, t->text_dim);
	}
}

static int node_at(int x, int y)
{
	int i;

	for (i = 0; i < 9; i++) {
		int dx = x - node_x(i);
		int dy = y - node_y(i);

		if (dx * dx + dy * dy <= pat_hit * pat_hit)
			return i;
	}
	return -1;
}

static int pattern_prompt_touch(const char *heading, const char *sub,
				const char *status, int status_err,
				int cancellable, int show_clock, char *out)
{
	const struct nova_theme *t = gfx_theme();
	int used[9];
	int count, last, px, py, have_prev, miss;
	int x = 0, y = 0, touching, i;
	const char *msg = status;
	int msg_err = status_err;

	pat_layout();

restart:
	memset(used, 0, sizeof(used));
	count = 0;
	last = -1;
	px = py = 0;
	have_prev = 0;
	miss = 0;
	out[0] = '\0';

	draw_lock_header(heading, sub, msg, msg_err, show_clock);
	for (i = 0; i < 9; i++)
		draw_node(i, 0);
	if (cancellable)
		gfx_draw_button(&g_cancel, "CANCEL", HI ? 3 : 2, 0, 0, 0);
	gfx_present_full();

	while (1) {
		int ev = nova_input_poll(&g_in, &x, &y, &touching);

		if (touching) {
			int steps, s, dx, dy;

			miss = 0;
			if (!have_prev) {
				px = x;
				py = y;
				have_prev = 1;
			}

			if (count == 0 && (ev & NEV_TAP) && cancellable &&
			    nova_inside(&g_cancel, x, y)) {
				nova_haptic_tick();
				gfx_draw_button(&g_cancel, "CANCEL", HI ? 3 : 2, 1, 0, 0);
				gfx_present();
				mdelay(45);
				out[0] = '\0';
				return 0;
			}

			dx = x - px;
			dy = y - py;
			steps = ((dx < 0 ? -dx : dx) > (dy < 0 ? -dy : dy) ?
				 (dx < 0 ? -dx : dx) : (dy < 0 ? -dy : dy)) / 14 + 1;

			for (s = 1; s <= steps; s++) {
				int sx = px + (dx * s) / steps;
				int sy = py + (dy * s) / steps;
				int n = node_at(sx, sy);

				if (n < 0 || used[n] || count >= LOCK_PAT_MAX)
					continue;

				used[n] = 1;
				out[count++] = (char)('0' + n);
				out[count] = '\0';
				nova_haptic_tick();

				if (last >= 0) {
					gfx_draw_capsule(node_x(last), node_y(last),
							 node_x(n), node_y(n),
							 HI ? 11 : 7, t->accent);
					draw_node(last, 1);
				}
				draw_node(n, 1);
				last = n;
				gfx_present();
			}

			px = x;
			py = y;
		} else if (count > 0) {
			if (++miss >= 6) {
				if (count >= LOCK_PAT_MIN) {
					nova_haptic_confirm();
					return 1;
				}
				nova_haptic_error();
				msg = "Connect at least 4 dots";
				msg_err = 1;
				goto restart;
			}
		}

		mdelay(8);
	}
}

static int key_prompt(int type, const char *heading, const char *sub,
		      const char *status, int status_err, char *out)
{
	const struct nova_theme *t = gfx_theme();
	int max = (type == LOCK_PIN) ? LOCK_PIN_MAX : LOCK_PAT_MAX;
	int min = (type == LOCK_PIN) ? LOCK_PIN_MIN : LOCK_PAT_MIN;
	int top = (type == LOCK_PIN) ? 9 : 8;
	int cand = 0, len = 0;
	int x = 0, y = 0, touching;
	char num[4];
	const char *msg = status;
	int msg_err = status_err;

	out[0] = '\0';

	while (1) {
		int ev;
		struct nova_rect badge;

		badge.w = HI ? 260 : 180;
		badge.h = HI ? 240 : 170;
		badge.x = W / 2 - badge.w / 2;
		badge.y = HI ? 740 : 490;

		draw_lock_header(heading, sub, msg, msg_err, 0);
		draw_pin_dots(len, max, NOVA_STATUS_BAR_H + (HI ? 262 : 178));
		gfx_draw_glass_panel(&badge, HI ? 44 : 32, 180, 1);
		snprintf(num, sizeof(num), "%d", cand);
		gfx_draw_text_center(W / 2, badge.y + (HI ? 36 : 24), HI ? 11 : 8, t->accent, num);
		gfx_draw_text_center(W / 2, badge.y + badge.h + (HI ? 84 : 60),
				     HI ? 3 : 2, t->text_dim, "VOL+ next   VOL- add   POWER ok");
		gfx_present_full();

		for (;;) {
			ev = nova_input_poll(&g_in, &x, &y, &touching);
			if (ev & (NEV_VOLUP | NEV_VOLDN | NEV_PWR))
				break;
			mdelay(10);
		}

		if (ev & NEV_VOLUP) {
			cand = (cand + 1) % (top + 1);
			nova_haptic_tick();
		} else if ((ev & NEV_VOLDN) && len < max) {
			if (type == LOCK_PATTERN &&
			    strchr(out, (char)('0' + cand)) != NULL) {
				msg = "Dot already used";
				msg_err = 1;
				nova_haptic_error();
			} else {
				out[len++] = (char)('0' + cand);
				out[len] = '\0';
				msg = NULL;
				nova_haptic_tick();
			}
		} else if (ev & NEV_PWR) {
			if (len >= min) {
				nova_haptic_confirm();
				return 1;
			}
			msg = "Too short";
			msg_err = 1;
			nova_haptic_error();
		}
	}
}

static int prompt(int type, const char *heading, const char *sub,
		  const char *status, int status_err, int cancellable,
		  int show_clock, char *out)
{
	if (!g_touch)
		return key_prompt(type, heading, sub, status, status_err, out);
	if (type == LOCK_PATTERN)
		return pattern_prompt_touch(heading, sub, status, status_err,
					    cancellable, show_clock, out);
	return pin_prompt_touch(heading, sub, status, status_err,
				cancellable, show_clock, out);
}

static const char *type_name(int type)
{
	return type == LOCK_PATTERN ? "PATTERN" : "PIN";
}

static u32 wait_seconds(u32 fails)
{
	u32 s;

	if (fails < FREE_TRIES)
		return 0;
	s = 30u * (fails - FREE_TRIES + 1u);
	return s > MAX_WAIT_S ? MAX_WAIT_S : s;
}

static void lockout_wait(void)
{
	const struct nova_theme *t = gfx_theme();
	u32 total = wait_seconds(lockstore_fail_count());
	u32 left = total;
	struct nova_rect card;
	char line[48];

	if (!total)
		return;

	card.w = W - (HI ? 112 : 80);
	card.h = HI ? 420 : 300;
	card.x = (W - card.w) / 2;
	card.y = (H - card.h) / 2;

	while (left) {
		ulong t0 = get_timer(0);
		int pct = (int)((left * 100u) / total);

		gfx_draw_wallpaper();
		gfx_draw_status_bar("LOCKED", g_touch);
		gfx_draw_glass_panel(&card, HI ? 44 : 32, 200, 1);
		gfx_draw_text_center(W / 2, card.y + (HI ? 68 : 46), HI ? 4 : 3,
				     t->danger, "TOO MANY ATTEMPTS");
		snprintf(line, sizeof(line), "Try again in %u s", (unsigned)left);
		gfx_draw_text_center(W / 2, card.y + (HI ? 184 : 128), HI ? 4 : 3, 0xFFFFFF, line);
		gfx_draw_progress(card.x + (HI ? 56 : 40), card.y + (HI ? 310 : 220),
				  card.w - (HI ? 112 : 80), HI ? 24 : 16,
				  pct, t->border, t->danger);
		gfx_present_full();

		while (get_timer(t0) < 1000) {
			nova_haptic_service();
			mdelay(20);
		}
		left--;
	}
}

void novalk_lock_gate(int touch_ok)
{
	char cred[16];
	char status[44];
	const char *st = NULL;
	int type;

	lockstore_init();
	if (!lockstore_enabled())
		return;

	if (gfx_init(0) != 0)
		return;

	W = gfx_width();
	H = gfx_height();
	HI = gfx_is_fhd();
	g_touch = touch_ok;
	nova_input_init(&g_in, touch_ok);
	type = lockstore_type();

	while (1) {
		lockout_wait();

		prompt(type, "NovaLK",
		       type == LOCK_PATTERN ? "Draw pattern to unlock" :
					      "Enter PIN to unlock",
		       st, st != NULL, 0, 1, cred);

		if (lockstore_verify(cred)) {
			lockstore_note_ok();
			memset(cred, 0, sizeof(cred));
			gfx_shutdown();
			return;
		}

		memset(cred, 0, sizeof(cred));
		lockstore_note_fail();
		nova_haptic_error();

		if (lockstore_fail_count() >= FREE_TRIES) {
			snprintf(status, sizeof(status), "Wrong %s", type_name(type));
		} else {
			snprintf(status, sizeof(status), "Wrong %s - %u tries left",
				 type_name(type),
				 (unsigned)(FREE_TRIES - lockstore_fail_count()));
		}
		st = status;
	}
}

static int verify_current(void)
{
	char cred[16];
	char status[44];
	const char *st = NULL;
	int type = lockstore_type();
	int tries;

	for (tries = 0; tries < VERIFY_TRIES; tries++) {
		lockout_wait();

		if (!prompt(type, "VERIFY",
			    type == LOCK_PATTERN ? "Draw current pattern" :
						   "Enter current PIN",
			    st, st != NULL, 1, 0, cred))
			return 0;

		if (lockstore_verify(cred)) {
			lockstore_note_ok();
			memset(cred, 0, sizeof(cred));
			return 1;
		}

		memset(cred, 0, sizeof(cred));
		lockstore_note_fail();
		nova_haptic_error();
		snprintf(status, sizeof(status), "Wrong %s", type_name(type));
		st = status;
	}

	show_toast_screen("TOO MANY TRIES", "Nothing was changed", gfx_theme()->danger, 1500);
	return 0;
}

static struct nova_rect g_btn_a, g_btn_b, g_btn_c;

static int choose_type(void)
{
	int x = 0, y = 0, touching;

	if (!g_touch)
		return LOCK_PIN;

	g_btn_a.w = g_btn_b.w = W - (HI ? 120 : 96);
	g_btn_a.h = g_btn_b.h = HI ? 196 : 136;
	g_btn_a.x = g_btn_b.x = (W - g_btn_a.w) / 2;
	g_btn_a.y = HI ? 620 : 400;
	g_btn_b.y = g_btn_a.y + g_btn_a.h + (HI ? 44 : 28);
	g_btn_c.w = HI ? 400 : 280;
	g_btn_c.h = HI ? 104 : 74;
	g_btn_c.x = (W - g_btn_c.w) / 2;
	g_btn_c.y = g_btn_b.y + g_btn_b.h + (HI ? 84 : 56);

	draw_lock_header("LOCK TYPE", "Choose unlock method", NULL, 0, 0);
	gfx_draw_button(&g_btn_a, "PIN CODE", HI ? 4 : 3, 0, 1, 0);
	gfx_draw_button(&g_btn_b, "PATTERN", HI ? 4 : 3, 0, 0, 0);
	gfx_draw_button(&g_btn_c, "CANCEL", HI ? 3 : 2, 0, 0, 0);
	gfx_present_full();

	while (1) {
		int ev = nova_input_poll(&g_in, &x, &y, &touching);

		if (ev & NEV_PWR)
			return LOCK_NONE;
		if (ev & NEV_TAP) {
			if (nova_inside(&g_btn_a, x, y)) {
				nova_haptic_tick();
				return LOCK_PIN;
			}
			if (nova_inside(&g_btn_b, x, y)) {
				nova_haptic_tick();
				return LOCK_PATTERN;
			}
			if (nova_inside(&g_btn_c, x, y)) {
				nova_haptic_tick();
				return LOCK_NONE;
			}
		}
		mdelay(8);
	}
}

static void do_set(void)
{
	char first[16], second[16];
	const char *st = NULL;
	int type;

	if (lockstore_enabled() && !verify_current())
		return;

	type = choose_type();
	if (type == LOCK_NONE)
		return;

	while (1) {
		if (!prompt(type, "NEW LOCK",
			    type == LOCK_PATTERN ? "Draw new pattern" :
						   "Enter new PIN",
			    st, st != NULL, 1, 0, first))
			return;

		if (!prompt(type, "CONFIRM",
			    type == LOCK_PATTERN ? "Draw pattern again" :
						   "Enter PIN again",
			    NULL, 0, 1, 0, second))
			return;

		if (strcmp(first, second) != 0) {
			nova_haptic_error();
			st = "Inputs did not match";
			continue;
		}
		break;
	}

	if (lockstore_set(type, first) == 0)
		show_toast_screen("LOCK ENABLED", "Boot menu is now protected",
				  gfx_theme()->ok, 1400);
	else
		show_toast_screen("NOT SAVED", "Flash store unavailable",
				  gfx_theme()->danger, 1800);

	memset(first, 0, sizeof(first));
	memset(second, 0, sizeof(second));
}

static void do_remove(void)
{
	if (!lockstore_enabled())
		return;
	if (!verify_current())
		return;

	if (lockstore_clear() == 0)
		show_toast_screen("LOCK REMOVED", "Boot menu is now unlocked",
				  gfx_theme()->ok, 1400);
	else
		show_toast_screen("ERROR", "Failed to clear lock",
				  gfx_theme()->danger, 1800);
}

static void settings_draw(struct nova_rect *back_btn)
{
	const struct nova_theme *t = gfx_theme();
	struct nova_rect card;
	int on = lockstore_enabled();
	int can = lockstore_writable();
	char line[48];

	gfx_draw_wallpaper();
	gfx_draw_status_bar("SECURITY", g_touch);

	back_btn->x = HI ? 36 : 24;
	back_btn->y = NOVA_STATUS_BAR_H + (HI ? 22 : 16);
	back_btn->w = HI ? 196 : 136;
	back_btn->h = HI ? 76 : 58;
	gfx_draw_button(back_btn, NULL, HI ? 3 : 2, 0, 0, 0);
	gfx_draw_icon(ICON_BACK, back_btn->x + (HI ? 42 : 30),
		      back_btn->y + back_btn->h / 2, HI ? 30 : 24, t->accent);
	gfx_draw_text(back_btn->x + (HI ? 70 : 50),
		      back_btn->y + (back_btn->h - (HI ? 48 : 32)) / 2,
		      HI ? 3 : 2, 0xFFFFFF, "BACK");
	if (HI)
		gfx_draw_text_center(W / 2, back_btn->y + 6, 4, t->accent, "SECURITY");
	else
		gfx_draw_text_center(W / 2 + 46, NOVA_STATUS_BAR_H + 22, 3, t->accent, "SECURITY");

	card.x = HI ? 44 : 36;
	card.y = HI ? 248 : 200;
	card.w = W - 2 * card.x;
	card.h = HI ? 256 : 180;
	gfx_draw_glass_panel(&card, HI ? 38 : 28, 175, on);
	gfx_draw_app_icon(card.x + (HI ? 40 : 28), card.y + (HI ? 58 : 42), HI ? 140 : 96,
			  ICON_SECURITY,
			  on ? 0x10B981 : 0x475569, on ? 0x047857 : 0x1E293B, 0);
	gfx_draw_text(card.x + (HI ? 216 : 150), card.y + (HI ? 62 : 44), HI ? 4 : 3,
		      0xFFFFFF, on ? "LOCK ACTIVE" : "UNLOCKED");
	if (on)
		snprintf(line, sizeof(line), "Method: %s  (SHA-256)",
			 type_name(lockstore_type()));
	else
		snprintf(line, sizeof(line), "%s",
			 can ? "No boot lock configured" : "Flash storage read-only");
	gfx_draw_text(card.x + (HI ? 216 : 150), card.y + (HI ? 150 : 106), HI ? 3 : 2,
		      on ? t->ok : (can ? t->text_dim : t->danger), line);

	gfx_draw_button(&g_btn_a, on ? "CHANGE PASSWORD" : "SET PASSWORD",
			HI ? 4 : 3, 0, 1, !can);
	gfx_draw_button(&g_btn_b, "REMOVE PASSWORD", HI ? 4 : 3, 0, 0, !on);
	gfx_present_full();
}

void novalk_lock_settings(int touch_ok)
{
	struct nova_rect back_btn;
	int x = 0, y = 0, touching;

	if (gfx_init(0) != 0)
		return;

	W = gfx_width();
	H = gfx_height();
	HI = gfx_is_fhd();
	g_touch = touch_ok;
	nova_input_init(&g_in, touch_ok);
	lockstore_init();

	g_btn_a.w = g_btn_b.w = W - (HI ? 88 : 72);
	g_btn_a.h = g_btn_b.h = HI ? 184 : 128;
	g_btn_a.x = g_btn_b.x = (W - g_btn_a.w) / 2;
	g_btn_a.y = HI ? 560 : 430;
	g_btn_b.y = g_btn_a.y + g_btn_a.h + (HI ? 40 : 26);

	settings_draw(&back_btn);

	while (1) {
		int ev = nova_input_poll(&g_in, &x, &y, &touching);

		if (ev & NEV_PWR)
			break;
		if (ev & NEV_TAP) {
			if (nova_inside(&back_btn, x, y)) {
				nova_haptic_tick();
				break;
			}
			if (nova_inside(&g_btn_a, x, y) && lockstore_writable()) {
				nova_haptic_tick();
				do_set();
				nova_input_init(&g_in, touch_ok);
				settings_draw(&back_btn);
			} else if (nova_inside(&g_btn_b, x, y) && lockstore_enabled()) {
				nova_haptic_tick();
				do_remove();
				nova_input_init(&g_in, touch_ok);
				settings_draw(&back_btn);
			}
		}
		mdelay(8);
	}

	gfx_shutdown();
}
