/***********************************************************
** Copyright (C), 2008-2016, OPPO Mobile Comm Corp., Ltd.
** File: hx83102d_truly_psc_hdp_dsi_vdo_lcm.c
** Description: source file for lcm hx83102d + truly in LK stage
****************************************************************/

#include "lcm_drv.h"

#include <platform/mt_gpio.h>
#include <platform/mt_i2c.h>

#define LOG_TAG "LCM"

static LCM_UTIL_FUNCS lcm_util;

#define SET_RESET_PIN(v)	(lcm_util.set_reset_pin((v)))
#define MDELAY(n)		(lcm_util.mdelay(n))
#define UDELAY(n)		(lcm_util.udelay(n))

#define dsi_set_cmdq_V22(cmdq, cmd, count, ppara, force_update) \
	lcm_util.dsi_set_cmdq_V22(cmdq, cmd, count, ppara, force_update)
#define dsi_set_cmdq(pdata, queue_size, force_update) \
		lcm_util.dsi_set_cmdq(pdata, queue_size, force_update)
#define write_regs(addr, pdata, byte_nums) \
		lcm_util.dsi_write_regs(addr, pdata, byte_nums)
#define read_reg(cmd) \
	  lcm_util.dsi_dcs_read_lcm_reg(cmd)
#define read_reg_v2(cmd, buffer, buffer_size) \
		lcm_util.dsi_dcs_read_lcm_reg_v2(cmd, buffer, buffer_size)

#define LCM_DSI_CMD_MODE	0
#define FRAME_WIDTH		(720)
#define FRAME_HEIGHT		(1600)

#define LCM_PHYSICAL_WIDTH	(67930)
#define LCM_PHYSICAL_HEIGHT	(150960)

#define REGFLAG_DELAY		0xFFFC
#define REGFLAG_UDELAY		0xFFFB
#define REGFLAG_END_OF_TABLE	0xFFFD
#define REGFLAG_RESET_LOW	0xFFFE
#define REGFLAG_RESET_HIGH	0xFFFF

#define GPIO_LCM_RST_PIN	45
#define GPIO_LCD_BIAS_ENP_PIN	150
#define GPIO_LCD_BIAS_ENN_PIN	151

#ifndef TRUE
#define TRUE 1
#endif

#ifndef FALSE
#define FALSE 0
#endif

struct LCM_setting_table {
	unsigned int cmd;
	unsigned char count;
	unsigned char para_list[64];
};

unsigned char himax_bc_reg;

static struct LCM_setting_table lcm_suspend_setting[] = {
	{0x28, 0, {} },
	{REGFLAG_DELAY, 20, {} },
	{0x10, 0, {} },
	{REGFLAG_DELAY, 120, {} },
};

