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

#define PM_COLS		19
#define PM_ROWS		21
static int g_pm_tile = 36;
#define PM_TILE		g_pm_tile
#define PM_SUB		6
#define PM_GHOSTS	4

enum { PM_UP = 0, PM_RIGHT = 1, PM_DOWN = 2, PM_LEFT = 3 };

static const int pm_dx[4] = { 0, 1, 0, -1 };
static const int pm_dy[4] = { -1, 0, 1, 0 };

static const char pm_template[PM_ROWS][PM_COLS + 1] = {
	"###################",
	"#........#........#",
	"#o##.###.#.###.##o#",
	"#.................#",
	"#.##.#.#####.#.##.#",
	"#....#...#...#....#",
	"####.### # ###.####",
	"   #.#       #.#   ",
	"####.# ##-## #.####",
	"    .  #   #  .    ",
	"####.# ##### #.####",
	"   #.#       #.#   ",
	"####.# ##### #.####",
	"#........#........#",
	"#.##.###.#.###.##.#",
	"#o.#..... .....#.o#",
	"##.#.#.#####.#.#.##",
	"#....#...#...#....#",
	"#.######.#.######.#",
	"#.................#",
	"###################"
};

struct pm_ghost {
	int tx, ty;
	int sx, sy;
	int dir;
	int fright;
	int eaten;
	int home_delay;
	u32 color;
};

static int W, H;
static int ox, oy;
static char board[PM_ROWS][PM_COLS];
static int dots_left;
static int score, best, lives, level;
static int combo;
static int pac_tx, pac_ty, pac_sx, pac_sy;
static int pac_dir, pac_want;
static int mouth_phase;
static int fruit_timer, fruit_active;
static u32 pm_rng = 0x51A7B3C9;
static struct pm_ghost ghosts[PM_GHOSTS];
static struct nova_rect btn_exit, btn_dpad[4], btn_again;

static u32 pm_rand(void)
{
	pm_rng ^= pm_rng << 13;
	pm_rng ^= pm_rng >> 17;
	pm_rng ^= pm_rng << 5;
	return pm_rng;
}

static int is_wall(int tx, int ty, int allow_gate)
{
	char c;

	if (ty < 0 || ty >= PM_ROWS)
		return 1;
	if (tx < 0 || tx >= PM_COLS)
		return (ty != 9);
	c = board[ty][tx];
	if (c == '#')
		return 1;
	if (c == '-' && !allow_gate)
		return 1;
	return 0;
}

static int wrap_col(int tx)
{
	if (tx < 0)
		return PM_COLS - 1;
	if (tx >= PM_COLS)
		return 0;
	return tx;
}

static void save_best(void)
{
	struct novalk_prefs p;

	if (score > best) {
		best = score;
		lockstore_get_prefs(&p);
		if (best > (int)p.pacman_best) {
			p.pacman_best = (u16)(best > 65535 ? 65535 : best);
			lockstore_save_prefs(&p);
		}
	}
}

static void reset_entities(void)
{
	static const u32 gcol[PM_GHOSTS] = { 0xFF3B30, 0xFF7CE5, 0x38BDF8, 0xFB923C };
	static const int gx[PM_GHOSTS] = { 9, 8, 9, 10 };
	static const int gy[PM_GHOSTS] = { 7, 9, 9, 9 };
	static const int gd[PM_GHOSTS] = { PM_LEFT, PM_UP, PM_UP, PM_UP };
	static const int gdelay[PM_GHOSTS] = { 0, 25, 55, 85 };
	int i;

	pac_tx = 9;
	pac_ty = 15;
	pac_sx = 0;
	pac_sy = 0;
	pac_dir = PM_LEFT;
	pac_want = PM_LEFT;
	mouth_phase = 2;
	combo = 0;

	for (i = 0; i < PM_GHOSTS; i++) {
		ghosts[i].tx = gx[i];
		ghosts[i].ty = gy[i];
		ghosts[i].sx = 0;
		ghosts[i].sy = 0;
		ghosts[i].dir = gd[i];
		ghosts[i].fright = 0;
		ghosts[i].eaten = 0;
		ghosts[i].home_delay = gdelay[i];
		ghosts[i].color = gcol[i];
	}
}

