#include <string.h>
#include <printf.h>
#include <sys/types.h>
#include <platform/mt_typedefs.h>
#include <platform/mt_gpt.h>
#include <platform/timer.h>
#include <boot_menu.h>
#include "lock_store.h"
#include "nova_gfx.h"
#include "nova_input.h"

static int g_cell = 38;
#define CELL		g_cell
#define MAX_CELLS	1024
#define RING_MASK	(MAX_CELLS - 1)

#define TICK_START_MS	165
#define TICK_MIN_MS	72
#define TICK_STEP_MS	4

enum { DIR_UP = 0, DIR_RIGHT = 1, DIR_DOWN = 2, DIR_LEFT = 3 };

static const int dir_dx[4] = { 0, 1, 0, -1 };
static const int dir_dy[4] = { -1, 0, 1, 0 };

static int W, H;
static int cols, rows, ox, oy;
static u8 body_x[MAX_CELLS];
static u8 body_y[MAX_CELLS];
static u8 occ[MAX_CELLS];
static int head, len;
static int dir, pend_dir;
static int food_x, food_y;
static int score, best;
static int wrap_walls;
static u32 rng = 0x2545F491;

static struct nova_rect btn_exit, btn_mode, btn_dir[4], btn_again;

static u32 rnd(void)
{
	rng ^= rng << 13;
	rng ^= rng >> 17;
	rng ^= rng << 5;
	return rng;
}

static void save_prefs_best(void)
{
	struct novalk_prefs p;

	lockstore_get_prefs(&p);
	p.snake_walls = wrap_walls ? 1 : 0;
	if (score > (int)p.snake_best)
		p.snake_best = (u16)(score > 65535 ? 65535 : score);
	lockstore_save_prefs(&p);
}

static void layout_snake(void)
{
	int hi = gfx_is_fhd();
	int mx = hi ? 36 : 24;
	int gap = hi ? 24 : 16;
	int bw = (W - 2 * mx - 3 * gap) / 4;
	int bh = hi ? 156 : 108;
	int hud_end = NOVA_STATUS_BAR_H + (hi ? 186 : 132);
	int pad_h = hi ? 230 : 160;
	int i;

	g_cell = hi ? 54 : 38;
	cols = (W - (hi ? 52 : 36)) / CELL;
	rows = (H - hud_end - pad_h - (hi ? 40 : 32)) / CELL;
	while (cols * rows > MAX_CELLS)
		rows--;

	ox = (W - cols * CELL) / 2;
	oy = hud_end + (hi ? 12 : 8);

	for (i = 0; i < 4; i++) {
		btn_dir[i].x = mx + i * (bw + gap);
		btn_dir[i].y = H - pad_h + (hi ? 28 : 18);
		btn_dir[i].w = bw;
		btn_dir[i].h = bh;
	}
}

static void draw_cell_bg(int x, int y)
{
	u32 bg = ((x + y) & 1) ? 0x0C1526 : 0x0A1120;

	gfx_fill_rect(ox + x * CELL, oy + y * CELL, CELL, CELL, bg);
}

static void draw_segment(int x, int y, int is_head)
{
	const struct nova_theme *t = gfx_theme();
	int px = ox + x * CELL + 3;
	int py = oy + y * CELL + 3;
	int sz = CELL - 6;

	draw_cell_bg(x, y);
	if (is_head) {
		int ex1 = px + sz / 2, ey1 = py + sz / 2;
		int ex2 = ex1, ey2 = ey1;

		gfx_fill_rrect(px - 1, py - 1, sz + 2, sz + 2, 10, 0x4ADE80);
		if (dir == DIR_RIGHT) {
			ex1 = px + sz - 8; ey1 = py + 8;
			ex2 = px + sz - 8; ey2 = py + sz - 8;
		} else if (dir == DIR_LEFT) {
			ex1 = px + 8; ey1 = py + 8;
			ex2 = px + 8; ey2 = py + sz - 8;
		} else if (dir == DIR_UP) {
			ex1 = px + 8; ey1 = py + 8;
			ex2 = px + sz - 8; ey2 = py + 8;
		} else {
			ex1 = px + 8; ey1 = py + sz - 8;
			ex2 = px + sz - 8; ey2 = py + sz - 8;
		}
		gfx_fill_circle(ex1, ey1, 4, 0x06120E);
		gfx_fill_circle(ex2, ey2, 4, 0x06120E);
	} else {
		gfx_fill_rrect(px, py, sz, sz, 9, t->ok);
	}
}