static struct LCM_setting_table init_setting_vdo[] = {
	{0xB9, 3, {0x83,0x10,0x2D} },
	{0xBD, 1, {0x01} },
	{0xB1, 1, {0x00} },
	{0xBD, 1, {0x00} },
	{0xB1, 11, {0x22,0x00,0x2B,0x2B,0x31,0x42,0x4D,0x2F,0x08,0x08,0x08} },
	{0xB2, 15, {0x00,0x00,0x06,0x40,0x00,0x10,0xBE,0x37,0x33,0x02,0x00,0x00,0xF4,0x92,0xD7} },
	{0xB4, 14, {0x5A,0x55,0x5A,0x55,0x5A,0x55,0x5A,0x55,0x01,0xFF,0x01,0x20,0x00,0xFF} },
	{0xCC, 1, {0x02} },
	{0xD3, 48, {0x00,0x00,0x00,0x00,0x00,0x18,0x00,0x6F,0x00,0x66,0x58,0x03,0x03,0x00,0x00,0x32,0x10,0x03,0x00,0x03,0x32,0x16,0x51,0x06,0x51,0x32,0x10,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x03,0x18,0x5A,0x55,0x03,0x18,0x5A,0x55} },
	{0xD5, 44, {0x18,0x18,0x18,0x18,0x25,0x24,0x25,0x24,0x2E,0x2D,0x2E,0x2D,0x18,0x18,0x18,0x18,0x09,0x08,0x18,0x18,0x01,0x00,0x0B,0x0A,0x03,0x02,0x0D,0x0C,0x05,0x04,0x0F,0x0E,0x07,0x06,0x21,0x20,0x21,0x20,0x18,0x18,0x18,0x18,0x18,0x18} },
	{0xD6, 44, {0x18,0x18,0x18,0x18,0x20,0x21,0x20,0x21,0x18,0x18,0x18,0x18,0x2D,0x2E,0x2D,0x2E,0x06,0x07,0x18,0x18,0x0E,0x0F,0x04,0x05,0x0C,0x0D,0x02,0x03,0x0A,0x0B,0x00,0x01,0x08,0x09,0x24,0x25,0x24,0x25,0x18,0x18,0x18,0x18,0x18,0x18} },
	{0xD8, 36, {0xAA,0xAA,0xAA,0xAA,0xAA,0xA0,0xAA,0xAA,0xAA,0xAA,0xAA,0xA0,0xAA,0xAA,0x20,0x00,0x2A,0xA0,0xAA,0xAA,0x20,0x00,0x2A,0xA0,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00} },
	{0xBD, 1, {0x01} },
	{0xD8, 36, {0xAA,0xAA,0xAA,0xAA,0xAA,0xA0,0xAA,0xAA,0xAA,0xAA,0xAA,0xA0,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00} },
	{0xBD, 1, {0x02} },
	{0xD8, 12, {0xFF,0xFF,0xFF,0xFF,0xFF,0xF0,0xFF,0xFF,0xFF,0xFF,0xFF,0xF0} },
	{0xBD, 1, {0x03} },
	{0xD8, 24, {0xAA,0xAA,0xAA,0xAA,0xAA,0xA0,0xAA,0xAA,0xAA,0xAA,0xAA,0xA0,0xFF,0xFF,0xEF,0xFF,0xFE,0xA0,0xFF,0xFF,0xEF,0xFF,0xFE,0xA0} },
	{0xBD, 1, {0x00} },
	{0xE7, 4, {0xFF,0x14,0x00,0x00} },
	{0xBD, 1, {0x01} },
	{0xE7, 1, {0x01} },
	{0xBD, 1, {0x00} },
	{0xD1, 2, {0x20,0x01} },
	{0xBA, 19, {0x71,0x23,0xA8,0x8B,0xB2,0xC0,0xC0,0x01,0x10,0x00,0x00,0x00,0x0D,0x3D,0x82,0x77,0x04,0x01,0x04} },
	{0xBD, 1, {0x01} },
	{0xCB, 1, {0x01} },
	{0xBD, 1, {0x00} },
	{0xCB, 5, {0x00,0x53,0x00,0x02,0x57} },
	{0xBF, 7, {0xFC,0x00,0x04,0x9E,0xF6,0x00,0x5D} },
	{0xBD, 1, {0x02} },
	{0xB4, 8, {0x42,0x00,0x33,0x00,0x33,0x88,0xB3,0x00} },
	{0xB1, 3, {0x7F,0x03,0xF5} },
	{0xBD, 1, {0x00} },
	{0xC7, 5, {0x00,0xC2,0x00,0x10,0x42} },
	{0x51, 2, {0x00,0x00} },
	{0x55, 1, {0x00} },
	{REGFLAG_DELAY, 5, {} },
	{0x53, 1, {0x24} },
	{0x35, 1, {0x00} },
	{0xC9, 4, {0x04,0x08,0x54,0x01} },
	{0x55, 1, {0x00} },
	{0xE9, 1, {0xD0} },
	{0xE4, 9, {0x0F,0x1E,0x50,0x50,0x00,0x00,0x05,0x01,0x14} },
	{0xE9, 1, {0x3F} },
	{0x11, 0, {} },
	{REGFLAG_DELAY, 120, {} },
	{0xBD, 1, {0x01} },
	{0xB1, 1, {0x01} },
	{0xBD, 1, {0x00} },
	{0x29, 0, {} },
	{REGFLAG_DELAY, 20, {} },
};

static struct LCM_setting_table setting_catch_freq[] = {
	{0xE9, 1, {0xCE} },
	{0xBB, 1, {0x10} },
	{0xE9, 1, {0x3F} },
	{0xBC, 1, {0x04} },
	{0xE9, 1, {0xCD} },
	{0xCB, 1, {0x09} },
	{0xE9, 1, {0x3F} },
	{0xBD, 1, {0x02} },
	{0xE9, 1, {0xCA} },
	{0xCB, 1, {0x0E} },
	{0xE9, 1, {0x3F} },
	{0xBD, 1, {0x00} },
};

static struct LCM_setting_table bl_level[] = {
	{0x51, 2, {0x0F,0xFF} },
	{REGFLAG_END_OF_TABLE, 0x00, {} }
};

