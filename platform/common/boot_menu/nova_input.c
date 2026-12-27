#include <string.h>
#include <platform/mt_typedefs.h>
#include <platform/mtk_key.h>
#include <platform/mt_gpt.h>
#include <platform/timer.h>
#include <platform/upmu_common.h>
#ifdef TARGET_FLEUR
#include <platform/mt_gpio.h>
#endif
#include <target/cust_key.h>
#include <video.h>
#ifdef MTK_TPD_SUPPORT
#include <dev/tpd.h>
#include <target/cust_tpd.h>
#endif
#include "nova_input.h"

#ifndef MTK_PMIC_PWR_KEY
#define MTK_PMIC_PWR_KEY 8
#endif

#define SWIPE_THRESHOLD	56
#define RELEASE_FRAMES	2
#define VIBR_VOSEL_2V8	0x9

static int g_haptic_enabled = 1;
static int g_haptic_active;
static int g_haptic_phase;
static ulong g_haptic_start;
static ulong g_haptic_dur;

static void vibr_hw_set(int on)
{
#ifdef TARGET_FLEUR
	mt_set_gpio_mode(GPIO173 | 0x80000000, GPIO_MODE_00);
	mt_set_gpio_dir(GPIO173 | 0x80000000, GPIO_DIR_OUT);
	mt_set_gpio_mode(GPIO171 | 0x80000000, GPIO_MODE_00);
	mt_set_gpio_dir(GPIO171 | 0x80000000, GPIO_DIR_OUT);
	if (on) {
		mt_set_gpio_out(GPIO173 | 0x80000000, GPIO_OUT_ONE);
	} else {
		mt_set_gpio_out(GPIO171 | 0x80000000, GPIO_OUT_ZERO);
		mt_set_gpio_out(GPIO173 | 0x80000000, GPIO_OUT_ZERO);
	}
#else
	if (on) {
		pmic_set_register_value(PMIC_RG_VIBR_VOSEL, VIBR_VOSEL_2V8);
		pmic_set_register_value(PMIC_RG_LDO_VIBR_EN, 1);
	} else {
		pmic_set_register_value(PMIC_RG_LDO_VIBR_EN, 0);
	}
#endif
}

#ifdef TARGET_FLEUR
static void vibr_fleur_pulse(int ms)
{
	int cycles = ms / 5;
	int i;

	if (cycles < 1)
		cycles = 1;
	vibr_hw_set(1);
	for (i = 0; i < cycles; i++) {
		mt_set_gpio_out(GPIO171 | 0x80000000, GPIO_OUT_ONE);
		udelay(2500);
		mt_set_gpio_out(GPIO171 | 0x80000000, GPIO_OUT_ZERO);
		udelay(2500);
	}
	vibr_hw_set(0);
}
#endif

void nova_haptic_set_enabled(int enabled)
{
	g_haptic_enabled = enabled ? 1 : 0;
	if (!g_haptic_enabled)
		nova_haptic_stop();
}

int nova_haptic_get_enabled(void)
{
	return g_haptic_enabled;
}

void nova_haptic_pulse(int ms)
{
	if (!g_haptic_enabled || ms <= 0)
		return;
	if (ms > 120)
		ms = 120;

#ifdef TARGET_FLEUR
	vibr_fleur_pulse(ms);
	return;
#endif

	vibr_hw_set(1);
	g_haptic_active = 1;
	g_haptic_phase = 0;
	g_haptic_start = get_timer(0);
	g_haptic_dur = (ulong)ms;
}

void nova_haptic_tick(void)
{
#ifdef TARGET_FLEUR
	nova_haptic_pulse(10);
#else
	nova_haptic_pulse(16);
#endif
}

void nova_haptic_confirm(void)
{
	nova_haptic_pulse(28);
}

void nova_haptic_error(void)
{
	if (!g_haptic_enabled)
		return;
#ifdef TARGET_FLEUR
	vibr_fleur_pulse(25);
	mdelay(35);
	vibr_fleur_pulse(25);
	return;
#endif
	vibr_hw_set(1);
	g_haptic_active = 1;
	g_haptic_phase = 1;
	g_haptic_start = get_timer(0);
	g_haptic_dur = 26;
}