static void draw_food(int x, int y)
{
	int cx = ox + x * CELL + CELL / 2;
	int cy = oy + y * CELL + CELL / 2;

	draw_cell_bg(x, y);
	gfx_fill_circle(cx, cy + 2, 13, 0xEF4444);
	gfx_fill_circle(cx - 4, cy - 2, 3, 0xFCA5A5);
	gfx_fill_rect(cx - 1, cy - 14, 3, 6, 0x4ADE80);
}

static void draw_hud(int touch_ok)
{
	const struct nova_theme *t = gfx_theme();
	int hi = gfx_is_fhd();
	int sc = hi ? 3 : 2;
	struct nova_rect hud = {
		hi ? 28 : 18, NOVA_STATUS_BAR_H + (hi ? 18 : 12),
		W - (hi ? 56 : 36), hi ? 152 : 108
	};
	char line[48];

	gfx_draw_status_bar("SNAKE", touch_ok);
	gfx_fill_rrect_vgrad(hud.x, hud.y, hud.w, hud.h, hi ? 30 : 22, t->surface_hi, t->bg_bot);
	gfx_stroke_rrect(hud.x, hud.y, hud.w, hud.h, hi ? 30 : 22, 1, 0x5B7399);

	gfx_draw_text(hud.x + (hi ? 32 : 22), hud.y + (hi ? 22 : 14), sc, 0x4ADE80, "SNAKE");
	snprintf(line, sizeof(line), "SCORE %d   BEST %d", score, best);
	gfx_draw_text(hud.x + (hi ? 32 : 22), hud.y + (hi ? 82 : 56), sc, 0xFFFFFF, line);

	btn_exit.w = hi ? 176 : 122;
	btn_exit.h = hi ? 80 : 56;
	btn_exit.x = hud.x + hud.w - btn_exit.w - (hi ? 24 : 16);
	btn_exit.y = hud.y + (hud.h - btn_exit.h) / 2;
	gfx_draw_button(&btn_exit, "EXIT", sc, 0, 0, 0);

	btn_mode.w = hi ? 196 : 136;
	btn_mode.h = hi ? 80 : 56;
	btn_mode.x = btn_exit.x - btn_mode.w - (hi ? 18 : 12);
	btn_mode.y = btn_exit.y;
	gfx_draw_button(&btn_mode, wrap_walls ? "WRAP" : "WALLS", sc, 0,
			wrap_walls, 0);
}

static void draw_pad(void)
{
	int i;

	for (i = 0; i < 4; i++) {
		int cx = btn_dir[i].x + btn_dir[i].w / 2;
		int cy = btn_dir[i].y + btn_dir[i].h / 2;
		int s = 18;

		gfx_draw_button(&btn_dir[i], NULL, 2, 0, 0, 0);
		if (i == DIR_UP) {
			gfx_draw_line(cx - s, cy + 8, cx, cy - 10, 5, 0xFFFFFF);
			gfx_draw_line(cx, cy - 10, cx + s, cy + 8, 5, 0xFFFFFF);
		} else if (i == DIR_DOWN) {
			gfx_draw_line(cx - s, cy - 8, cx, cy + 10, 5, 0xFFFFFF);
			gfx_draw_line(cx, cy + 10, cx + s, cy - 8, 5, 0xFFFFFF);
		} else if (i == DIR_LEFT) {
			gfx_draw_line(cx + 8, cy - s, cx - 10, cy, 5, 0xFFFFFF);
			gfx_draw_line(cx - 10, cy, cx + 8, cy + s, 5, 0xFFFFFF);
		} else {
			gfx_draw_line(cx - 8, cy - s, cx + 10, cy, 5, 0xFFFFFF);
			gfx_draw_line(cx + 10, cy, cx - 8, cy + s, 5, 0xFFFFFF);
		}
	}
}