static void push_table(void *cmdq, struct LCM_setting_table *table,
	unsigned int count, unsigned char force_update)
{
	unsigned int i;
	unsigned int cmd;

	for (i = 0; i < count; i++) {
		cmd = table[i].cmd;

		switch (cmd) {
		case REGFLAG_DELAY:
			MDELAY(table[i].count);
			break;
		case REGFLAG_UDELAY:
			UDELAY(table[i].count);
			break;
		case REGFLAG_END_OF_TABLE:
			break;
		default:
			dsi_set_cmdq_V22(cmdq, cmd, table[i].count, table[i].para_list, force_update);
		}
	}
}

static void lcm_set_util_funcs(const LCM_UTIL_FUNCS *util)
{
	memcpy(&lcm_util, util, sizeof(LCM_UTIL_FUNCS));
}

static void lcm_get_params(LCM_PARAMS *params)
{
	memset(params, 0, sizeof(LCM_PARAMS));
	params->type = LCM_TYPE_DSI;
	params->width = FRAME_WIDTH;
	params->height = FRAME_HEIGHT;
	params->physical_width = LCM_PHYSICAL_WIDTH/1000;
	params->physical_height = LCM_PHYSICAL_HEIGHT/1000;
	params->dsi.mode = SYNC_PULSE_VDO_MODE;
	params->dsi.switch_mode = CMD_MODE;
	params->dsi.switch_mode_enable = 0;
	params->dsi.LANE_NUM = LCM_THREE_LANE;
	params->dsi.data_format.color_order = LCM_COLOR_ORDER_RGB;
	params->dsi.data_format.trans_seq = LCM_DSI_TRANS_SEQ_MSB_FIRST;
	params->dsi.data_format.padding = LCM_DSI_PADDING_ON_LSB;
	params->dsi.data_format.format = LCM_DSI_FORMAT_RGB888;
	params->dsi.packet_size = 256;
	params->dsi.PS = LCM_PACKED_PS_24BIT_RGB888;
	params->dsi.vertical_sync_active = 2;
	params->dsi.vertical_backporch = 14;
	params->dsi.vertical_frontporch = 220;
	params->dsi.vertical_active_line = FRAME_HEIGHT;
	params->dsi.horizontal_sync_active = 16;
	params->dsi.horizontal_backporch = 30;
	params->dsi.horizontal_frontporch = 18;
	params->dsi.horizontal_active_pixel = FRAME_WIDTH;
	params->dsi.ssc_disable = 1;
	params->dsi.CLK_HS_PRPR = 7;
	params->dsi.data_rate = 733;
	params->dsi.esd_check_enable = 1;
	params->dsi.customization_esd_check_enable = 1;
	params->dsi.lcm_esd_check_table[0].cmd = 0x0A;
	params->dsi.lcm_esd_check_table[0].count = 1;
	params->dsi.lcm_esd_check_table[0].para_list[0] = 0x9D;
#ifdef MTK_ROUND_CORNER_SUPPORT
	params->round_corner_params.round_corner_en = 1;
	params->round_corner_params.full_content = 1;
	params->round_corner_params.w = FRAME_WIDTH;
	params->round_corner_params.h = 75;
	params->round_corner_params.w_bot = FRAME_WIDTH;
	params->round_corner_params.h_bot = 75;
#endif
}

static int gate_ic_read_byte(unsigned char addr, unsigned char *data)
{
	struct mt_i2c_t i2c;
	unsigned char buf[1];

	buf[0] = addr;
	i2c.id = 3;
	i2c.addr = 0x3E;
	i2c.mode = ST_MODE;
	i2c.speed = 100;

	if (i2c_write_read(&i2c, buf, 1, 1) != I2C_OK)
		return -1;

	*data = buf[0];
	return I2C_OK;
}

static int gate_ic_write_byte(unsigned char addr, unsigned char value)
{
	struct mt_i2c_t i2c;
	unsigned char buf[2];

	buf[0] = addr;
	buf[1] = value;
	i2c.id = 3;
	i2c.addr = 0x3E;
	i2c.mode = ST_MODE;
	i2c.speed = 100;

	return i2c_write(&i2c, buf, 2);
}

static void lcm_init_power(void)
{
	unsigned char reg03 = 0;

	MDELAY(1);
	mt_set_gpio_out(GPIO_LCD_BIAS_ENP_PIN, 1);
	MDELAY(3);
	mt_set_gpio_out(GPIO_LCD_BIAS_ENN_PIN, 1);

	if (gate_ic_read_byte(0x03, &reg03) == I2C_OK) {
		dprintf(0, "[LK/LCM]lcm gate driver IC read 03 = %d\n", reg03);
		if (reg03 == 0x03 || reg03 == 0x33)
			lcm_gate_ic_type = reg03;
	}
	gate_ic_write_byte(0x00, 0x0F);
	gate_ic_write_byte(0x01, 0x0F);
	MDELAY(6);
}