static void load_level(void)
{
	int r, c;

	dots_left = 0;
	fruit_active = 0;
	fruit_timer = 0;
	for (r = 0; r < PM_ROWS; r++) {
		for (c = 0; c < PM_COLS; c++) {
			board[r][c] = pm_template[r][c];
			if (board[r][c] == '.' || board[r][c] == 'o')
				dots_left++;
		}
	}
	reset_entities();
}

static void draw_pac_sprite(int cx, int cy, int rad, int dir, int mouth_open)
{
	int y, x;

	for (y = -rad; y <= rad; y++) {
		for (x = -rad; x <= rad; x++) {
			int rx, ry, ay;

			if (x * x + y * y > rad * rad)
				continue;

			if (mouth_open) {
				if (dir == PM_RIGHT) {
					rx = x; ry = y;
				} else if (dir == PM_LEFT) {
					rx = -x; ry = y;
				} else if (dir == PM_UP) {
					rx = -y; ry = x;
				} else {
					rx = y; ry = x;
				}
				ay = ry < 0 ? -ry : ry;
				if (rx > 0 && ay * 10 < rx * (mouth_open == 2 ? 8 : 4))
					continue;
			}
			gfx_put_pixel(cx + x, cy + y, 0xFACC15);
		}
	}
}

static void draw_ghost_sprite(const struct pm_ghost *g, int cx, int cy, int rad, int frame)
{
	u32 body = g->color;
	int ex = pm_dx[g->dir] * 2;
	int ey = pm_dy[g->dir] * 2;

	if (g->fright > 0) {
		if (g->fright < 40 && ((frame >> 2) & 1))
			body = 0xE2E8F0;
		else
			body = 0x2563EB;
	}

	if (!g->eaten) {
		gfx_fill_circle(cx, cy - 2, rad - 1, body);
		gfx_fill_rect(cx - rad + 1, cy - 2, (rad - 1) * 2 + 1, rad + 1, body);
		gfx_fill_circle(cx - rad + 5, cy + rad - 2, 4, body);
		gfx_fill_circle(cx, cy + rad - 2, 4, body);
		gfx_fill_circle(cx + rad - 5, cy + rad - 2, 4, body);
	}

	if (g->fright > 0 && !g->eaten) {
		gfx_fill_circle(cx - 5, cy - 3, 2, 0xFFFFFF);
		gfx_fill_circle(cx + 5, cy - 3, 2, 0xFFFFFF);
		gfx_fill_rect(cx - 7, cy + 4, 14, 2, 0xFDE047);
	} else {
		gfx_fill_circle(cx - 5, cy - 3, 4, 0xFFFFFF);
		gfx_fill_circle(cx + 5, cy - 3, 4, 0xFFFFFF);
		gfx_fill_circle(cx - 5 + ex, cy - 3 + ey, 2, 0x0F172A);
		gfx_fill_circle(cx + 5 + ex, cy - 3 + ey, 2, 0x0F172A);
	}
}