void nova_haptic_service(void)
{
	if (!g_haptic_active)
		return;

	if (get_timer(g_haptic_start) < g_haptic_dur)
		return;

	if (g_haptic_phase == 1) {
		vibr_hw_set(0);
		g_haptic_phase = 2;
		g_haptic_start = get_timer(0);
		g_haptic_dur = 35;
	} else if (g_haptic_phase == 2) {
		vibr_hw_set(1);
		g_haptic_phase = 0;
		g_haptic_start = get_timer(0);
		g_haptic_dur = 28;
	} else {
		vibr_hw_set(0);
		g_haptic_active = 0;
	}
}

void nova_haptic_stop(void)
{
	vibr_hw_set(0);
	g_haptic_active = 0;
	g_haptic_phase = 0;
}

void nova_input_init(struct nova_input *in, int touch_ok)
{
	memset(in, 0, sizeof(*in));
	in->touch_ok = touch_ok;
	in->down = 1;
	in->up = mtk_detect_key(MT65XX_MENU_SELECT_KEY);
	in->dn = mtk_detect_key(MT65XX_MENU_OK_KEY);
	in->pwr = mtk_detect_key(MTK_PMIC_PWR_KEY);
}

void nova_input_wait_release(int touch_ok, int max_ms)
{
#ifdef MTK_TPD_SUPPORT
	if (touch_ok) {
		int tx, ty;
		ulong t0 = get_timer(0);

		while (tpd_read(&tx, &ty) == 1 && get_timer(t0) < (ulong)max_ms) {
			nova_haptic_service();
			mdelay(12);
		}
	}
#else
	(void)touch_ok;
	(void)max_ms;
#endif
}

int nova_input_poll(struct nova_input *in, int *x, int *y, int *touching)
{
	int ev = 0;
	int up = mtk_detect_key(MT65XX_MENU_SELECT_KEY);
	int dn = mtk_detect_key(MT65XX_MENU_OK_KEY);
	int pwr = mtk_detect_key(MTK_PMIC_PWR_KEY);

	nova_haptic_service();

	if (up && !in->up)
		ev |= NEV_VOLUP;
	if (dn && !in->dn)
		ev |= NEV_VOLDN;
	if (pwr && !in->pwr)
		ev |= NEV_PWR;
	in->up = up;
	in->dn = dn;
	in->pwr = pwr;

	if (touching)
		*touching = 0;

#ifdef MTK_TPD_SUPPORT
	if (in->touch_ok) {
		int tx = 0, ty = 0;
		int w = video_screen_width();
		int h = video_screen_height();

		if (tpd_read(&tx, &ty) == 1 && w > 0 && h > 0) {
			int px = tx * w / TPD_PANEL_WIDTH;
			int py = ty * h / TPD_PANEL_HEIGHT;

			if (x) *x = px;
			if (y) *y = py;
			if (touching) *touching = 1;
			in->lx = px;
			in->ly = py;
			in->miss = 0;

			if (!in->down) {
				in->down = 1;
				in->sx = px;
				in->sy = py;
				in->swiped = 0;
				ev |= NEV_TAP;
			} else if (!in->swiped) {
				int dx = px - in->sx;
				int dy = py - in->sy;
				int adx = dx < 0 ? -dx : dx;
				int ady = dy < 0 ? -dy : dy;

				if (adx >= SWIPE_THRESHOLD || ady >= SWIPE_THRESHOLD) {
					if (adx > ady)
						ev |= (dx > 0) ? NEV_SWIPE_RIGHT : NEV_SWIPE_LEFT;
					else
						ev |= (dy > 0) ? NEV_SWIPE_DOWN : NEV_SWIPE_UP;
					in->swiped = 1;
					in->sx = px;
					in->sy = py;
				}
			}
		} else if (in->down) {
			if (++in->miss >= RELEASE_FRAMES) {
				in->down = 0;
				in->swiped = 0;
				if (x) *x = in->lx;
				if (y) *y = in->ly;
				ev |= NEV_RELEASE;
			}
		}
	}
#else
	(void)x;
	(void)y;
#endif

	return ev;
}