static void lcm_suspend_power(void)
{
	mt_set_gpio_out(GPIO_LCD_BIAS_ENP_PIN, 0);
	MDELAY(1);
	mt_set_gpio_out(GPIO_LCD_BIAS_ENN_PIN, 0);
}


static void lcm_resume_power(void)
{
}

static void lcm_init(void)
{
	dprintf(0, "[LK/LCM]lcm_init hix83102d trulyt\n");
	MDELAY(5);
	mt_set_gpio_out(GPIO_LCM_RST_PIN, 0);
	MDELAY(10);
	mt_set_gpio_out(GPIO_LCM_RST_PIN, 1);
	MDELAY(50);
	push_table(NULL, init_setting_vdo,
		sizeof(init_setting_vdo) / sizeof(struct LCM_setting_table), 1);
	if (himax_bc_reg == 0x07) {
		dprintf(0, "[LK/LCM]hix83102d truly--bc is 0x07 need Catch up frequency ----\n");
		push_table(NULL, setting_catch_freq,
			sizeof(setting_catch_freq) / sizeof(struct LCM_setting_table), 1);
	} else if (himax_bc_reg == 0x04) {
		dprintf(0, "[LK/LCM]hix83102d truly--bc is 0x04 no need Catch up frequency ----\n");
	}
	dprintf(0, "[LK/LCM]hix83102d truly----lcm mode = vdo mode ----\n");

}

static void lcm_suspend(void)
{
	dprintf(0, "[LK/LCM]lcm_suspend\n");
	push_table(NULL, lcm_suspend_setting,
		sizeof(lcm_suspend_setting) / sizeof(struct LCM_setting_table), 1);
	MDELAY(10);
}

static void lcm_resume(void)
{
	lcm_init();
}

static unsigned int lcm_compare_id(void)
{
	unsigned char buffer[1];
	unsigned int array[1];
	unsigned int id;

	MDELAY(10);
	mt_set_gpio_out(GPIO_LCM_RST_PIN, 1);
	MDELAY(10);
	mt_set_gpio_out(GPIO_LCM_RST_PIN, 0);
	MDELAY(10);
	mt_set_gpio_out(GPIO_LCM_RST_PIN, 1);
	MDELAY(50);
	array[0] = 0x00023700;
	dsi_set_cmdq(array, 1, 1);
	read_reg_v2(0xDA, buffer, 1);
	id = buffer[0];
	dprintf(0, "[LK/LCM]%s,Hx83102d_truly_id=0x%x\n", __func__, id);
	{
		static struct LCM_setting_table unlock_cmd[] = {
			{0xB9, 3, {0x83, 0x10, 0x2D} },
		};

		push_table(NULL, unlock_cmd,
			sizeof(unlock_cmd) / sizeof(struct LCM_setting_table), 1);
	}
	array[0] = 0x00023700;
	dsi_set_cmdq(array, 1, 1);
	read_reg_v2(0xBC, buffer, 1);
	himax_bc_reg = buffer[0];
	dprintf(0, "[LK/LCM]%s,Hix83102d_truly_bc_reg =0x%x\n", __func__, himax_bc_reg);
	return (id == 0x51) ? 1 : 0;
}


static void lcm_setbacklight_cmdq(void *handle, unsigned int level)
{
	unsigned int bl;
	if (level <= 255)
		bl = level * 4095 / 255;
	else if (level <= 4095)
		bl = level * 4095 / 2047;
	else
		bl = 4095;
	bl_level[0].para_list[0] = 0x0F & (bl >> 8);
	bl_level[0].para_list[1] = 0xFF & bl;
	push_table(handle, bl_level, sizeof(bl_level) / sizeof(struct LCM_setting_table), 1);

}

static void lcm_setbacklight(unsigned int level)
{
	lcm_setbacklight_cmdq(NULL, level);
}

LCM_DRIVER hx83102d_truly_psc_hdp_dsi_vdo_lcm_drv = {
	.name = "hx83102d_truly_psc_hdp_dsi_vdo_lcm",
	.set_util_funcs = lcm_set_util_funcs,
	.get_params = lcm_get_params,
	.init = lcm_init,
	.suspend = lcm_suspend,
	.resume = lcm_resume,
	.init_power = lcm_init_power,
	.suspend_power = lcm_suspend_power,
	.resume_power = lcm_resume_power,
	.compare_id = lcm_compare_id,
	.set_backlight = lcm_setbacklight,
	.set_backlight_cmdq = lcm_setbacklight_cmdq,
};