static void draw_hud(int touch_ok)
{
	const struct nova_theme *t = gfx_theme();
	int hi = gfx_is_fhd();
	struct nova_rect hud;
	char line[48];
	int i;

	hud.x = hi ? 36 : 18;
	hud.y = NOVA_STATUS_BAR_H + (hi ? 18 : 12);
	hud.w = W - 2 * hud.x;
	hud.h = hi ? 152 : 108;

	gfx_draw_status_bar("PAC-MAN", touch_ok);
	gfx_fill_rrect_vgrad(hud.x, hud.y, hud.w, hud.h, hi ? 30 : 22, t->surface_hi, t->bg_bot);
	gfx_stroke_rrect(hud.x, hud.y, hud.w, hud.h, hi ? 30 : 22, 1, 0x5B7399);

	btn_exit.w = hi ? 188 : 132;
	btn_exit.h = hi ? 82 : 56;
	btn_exit.x = hud.x + hud.w - btn_exit.w - (hi ? 22 : 16);
	btn_exit.y = hud.y + (hud.h - btn_exit.h) / 2;

	gfx_draw_text(hud.x + (hi ? 30 : 22), hud.y + (hi ? 20 : 14),
		      hi ? 3 : 2, 0xFACC15, "PAC-MAN");
	snprintf(line, sizeof(line), "SCORE %d   BEST %d", score, best);
	gfx_draw_text_clip(hud.x + (hi ? 30 : 22), hud.y + (hi ? 84 : 56),
			   btn_exit.x - hud.x - (hi ? 46 : 30),
			   hi ? 3 : 2, 0xFFFFFF, line);

	snprintf(line, sizeof(line), "L%d", level);
	gfx_draw_text(hud.x + (hi ? 240 : 178), hud.y + (hi ? 20 : 14),
		      hi ? 3 : 2, t->accent, line);

	for (i = 0; i < lives && i < 4; i++)
		draw_pac_sprite(hud.x + hud.w - (hi ? 252 : 190) - i * (hi ? 44 : 32),
				hud.y + (hi ? 42 : 30), hi ? 14 : 10, PM_RIGHT, 2);

	gfx_draw_button(&btn_exit, "EXIT", hi ? 3 : 2, 0, 0, 0);
}

static void draw_arrow_btn(const struct nova_rect *r, int dir)
{
	int hi = gfx_is_fhd();
	int cx = r->x + r->w / 2;
	int cy = r->y + r->h / 2;
	int s = hi ? 26 : 18;
	int d1 = hi ? 12 : 8;
	int d2 = hi ? 14 : 10;
	int th = hi ? 7 : 5;

	gfx_draw_button(r, NULL, hi ? 3 : 2, 0, 0, 0);
	if (dir == PM_UP) {
		gfx_draw_line(cx - s, cy + d1, cx, cy - d2, th, 0xFFFFFF);
		gfx_draw_line(cx, cy - d2, cx + s, cy + d1, th, 0xFFFFFF);
	} else if (dir == PM_DOWN) {
		gfx_draw_line(cx - s, cy - d1, cx, cy + d2, th, 0xFFFFFF);
		gfx_draw_line(cx, cy + d2, cx + s, cy - d1, th, 0xFFFFFF);
	} else if (dir == PM_LEFT) {
		gfx_draw_line(cx + d1, cy - s, cx - d2, cy, th, 0xFFFFFF);
		gfx_draw_line(cx - d2, cy, cx + d1, cy + s, th, 0xFFFFFF);
	} else {
		gfx_draw_line(cx - d1, cy - s, cx + d2, cy, th, 0xFFFFFF);
		gfx_draw_line(cx + d2, cy, cx - d1, cy + s, th, 0xFFFFFF);
	}
}

static void draw_dpad(void)
{
	int i;

	for (i = 0; i < 4; i++)
		draw_arrow_btn(&btn_dpad[i], i);
}