static void draw_field(void)
{
	int x, y, i;

	gfx_fill_rrect(ox - 6, oy - 6, cols * CELL + 12, rows * CELL + 12, 14, 0x070D19);
	gfx_stroke_rrect(ox - 6, oy - 6, cols * CELL + 12, rows * CELL + 12,
			 14, 2, wrap_walls ? 0x22C55E : gfx_theme()->border_hi);

	for (y = 0; y < rows; y++)
		for (x = 0; x < cols; x++)
			draw_cell_bg(x, y);

	for (i = 0; i < len; i++) {
		int idx = (head - i) & RING_MASK;
		draw_segment(body_x[idx], body_y[idx], i == 0);
	}
	draw_food(food_x, food_y);
}

static void draw_game_over(int won)
{
	const struct nova_theme *t = gfx_theme();
	struct nova_rect card;
	char line[36];

	card.w = W - 120;
	card.h = 340;
	card.x = 60;
	card.y = oy + (rows * CELL - card.h) / 2;

	gfx_draw_glass_panel(&card, 30, 232, 1);
	gfx_draw_text_center(W / 2, card.y + 36, 4, won ? t->ok : t->danger,
			     won ? "YOU WIN" : "GAME OVER");

	snprintf(line, sizeof(line), "SCORE %d", score);
	gfx_draw_text_center(W / 2, card.y + 118, 3, t->accent, line);

	snprintf(line, sizeof(line), "BEST %d", best);
	gfx_draw_text_center(W / 2, card.y + 180, 2, t->text_dim, line);

	btn_again.w = 300;
	btn_again.h = 76;
	btn_again.x = (W - btn_again.w) / 2;
	btn_again.y = card.y + card.h - 104;
	gfx_draw_button(&btn_again, "PLAY AGAIN", 2, 0, 1, 0);
}

static int spawn_food(void)
{
	int total = cols * rows;
	int free_cells = total - len;
	int k, i;

	if (free_cells <= 0)
		return 0;

	k = (int)(rnd() % (u32)free_cells);
	for (i = 0; i < total; i++) {
		if (occ[i])
			continue;
		if (k-- == 0) {
			food_x = i % cols;
			food_y = i / cols;
			return 1;
		}
	}
	return 0;
}

static void game_reset(void)
{
	int i;
	int sx = cols / 2;
	int sy = rows / 2;

	memset(occ, 0, sizeof(occ));
	len = 3;
	head = 2;
	for (i = 0; i < len; i++) {
		body_x[i] = (u8)(sx - 2 + i);
		body_y[i] = (u8)sy;
		occ[sy * cols + (sx - 2 + i)] = 1;
	}
	dir = DIR_RIGHT;
	pend_dir = DIR_RIGHT;
	score = 0;
	spawn_food();
}

