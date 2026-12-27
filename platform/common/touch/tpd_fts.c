#include <string.h>
#include <printf.h>
#include <platform/mt_typedefs.h>
#include <platform/mt_gpio.h>
#include <platform/mt_i2c.h>
#include <platform/timer.h>
#include <platform/mt_gpt.h>
#include <dev/tpd.h>
#include <target/cust_tpd.h>
#include "tpd_fts.h"

#define FTS_REG_TOUCH_DATA	0x01
#define FTS_REG_CHIP_ID		0xA3
#define FTS_REG_CHIP_ID2	0x9F
#define FTS_REG_INT_MODE	0xA4
#define FTS_TOUCH_DOWN		0
#define FTS_TOUCH_UP		1
#define FTS_TOUCH_CONTACT	2
#define FTS_MAX_ID		10
#define FTS_STALE_MS		120
#define FTS_STALE_FORCE_MS	400

extern struct tpd_diag g_tpd_diag;

static struct mt_i2c_t fts_i2c;
static int fts_ready;
static u8 fts_last_event = 0xFF;
static int fts_last_x;
static int fts_last_y;
static int fts_release_hold;
static int fts_pending_tap;
static int fts_pend_x;
static int fts_pend_y;
static u8 fts_prev[7];
static int fts_prev_valid;
static int fts_stale;
static ulong fts_stale_t0;

static void fts_frame_reset(void)
{
	fts_prev_valid = 0;
	fts_stale = 0;
}

static int fts_i2c_write_reg(u8 reg, u8 val)
{
	u8 tmp[2];
	u32 ret;

	tmp[0] = reg;
	tmp[1] = val;
	ret = i2c_write(&fts_i2c, tmp, 2);
	return (ret == I2C_OK) ? 0 : -1;
}

static int fts_i2c_read_regs(u8 reg, u8 *buf, u32 len)
{
	u8 tmp[8];
	u32 ret;

	if (len == 0 || len > sizeof(tmp))
		return -1;

	tmp[0] = reg;
	ret = i2c_write_read(&fts_i2c, tmp, 1, len);
	if (ret != I2C_OK)
		return -1;

	memcpy(buf, tmp, len);
	return 0;
}

static void fts_hw_init(void)
{
#ifdef TPD_SCL_GPIO
	mt_set_gpio_mode(TPD_SCL_GPIO | 0x80000000, TPD_I2C_GPIO_MODE);
	mt_set_gpio_mode(TPD_SDA_GPIO | 0x80000000, TPD_I2C_GPIO_MODE);
#endif

#ifdef TPD_INT_GPIO
	mt_set_gpio_mode(TPD_INT_GPIO | 0x80000000, GPIO_MODE_00);
	mt_set_gpio_dir(TPD_INT_GPIO | 0x80000000, GPIO_DIR_IN);
	mt_set_gpio_pull_enable(TPD_INT_GPIO | 0x80000000, GPIO_PULL_ENABLE);
	mt_set_gpio_pull_select(TPD_INT_GPIO | 0x80000000, GPIO_PULL_UP);
#endif

#if TPD_RST_GPIO_DEFAULT >= 0
	mt_set_gpio_mode(TPD_RST_GPIO_DEFAULT | 0x80000000, GPIO_MODE_00);
	mt_set_gpio_dir(TPD_RST_GPIO_DEFAULT | 0x80000000, GPIO_DIR_OUT);
	mt_set_gpio_out(TPD_RST_GPIO_DEFAULT | 0x80000000, GPIO_OUT_ZERO);
	mdelay(5);
#endif

#ifdef TPD_AVDD_GPIO
	mt_set_gpio_mode(TPD_AVDD_GPIO | 0x80000000, GPIO_MODE_00);
	mt_set_gpio_dir(TPD_AVDD_GPIO | 0x80000000, GPIO_DIR_OUT);
	mt_set_gpio_out(TPD_AVDD_GPIO | 0x80000000, GPIO_OUT_ONE);
	mdelay(20);
#endif

#if TPD_RST_GPIO_DEFAULT >= 0
	mt_set_gpio_out(TPD_RST_GPIO_DEFAULT | 0x80000000, GPIO_OUT_ONE);
	mdelay(200);
#endif
}