static void draw_maze(int frame)
{
	int hi = gfx_is_fhd();
	int r, c, i;

	gfx_fill_rrect(ox - 8, oy - 8, PM_COLS * PM_TILE + 16,
		       PM_ROWS * PM_TILE + 16, hi ? 22 : 18, 0x050914);
	gfx_stroke_rrect(ox - 8, oy - 8, PM_COLS * PM_TILE + 16,
			 PM_ROWS * PM_TILE + 16, hi ? 22 : 18, 2, 0x1D4ED8);

	for (r = 0; r < PM_ROWS; r++) {
		int py = oy + r * PM_TILE;

		for (c = 0; c < PM_COLS; c++) {
			int px = ox + c * PM_TILE;
			char ch = board[r][c];

			if (ch == '#') {
				gfx_fill_rrect(px + 2, py + 2, PM_TILE - 4, PM_TILE - 4,
					       hi ? 10 : 7, 0x1E3A8A);
				gfx_stroke_rrect(px + 3, py + 3, PM_TILE - 6, PM_TILE - 6,
						 hi ? 9 : 6, 1, 0x38BDF8);
			} else if (ch == '-') {
				gfx_fill_rect(px, py + PM_TILE / 2 - (hi ? 4 : 3),
					      PM_TILE, hi ? 8 : 6, 0xF472B6);
			} else if (ch == '.') {
				gfx_fill_circle(px + PM_TILE / 2, py + PM_TILE / 2,
						hi ? 6 : 4, 0xFDE68A);
			} else if (ch == 'o') {
				int pr = ((frame >> 2) & 1) ? (hi ? 13 : 9) : (hi ? 10 : 7);
				gfx_fill_circle(px + PM_TILE / 2, py + PM_TILE / 2, pr, 0xFEF08A);
			}
		}
	}

	if (fruit_active) {
		int fx = ox + 9 * PM_TILE + PM_TILE / 2;
		int fy = oy + 11 * PM_TILE + PM_TILE / 2;

		gfx_fill_circle(fx - (hi ? 7 : 5), fy + (hi ? 6 : 4), hi ? 9 : 6, 0xEF4444);
		gfx_fill_circle(fx + (hi ? 7 : 5), fy + (hi ? 7 : 5), hi ? 9 : 6, 0xDC2626);
		gfx_draw_line(fx - (hi ? 6 : 4), fy - (hi ? 3 : 2),
			      fx + 1, fy - (hi ? 13 : 9), hi ? 3 : 2, 0x22C55E);
		gfx_draw_line(fx + (hi ? 6 : 4), fy - (hi ? 2 : 1),
			      fx + 1, fy - (hi ? 13 : 9), hi ? 3 : 2, 0x22C55E);
	}

	{
		int pcx = ox + pac_tx * PM_TILE + PM_TILE / 2 + (pac_sx * PM_TILE) / PM_SUB;
		int pcy = oy + pac_ty * PM_TILE + PM_TILE / 2 + (pac_sy * PM_TILE) / PM_SUB;
		int mopen = (mouth_phase & 3) == 0 ? 0 : ((mouth_phase & 3) == 2 ? 2 : 1);

		draw_pac_sprite(pcx, pcy, hi ? 21 : 15, pac_dir, mopen);
	}

	for (i = 0; i < PM_GHOSTS; i++) {
		int gcx = ox + ghosts[i].tx * PM_TILE + PM_TILE / 2 +
			  (ghosts[i].sx * PM_TILE) / PM_SUB;
		int gcy = oy + ghosts[i].ty * PM_TILE + PM_TILE / 2 +
			  (ghosts[i].sy * PM_TILE) / PM_SUB;

		draw_ghost_sprite(&ghosts[i], gcx, gcy, hi ? 20 : 14, frame);
	}
}

static void draw_overlay(const char *title, u32 col)
{
	int hi = gfx_is_fhd();
	struct nova_rect card;
	char line[36];

	card.w = W - (hi ? 160 : 120);
	card.h = hi ? 460 : 340;
	card.x = (W - card.w) / 2;
	card.y = oy + (PM_ROWS * PM_TILE - card.h) / 2;

	gfx_draw_glass_panel(&card, hi ? 40 : 30, 232, 1);
	gfx_draw_text_center(W / 2, card.y + (hi ? 52 : 36), hi ? 5 : 4, col, title);

	snprintf(line, sizeof(line), "SCORE %d", score);
	gfx_draw_text_center(W / 2, card.y + (hi ? 162 : 116), hi ? 4 : 3, 0xFACC15, line);

	snprintf(line, sizeof(line), "BEST %d   LEVEL %d", best, level);
	gfx_draw_text_center(W / 2, card.y + (hi ? 248 : 178), hi ? 3 : 2,
			     gfx_theme()->text_dim, line);

	btn_again.w = hi ? 420 : 300;
	btn_again.h = hi ? 104 : 76;
	btn_again.x = (W - btn_again.w) / 2;
	btn_again.y = card.y + card.h - (hi ? 136 : 104);
	gfx_draw_button(&btn_again, "PLAY AGAIN", hi ? 3 : 2, 0, 1, 0);
}

