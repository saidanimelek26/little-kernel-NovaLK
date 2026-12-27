/***********************************************************
** Copyright (C), 2008-2016, OPPO Mobile Comm Corp., Ltd.
** File: nt36525b_txd_psc_hdp_dsi_vdo_lcm.c
** Description: source file for lcm nt36525b + txd in LK stage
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

static struct LCM_setting_table lcm_suspend_setting[] = {
	{0x28, 0, {} },
	{REGFLAG_DELAY, 20, {} },
	{0x10, 0, {} },
	{REGFLAG_DELAY, 120, {} },
};

static struct LCM_setting_table init_setting_vdo[] = {
	{0xFF, 1, {0x20} },
	{0xFB, 1, {0x01} },
	{0xB0, 16, {0x00,0x16,0x00,0x26,0x00,0x40,0x00,0x57,0x00,0x6B,0x00,0x7E,0x00,0x8E,0x00,0x9E} },
	{0xB1, 16, {0x00,0xAC,0x00,0xDE,0x01,0x03,0x01,0x3F,0x01,0x6B,0x01,0xB0,0x01,0xE8,0x01,0xEA} },
	{0xB2, 16, {0x02,0x1F,0x02,0x5C,0x02,0x86,0x02,0xBC,0x02,0xE8,0x03,0x15,0x03,0x28,0x03,0x39} },
	{0xB3, 12, {0x03,0x4C,0x03,0x64,0x03,0x76,0x03,0xA2,0x03,0xC8,0x03,0xE0} },
	{0xB4, 16, {0x00,0x16,0x00,0x26,0x00,0x40,0x00,0x57,0x00,0x6B,0x00,0x7E,0x00,0x8E,0x00,0x9E} },
	{0xB5, 16, {0x00,0xAC,0x00,0xDE,0x01,0x03,0x01,0x3F,0x01,0x6B,0x01,0xB0,0x01,0xE8,0x01,0xEA} },
	{0xB6, 16, {0x02,0x1F,0x02,0x5C,0x02,0x86,0x02,0xBC,0x02,0xE8,0x03,0x15,0x03,0x28,0x03,0x39} },
	{0xB7, 12, {0x03,0x4C,0x03,0x64,0x03,0x76,0x03,0xA2,0x03,0xC8,0x03,0xE0} },
	{0xB8, 16, {0x00,0x16,0x00,0x26,0x00,0x40,0x00,0x57,0x00,0x6B,0x00,0x7E,0x00,0x8E,0x00,0x9E} },
	{0xB9, 16, {0x00,0xAC,0x00,0xDE,0x01,0x03,0x01,0x3F,0x01,0x6B,0x01,0xB0,0x01,0xE8,0x01,0xEA} },
	{0xBA, 16, {0x02,0x1F,0x02,0x5C,0x02,0x86,0x02,0xBC,0x02,0xE8,0x03,0x15,0x03,0x28,0x03,0x39} },
	{0xBB, 12, {0x03,0x4C,0x03,0x64,0x03,0x76,0x03,0xA2,0x03,0xC8,0x03,0xE0} },
	{0xFF, 1, {0x21} },
	{0xFB, 1, {0x01} },
	{0xB0, 16, {0x00,0x0E,0x00,0x1E,0x00,0x38,0x00,0x4F,0x00,0x63,0x00,0x76,0x00,0x86,0x00,0x96} },
	{0xB1, 16, {0x00,0xA4,0x00,0xD6,0x00,0xFB,0x01,0x37,0x01,0x63,0x01,0xA8,0x01,0xE0,0x01,0xE2} },
	{0xB2, 16, {0x02,0x17,0x02,0x54,0x02,0x7E,0x02,0xB4,0x02,0xE0,0x03,0x0D,0x03,0x20,0x03,0x31} },
	{0xB3, 12, {0x03,0x44,0x03,0x5C,0x03,0x6E,0x03,0x9A,0x03,0xC0,0x03,0xD8} },
	{0xB4, 16, {0x00,0x0E,0x00,0x1E,0x00,0x38,0x00,0x4F,0x00,0x63,0x00,0x76,0x00,0x86,0x00,0x96} },
	{0xB5, 16, {0x00,0xA4,0x00,0xD6,0x00,0xFB,0x01,0x37,0x01,0x63,0x01,0xA8,0x01,0xE0,0x01,0xE2} },
	{0xB6, 16, {0x02,0x17,0x02,0x54,0x02,0x7E,0x02,0xB4,0x02,0xE0,0x03,0x0D,0x03,0x20,0x03,0x31} },
	{0xB7, 12, {0x03,0x44,0x03,0x5C,0x03,0x6E,0x03,0x9A,0x03,0xC0,0x03,0xD8} },
	{0xB8, 16, {0x00,0x0E,0x00,0x1E,0x00,0x38,0x00,0x4F,0x00,0x63,0x00,0x76,0x00,0x86,0x00,0x96} },
	{0xB9, 16, {0x00,0xA4,0x00,0xD6,0x00,0xFB,0x01,0x37,0x01,0x63,0x01,0xA8,0x01,0xE0,0x01,0xE2} },
	{0xBA, 16, {0x02,0x17,0x02,0x54,0x02,0x7E,0x02,0xB4,0x02,0xE0,0x03,0x0D,0x03,0x20,0x03,0x31} },
	{0xBB, 12, {0x03,0x44,0x03,0x5C,0x03,0x6E,0x03,0x9A,0x03,0xC0,0x03,0xD8} },
	{0xFF, 1, {0x23} },
	{REGFLAG_DELAY, 1, {} },
	{0xFB, 1, {0x01} },
	{0x00, 1, {0x68} },
	{0x07, 1, {0x00} },
	{0x08, 1, {0x01} },
	{0x10, 1, {0x20} },
	{0x11, 1, {0x00} },
	{0x12, 1, {0xB4} },
	{0x15, 1, {0xE9} },
	{0x16, 1, {0x0B} },
	{0x29, 1, {0x10} },
	{0x2A, 1, {0x20} },
	{0x2B, 1, {0x30} },
	{0x30, 1, {0xFA} },
	{0x31, 1, {0xF7} },
	{0x32, 1, {0xF4} },
	{0x33, 1, {0xF1} },
	{0x34, 1, {0xEE} },
	{0x35, 1, {0xEB} },
	{0x36, 1, {0xEA} },
	{0x37, 1, {0xE9} },
	{0x38, 1, {0xE3} },
	{0x39, 1, {0xE0} },
	{0x3A, 1, {0xDB} },
	{0x3B, 1, {0xD7} },
	{0x3D, 1, {0xD5} },
	{0x3F, 1, {0xD2} },
	{0x40, 1, {0xCF} },
	{0x41, 1, {0xCC} },
	{0x45, 1, {0xE0} },
	{0x46, 1, {0xD9} },
	{0x47, 1, {0xD2} },
	{0x48, 1, {0xCB} },
	{0x49, 1, {0xC4} },
	{0x4A, 1, {0xBD} },
	{0x4B, 1, {0xB6} },
	{0x4C, 1, {0xB6} },
	{0x4D, 1, {0xB0} },
	{0x4E, 1, {0xAC} },
	{0x4F, 1, {0xAA} },
	{0x50, 1, {0xA7} },
	{0x51, 1, {0xA4} },
	{0x52, 1, {0xA1} },
	{0x53, 1, {0x9E} },
	{0x54, 1, {0x9B} },
	{0x58, 1, {0xD4} },
	{0x59, 1, {0xCD} },
	{0x5A, 1, {0xC5} },
	{0x5B, 1, {0xBD} },
	{0x5C, 1, {0xB5} },
	{0x5D, 1, {0xAD} },
	{0x5E, 1, {0xAC} },
	{0x5F, 1, {0xAB} },
	{0x60, 1, {0x9F} },
	{0x61, 1, {0x99} },
	{0x62, 1, {0x93} },
	{0x63, 1, {0x8D} },
	{0x64, 1, {0x85} },
	{0x65, 1, {0x7E} },
	{0x66, 1, {0x77} },
	{0x67, 1, {0x70} },
	{0x04, 1, {0x06} },
	{0x05, 1, {0x36} },
	{0x06, 1, {0x02} },
	{0x29, 1, {0x00} },
	{0x2A, 1, {0x00} },
	{0x2B, 1, {0x00} },
	{0xFF, 1, {0x10} },
	{0xFB, 1, {0x01} },
	{0xBA, 1, {0x02} },
	{0x68, 2, {0x04,0x01} },
	{0x53, 1, {0x24} },
	{0x55, 1, {0x01} },
	{0x35, 1, {0x00} },
	{0x29, 1, {0x00} },
	{REGFLAG_DELAY, 10, {} },
	{0x11, 1, {0x00} },
	{REGFLAG_DELAY, 100, {} },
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
	params->dsi.vertical_backporch = 254;
	params->dsi.vertical_frontporch = 10;
	params->dsi.vertical_active_line = FRAME_HEIGHT;
	params->dsi.horizontal_sync_active = 4;
	params->dsi.horizontal_backporch = 44;
	params->dsi.horizontal_frontporch = 8;
	params->dsi.horizontal_active_pixel = FRAME_WIDTH;
	params->dsi.ssc_disable = 1;
	params->dsi.CLK_HS_PRPR = 7;
	params->dsi.data_rate = 733;
	params->dsi.esd_check_enable = 1;
	params->dsi.customization_esd_check_enable = 1;
	params->dsi.lcm_esd_check_table[0].cmd = 0x0A;
	params->dsi.lcm_esd_check_table[0].count = 1;
	params->dsi.lcm_esd_check_table[0].para_list[0] = 0x9C;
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
	gate_ic_write_byte(0x00, 0x14);
	gate_ic_write_byte(0x01, 0x14);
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
	dprintf(0, "[LK/LCM]lcm_init nt36525b txd\n");
	MDELAY(5);
	mt_set_gpio_out(GPIO_LCM_RST_PIN, 0);
	MDELAY(10);
	mt_set_gpio_out(GPIO_LCM_RST_PIN, 1);
	MDELAY(15);
	push_table(NULL, init_setting_vdo,
		sizeof(init_setting_vdo) / sizeof(struct LCM_setting_table), 1);
	dprintf(0, "[LK/LCM]nt36525b txd----lcm mode = vdo mode ----\n");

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
	MDELAY(10);
	array[0] = 0x00023700;
	dsi_set_cmdq(array, 1, 1);
	read_reg_v2(0xDA, buffer, 1);
	id = buffer[0];
	dprintf(0, "[LK/LCM]%s,nt36525b_txd_id=0x%x\n", __func__, id);
	return (id == 0x65) ? 1 : 0;
}


static void lcm_setbacklight_cmdq(void *handle, unsigned int level)
{
	unsigned int bl;
	if (level <= 255)
		bl = level * 2047 / 255;
	else if (level <= 2047)
		bl = level;
	else
		bl = 2047;
	bl_level[0].para_list[0] = 0x07 & (bl >> 8);
	bl_level[0].para_list[1] = 0xFF & bl;
	push_table(handle, bl_level, sizeof(bl_level) / sizeof(struct LCM_setting_table), 1);

}

static void lcm_setbacklight(unsigned int level)
{
	lcm_setbacklight_cmdq(NULL, level);
}

LCM_DRIVER nt36525b_txd_psc_hdp_dsi_vdo_lcm_drv = {
	.name = "nt36525b_txd_psc_hdp_dsi_vdo_lcm",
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