int fts_tpd_probe(u32 *product_id)
{
	u8 id_h = 0, id_l = 0;
	u8 dummy[8];
	int retry;

	memset(&g_tpd_diag, 0, sizeof(g_tpd_diag));
	g_tpd_diag.last_cnt = 0xff;
	g_tpd_diag.attempts = 1;
	g_tpd_diag.stage = TPD_STAGE_PADS;
	fts_last_event = 0xFF;
	fts_last_x = 0;
	fts_last_y = 0;
	fts_release_hold = 0;
	fts_pending_tap = 0;
	fts_frame_reset();

	fts_hw_init();

	g_tpd_diag.stage = TPD_STAGE_LINK;
	memset(&fts_i2c, 0, sizeof(fts_i2c));
	fts_i2c.id = TPD_I2C_BUS_DEFAULT;
	fts_i2c.addr = TPD_I2C_ADDR_DEFAULT;
	fts_i2c.mode = FS_MODE;
	fts_i2c.speed = 400;
	fts_i2c.st_rs = I2C_TRANS_REPEATED_START;

	for (retry = 0; retry < 5; retry++) {
		if (fts_i2c_read_regs(FTS_REG_CHIP_ID, &id_h, 1) == 0 &&
		    fts_i2c_read_regs(FTS_REG_CHIP_ID2, &id_l, 1) == 0 &&
		    id_h != 0x00 && id_h != 0xFF) {
			fts_i2c_write_reg(FTS_REG_INT_MODE, 0x00);
			fts_i2c_read_regs(FTS_REG_TOUCH_DATA, dummy, sizeof(dummy));
			g_tpd_diag.id_raw[0] = id_h;
			g_tpd_diag.id_raw[1] = id_l;
			g_tpd_diag.id = ((u32)id_h << 8) | id_l;
			g_tpd_diag.link_ok = 1;
			g_tpd_diag.stage = TPD_STAGE_READY;
			g_tpd_diag.err = TPD_ERR_NONE;
			fts_ready = 1;
			if (product_id)
				*product_id = g_tpd_diag.id;
			return 0;
		}
		if (retry == 1) {
			fts_i2c.mode = ST_MODE;
			fts_i2c.speed = 100;
		} else if (retry == 2) {
			fts_i2c.st_rs = I2C_TRANS_STOP;
		}
		mdelay(20);
	}

	g_tpd_diag.err = TPD_ERR_NO_CHIP;
	return -1;
}

int fts_tpd_read_event(int *x, int *y)
{
	u8 buf[8];
	u8 point_num, event, point_id;
	int px, py, dx, dy;
	int int_high = 1;
	ulong frozen;

	if (!fts_ready)
		return -1;

	if (fts_release_hold > 0) {
		fts_release_hold--;
		return 0;
	}

	if (fts_pending_tap) {
		fts_pending_tap = 0;
		fts_last_event = FTS_TOUCH_DOWN;
		fts_last_x = fts_pend_x;
		fts_last_y = fts_pend_y;
		g_tpd_diag.raw_x = fts_pend_x;
		g_tpd_diag.raw_y = fts_pend_y;
		g_tpd_diag.touch_frames++;
		*x = fts_pend_x;
		*y = fts_pend_y;
		return 1;
	}

#ifdef TPD_INT_GPIO
	g_tpd_diag.int_level = mt_get_gpio_in(TPD_INT_GPIO | 0x80000000);
	int_high = g_tpd_diag.int_level ? 1 : 0;
#endif

	if (fts_i2c_read_regs(FTS_REG_TOUCH_DATA, buf, sizeof(buf)) < 0) {
		g_tpd_diag.xfer_errors++;
		if (fts_last_event != 0xFF)
			fts_release_hold = 1;
		fts_last_event = 0xFF;
		fts_frame_reset();
		return 0;
	}

	g_tpd_diag.frames++;
	point_num = buf[1] & 0x0F;
	g_tpd_diag.last_cnt = point_num;

	if (point_num == 0 || point_num > TPD_MAX_POINTS) {
		g_tpd_diag.idle_frames++;
		if (fts_last_event != 0xFF)
			fts_release_hold = 1;
		fts_last_event = 0xFF;
		fts_frame_reset();
		return 0;
	}

	event = buf[2] >> 6;
	point_id = buf[4] >> 4;
	if (point_id >= FTS_MAX_ID ||
	    (event != FTS_TOUCH_DOWN && event != FTS_TOUCH_CONTACT)) {
		g_tpd_diag.idle_frames++;
		if (fts_last_event != 0xFF)
			fts_release_hold = 1;
		fts_last_event = 0xFF;
		fts_frame_reset();
		return 0;
	}

	if (fts_prev_valid && memcmp(fts_prev, &buf[1], sizeof(fts_prev)) == 0) {
		frozen = get_timer(fts_stale_t0);
		if (fts_stale || (int_high && frozen >= FTS_STALE_MS) ||
		    frozen >= FTS_STALE_FORCE_MS) {
			fts_stale = 1;
			fts_last_event = 0xFF;
			g_tpd_diag.idle_frames++;
			return 0;
		}
	} else {
		memcpy(fts_prev, &buf[1], sizeof(fts_prev));
		fts_prev_valid = 1;
		fts_stale_t0 = get_timer(0);
		if (fts_stale) {
			fts_stale = 0;
			fts_last_event = 0xFF;
		}
	}

	px = ((buf[2] & 0x0F) << 8) | buf[3];
	py = ((buf[4] & 0x0F) << 8) | buf[5];

	dx = px - fts_last_x;
	if (dx < 0)
		dx = -dx;
	dy = py - fts_last_y;
	if (dy < 0)
		dy = -dy;

	if (event == FTS_TOUCH_DOWN &&
	    (fts_last_event == FTS_TOUCH_CONTACT ||
	     (fts_last_event == FTS_TOUCH_DOWN && (dx > 40 || dy > 40)))) {
		fts_pend_x = px;
		fts_pend_y = py;
		fts_pending_tap = 1;
		fts_release_hold = 1;
		fts_last_event = 0xFF;
		return 0;
	}

	fts_last_event = event;
	fts_last_x = px;
	fts_last_y = py;
	g_tpd_diag.raw_x = px;
	g_tpd_diag.raw_y = py;
	g_tpd_diag.touch_frames++;

	*x = px;
	*y = py;
	return 1;
}