static void step_pacman(int *hud_dirty)
{
	if (pac_sx == 0 && pac_sy == 0) {
		int nx = pac_tx + pm_dx[pac_want];
		int ny = pac_ty + pm_dy[pac_want];

		if (!is_wall(nx, ny, 0))
			pac_dir = pac_want;

		nx = pac_tx + pm_dx[pac_dir];
		ny = pac_ty + pm_dy[pac_dir];
		if (is_wall(nx, ny, 0))
			return;
	}

	pac_sx += pm_dx[pac_dir];
	pac_sy += pm_dy[pac_dir];
	mouth_phase++;

	if (pac_sx >= PM_SUB || pac_sx <= -PM_SUB ||
	    pac_sy >= PM_SUB || pac_sy <= -PM_SUB) {
		char cell;

		pac_tx = wrap_col(pac_tx + pm_dx[pac_dir]);
		pac_ty += pm_dy[pac_dir];
		pac_sx = 0;
		pac_sy = 0;

		cell = board[pac_ty][pac_tx];
		if (cell == '.') {
			board[pac_ty][pac_tx] = ' ';
			score += 10;
			dots_left--;
			*hud_dirty = 1;
			if (dots_left == 110 || dots_left == 50) {
				fruit_active = 1;
				fruit_timer = 260;
			}
		} else if (cell == 'o') {
			int i;
			int dur = 210 - (level - 1) * 25;

			if (dur < 80)
				dur = 80;
			board[pac_ty][pac_tx] = ' ';
			score += 50;
			dots_left--;
			combo = 0;
			for (i = 0; i < PM_GHOSTS; i++) {
				if (!ghosts[i].eaten) {
					ghosts[i].fright = dur;
					ghosts[i].dir = (ghosts[i].dir + 2) & 3;
				}
			}
			nova_haptic_tick();
			*hud_dirty = 1;
		}

		if (fruit_active && pac_tx == 9 && pac_ty == 11) {
			fruit_active = 0;
			score += 100;
			nova_haptic_confirm();
			*hud_dirty = 1;
		}

		save_best();
	}
}

static int ghost_choose_dir(const struct pm_ghost *g, int idx)
{
	int rev = (g->dir + 2) & 3;
	int target_x = pac_tx;
	int target_y = pac_ty;
	int best_dir = -1;
	int best_dist = 1000000;
	int allow_gate = (g->eaten || (g->ty >= 8 && g->ty <= 10 && g->tx >= 8 && g->tx <= 10));
	int d;

	if (g->eaten) {
		target_x = 9;
		target_y = 9;
	} else if (g->ty >= 8 && g->ty <= 10 && g->tx >= 8 && g->tx <= 10) {
		target_x = 9;
		target_y = 7;
	} else if (idx == 1) {
		target_x = pac_tx + pm_dx[pac_dir] * 4;
		target_y = pac_ty + pm_dy[pac_dir] * 4;
	} else if (idx == 2) {
		target_x = pac_tx - pm_dx[pac_dir] * 2;
		target_y = pac_ty + pm_dy[pac_dir] * 3;
	} else if (idx == 3) {
		int dx = pac_tx - g->tx;
		int dy = pac_ty - g->ty;
		if (dx * dx + dy * dy < 36) {
			target_x = 1;
			target_y = PM_ROWS - 2;
		}
	}

	if (g->fright > 0 && !g->eaten) {
		int opts[4], n = 0;

		for (d = 0; d < 4; d++) {
			if (d == rev)
				continue;
			if (!is_wall(g->tx + pm_dx[d], g->ty + pm_dy[d], allow_gate))
				opts[n++] = d;
		}
		if (n > 0)
			return opts[pm_rand() % (u32)n];
		return rev;
	}

	for (d = 0; d < 4; d++) {
		int nx, ny, dx, dy, dist;

		if (d == rev)
			continue;
		nx = g->tx + pm_dx[d];
		ny = g->ty + pm_dy[d];
		if (is_wall(nx, ny, allow_gate))
			continue;
		dx = nx - target_x;
		dy = ny - target_y;
		dist = dx * dx + dy * dy;
		if (dist < best_dist) {
			best_dist = dist;
			best_dir = d;
		}
	}

	if (best_dir >= 0)
		return best_dir;
	return rev;
}