static int game_step(int *tick_ms, int touch_ok)
{
	int nx, ny;
	int tail_idx = (head - len + 1) & RING_MASK;
	int tx = body_x[tail_idx];
	int ty = body_y[tail_idx];
	int eat;

	if (((pend_dir + 2) & 3) != dir)
		dir = pend_dir;

	nx = body_x[head] + dir_dx[dir];
	ny = body_y[head] + dir_dy[dir];

	if (wrap_walls) {
		if (nx < 0) nx = cols - 1;
		else if (nx >= cols) nx = 0;
		if (ny < 0) ny = rows - 1;
		else if (ny >= rows) ny = 0;
	} else if (nx < 0 || ny < 0 || nx >= cols || ny >= rows) {
		return 1;
	}

	eat = (nx == food_x && ny == food_y);
	if (occ[ny * cols + nx] && (eat || !(nx == tx && ny == ty)))
		return 1;

	draw_segment(body_x[head], body_y[head], 0);

	if (!eat) {
		occ[ty * cols + tx] = 0;
		draw_cell_bg(tx, ty);
	} else {
		len++;
		score += 10;
		if (score > best) {
			best = score;
			save_prefs_best();
		}
		if (*tick_ms > TICK_MIN_MS)
			*tick_ms -= TICK_STEP_MS;
		nova_haptic_tick();
	}

	head = (head + 1) & RING_MASK;
	body_x[head] = (u8)nx;
	body_y[head] = (u8)ny;
	occ[ny * cols + nx] = 1;
	draw_segment(nx, ny, 1);

	if (eat) {
		if (!spawn_food())
			return 2;
		draw_food(food_x, food_y);
		draw_hud(touch_ok);
	}

	return 0;
}

void novalk_snake_play(int touch_ok)
{
	struct novalk_prefs prefs;
	struct nova_input in;
	int tick_ms, over;
	ulong last_tick, lock_until = 0;
	int x = 0, y = 0, touching, i;

	if (gfx_init(0) != 0)
		return;

	W = gfx_width();
	H = gfx_height();
	rng ^= (u32)get_timer(0) * 2654435761u;
	if (!rng)
		rng = 0x2545F491;

	lockstore_get_prefs(&prefs);
	best = (int)prefs.snake_best;
	wrap_walls = prefs.snake_walls ? 1 : 0;

	layout_snake();
	nova_input_init(&in, touch_ok);

restart:
	game_reset();
	tick_ms = TICK_START_MS;
	over = 0;

	gfx_draw_wallpaper();
	draw_hud(touch_ok);
	draw_pad();
	draw_field();
	gfx_present_full();
	last_tick = get_timer(0);

	while (1) {
		int ev = nova_input_poll(&in, &x, &y, &touching);

		if (ev & NEV_PWR)
			break;
		if (ev & NEV_VOLUP)
			pend_dir = (dir + 3) & 3;
		if (ev & NEV_VOLDN)
			pend_dir = (dir + 1) & 3;

		if (ev & NEV_SWIPE_UP)
			pend_dir = DIR_UP;
		else if (ev & NEV_SWIPE_RIGHT)
			pend_dir = DIR_RIGHT;
		else if (ev & NEV_SWIPE_DOWN)
			pend_dir = DIR_DOWN;
		else if (ev & NEV_SWIPE_LEFT)
			pend_dir = DIR_LEFT;

		if (ev & NEV_TAP) {
			if (nova_inside(&btn_exit, x, y)) {
				nova_haptic_tick();
				break;
			}
			if (nova_inside(&btn_mode, x, y)) {
				wrap_walls = !wrap_walls;
				save_prefs_best();
				nova_haptic_tick();
				draw_hud(touch_ok);
				gfx_stroke_rrect(ox - 6, oy - 6, cols * CELL + 12,
						 rows * CELL + 12, 14, 2,
						 wrap_walls ? 0x22C55E : gfx_theme()->border_hi);
				gfx_present();
			} else if (over) {
				if (get_timer(0) >= lock_until &&
				    nova_inside(&btn_again, x, y)) {
					nova_haptic_confirm();
					goto restart;
				}
			} else {
				for (i = 0; i < 4; i++) {
					if (nova_inside(&btn_dir[i], x, y)) {
						pend_dir = i;
						nova_haptic_tick();
						break;
					}
				}
			}
		}

		if (!over && get_timer(last_tick) >= (ulong)tick_ms) {
			last_tick = get_timer(0);
			over = game_step(&tick_ms, touch_ok);

			if (over) {
				lock_until = get_timer(0) + 550;
				nova_haptic_error();
				draw_hud(touch_ok);
				draw_game_over(over == 2);
			}
			gfx_present();
		}

		mdelay(8);
	}

	nova_input_wait_release(touch_ok, 800);
	gfx_shutdown();
}