static void step_ghosts(int tick_num)
{
	int i;

	for (i = 0; i < PM_GHOSTS; i++) {
		struct pm_ghost *g = &ghosts[i];
		int steps = 1;
		int s;

		if (g->home_delay > 0) {
			g->home_delay--;
			continue;
		}
		if (g->fright > 0) {
			g->fright--;
			if ((tick_num & 1) == 0 && !g->eaten)
				continue;
		} else if (!g->eaten && level == 1 && (tick_num % 4) == 0) {
			continue;
		}
		if (g->eaten)
			steps = 2;

		for (s = 0; s < steps; s++) {
			if (g->sx == 0 && g->sy == 0) {
				if (g->eaten && g->tx == 9 && g->ty == 9) {
					g->eaten = 0;
					g->fright = 0;
				}
				g->dir = ghost_choose_dir(g, i);
			}

			g->sx += pm_dx[g->dir];
			g->sy += pm_dy[g->dir];
			if (g->sx >= PM_SUB || g->sx <= -PM_SUB ||
			    g->sy >= PM_SUB || g->sy <= -PM_SUB) {
				g->tx = wrap_col(g->tx + pm_dx[g->dir]);
				g->ty += pm_dy[g->dir];
				g->sx = 0;
				g->sy = 0;
			}
		}
	}
}

static int check_collisions(int *hud_dirty)
{
	int px = pac_tx * PM_SUB + pac_sx;
	int py = pac_ty * PM_SUB + pac_sy;
	int i;

	for (i = 0; i < PM_GHOSTS; i++) {
		struct pm_ghost *g = &ghosts[i];
		int gx = g->tx * PM_SUB + g->sx;
		int gy = g->ty * PM_SUB + g->sy;
		int dx = px - gx;
		int dy = py - gy;

		if (g->eaten)
			continue;
		if (dx < 0) dx = -dx;
		if (dy < 0) dy = -dy;
		if (dx <= 3 && dy <= 3) {
			if (g->fright > 0) {
				int pts = 200 << (combo < 3 ? combo : 3);
				combo++;
				score += pts;
				save_best();
				g->eaten = 1;
				g->fright = 0;
				nova_haptic_confirm();
				*hud_dirty = 1;
			} else {
				return 1;
			}
		}
	}
	return 0;
}

static void layout_pacman(void)
{
	int hi = gfx_is_fhd();
	int pad_y, bw, bh, cx, vgap, hgap, avail_top, dpad_h;

	g_pm_tile = hi ? 52 : 36;
	ox = (W - PM_COLS * PM_TILE) / 2;
	oy = NOVA_STATUS_BAR_H + (hi ? 196 : 138);

	bw = hi ? 248 : 136;
	bh = hi ? 156 : 104;
	vgap = hi ? 28 : 18;
	hgap = hi ? 32 : 22;
	cx = W / 2;

	avail_top = oy + PM_ROWS * PM_TILE + (hi ? 36 : 42);
	dpad_h = 2 * bh + vgap;
	if (hi && H - 64 - avail_top > dpad_h)
		pad_y = avail_top + (H - 64 - avail_top - dpad_h) / 2;
	else
		pad_y = avail_top;

	btn_dpad[PM_UP].x = cx - bw / 2;
	btn_dpad[PM_UP].y = pad_y;
	btn_dpad[PM_UP].w = bw;
	btn_dpad[PM_UP].h = bh;

	btn_dpad[PM_DOWN].x = cx - bw / 2;
	btn_dpad[PM_DOWN].y = pad_y + bh + vgap;
	btn_dpad[PM_DOWN].w = bw;
	btn_dpad[PM_DOWN].h = bh;

	btn_dpad[PM_LEFT].x = cx - bw / 2 - bw - hgap;
	btn_dpad[PM_LEFT].y = pad_y + (dpad_h - bh) / 2;
	btn_dpad[PM_LEFT].w = bw;
	btn_dpad[PM_LEFT].h = bh;

	btn_dpad[PM_RIGHT].x = cx + bw / 2 + hgap;
	btn_dpad[PM_RIGHT].y = pad_y + (dpad_h - bh) / 2;
	btn_dpad[PM_RIGHT].w = bw;
	btn_dpad[PM_RIGHT].h = bh;
}

void novalk_pacman_play(int touch_ok)
{
	struct novalk_prefs prefs;
	struct nova_input in;
	int over, frame, tick_num;
	ulong last_tick, lock_until = 0;
	int x = 0, y = 0, touching, i;

	if (gfx_init(0) != 0)
		return;

	W = gfx_width();
	H = gfx_height();
	pm_rng ^= (u32)get_timer(0) * 2654435761u;
	if (!pm_rng)
		pm_rng = 0x51A7B3C9;

	lockstore_get_prefs(&prefs);
	best = (int)prefs.pacman_best;

	layout_pacman();
	nova_input_init(&in, touch_ok);

restart:
	score = 0;
	lives = 3;
	level = 1;
	over = 0;
	frame = 0;
	tick_num = 0;
	load_level();

	gfx_draw_wallpaper();
	draw_hud(touch_ok);
	draw_maze(frame);
	draw_dpad();
	gfx_present_full();
	last_tick = get_timer(0);

	while (1) {
		int ev = nova_input_poll(&in, &x, &y, &touching);

		if (ev & NEV_PWR)
			break;
		if (ev & NEV_VOLUP)
			pac_want = (pac_dir + 3) & 3;
		if (ev & NEV_VOLDN)
			pac_want = (pac_dir + 1) & 3;

		if (ev & NEV_SWIPE_UP)
			pac_want = PM_UP;
		else if (ev & NEV_SWIPE_RIGHT)
			pac_want = PM_RIGHT;
		else if (ev & NEV_SWIPE_DOWN)
			pac_want = PM_DOWN;
		else if (ev & NEV_SWIPE_LEFT)
			pac_want = PM_LEFT;

		if (ev & NEV_TAP) {
			if (nova_inside(&btn_exit, x, y)) {
				nova_haptic_tick();
				break;
			}
			if (over) {
				if (get_timer(0) >= lock_until &&
				    nova_inside(&btn_again, x, y)) {
					nova_haptic_confirm();
					goto restart;
				}
			} else {
				for (i = 0; i < 4; i++) {
					if (nova_inside(&btn_dpad[i], x, y)) {
						pac_want = i;
						nova_haptic_tick();
						break;
					}
				}
			}
		}

		if (!over && get_timer(last_tick) >= 24) {
			int hud_dirty = 0;

			last_tick = get_timer(0);
			frame++;
			tick_num++;

			if (fruit_active && --fruit_timer <= 0)
				fruit_active = 0;

			step_pacman(&hud_dirty);
			step_ghosts(tick_num);

			if (dots_left <= 0) {
				level++;
				score += 200;
				save_best();
				nova_haptic_confirm();
				load_level();
				hud_dirty = 1;
			} else if (check_collisions(&hud_dirty)) {
				lives--;
				nova_haptic_error();
				hud_dirty = 1;
				if (lives <= 0) {
					over = 1;
					lock_until = get_timer(0) + 550;
				} else {
					reset_entities();
					draw_hud(touch_ok);
					draw_maze(frame);
					gfx_present();
					mdelay(450);
					last_tick = get_timer(0);
					continue;
				}
			}

			if (hud_dirty)
				draw_hud(touch_ok);
			draw_maze(frame);
			if (over)
				draw_overlay("GAME OVER", gfx_theme()->danger);
			gfx_present();
		}

		mdelay(6);
	}

	nova_input_wait_release(touch_ok, 800);
	gfx_shutdown();
}
