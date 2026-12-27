/***********************************************************
** Copyright (C), 2008-2016, OPPO Mobile Comm Corp., Ltd.
** File: ilt9882n_ls_psc_hdp_dsi_vdo_lcm.c
** Description: source file for lcm ili9882n + ls in LK stage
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
	{0xFF, 3, {0x98,0x82,0x01} },
	{0x00, 1, {0x44} },
	{0x01, 1, {0x13} },
	{0x02, 1, {0x10} },
	{0x03, 1, {0x20} },
	{0x04, 1, {0xCA} },
	{0x05, 1, {0x13} },
	{0x06, 1, {0x10} },
	{0x07, 1, {0x20} },
	{0x08, 1, {0x82} },
	{0x09, 1, {0x09} },
	{0x0A, 1, {0xB3} },
	{0x0B, 1, {0x00} },
	{0x0C, 1, {0x17} },
	{0x0D, 1, {0x17} },
	{0x0E, 1, {0x04} },
	{0x0F, 1, {0x04} },
	{0x10, 1, {0x0A} },
	{0x11, 1, {0x0A} },
	{0x12, 1, {0x09} },
	{0x1E, 1, {0x0A} },
	{0x1F, 1, {0x0A} },
	{0x16, 1, {0x82} },
	{0x17, 1, {0x09} },
	{0x18, 1, {0x33} },
	{0x19, 1, {0x00} },
	{0x1A, 1, {0x17} },
	{0x1B, 1, {0x17} },
	{0x1C, 1, {0x04} },
	{0x1D, 1, {0x04} },
	{0x20, 1, {0x09} },
	{0x24, 1, {0x02} },
	{0x25, 1, {0x0B} },
	{0x26, 1, {0x10} },
	{0x27, 1, {0x20} },
	{0x2C, 1, {0x34} },
	{0x31, 1, {0x07} },
	{0x32, 1, {0x2A} },
	{0x33, 1, {0x2A} },
	{0x34, 1, {0x0D} },
	{0x35, 1, {0x28} },
	{0x36, 1, {0x29} },
	{0x37, 1, {0x11} },
	{0x38, 1, {0x13} },
	{0x39, 1, {0x15} },
	{0x3A, 1, {0x17} },
	{0x3B, 1, {0x19} },
	{0x3C, 1, {0x1B} },
	{0x3D, 1, {0x09} },
	{0x3E, 1, {0x07} },
	{0x3F, 1, {0x07} },
	{0x40, 1, {0x07} },
	{0x41, 1, {0x07} },
	{0x42, 1, {0x07} },
	{0x43, 1, {0x07} },
	{0x44, 1, {0x07} },
	{0x45, 1, {0x07} },
	{0x46, 1, {0x07} },
	{0x47, 1, {0x07} },
	{0x48, 1, {0x2A} },
	{0x49, 1, {0x2A} },
	{0x4A, 1, {0x0C} },
	{0x4B, 1, {0x28} },
	{0x4C, 1, {0x29} },
	{0x4D, 1, {0x10} },
	{0x4E, 1, {0x12} },
	{0x4F, 1, {0x14} },
	{0x50, 1, {0x16} },
	{0x51, 1, {0x18} },
	{0x52, 1, {0x1A} },
	{0x53, 1, {0x08} },
	{0x54, 1, {0x07} },
	{0x55, 1, {0x07} },
	{0x56, 1, {0x07} },
	{0x57, 1, {0x07} },
	{0x58, 1, {0x07} },
	{0x59, 1, {0x07} },
	{0x5A, 1, {0x07} },
	{0x5B, 1, {0x07} },
	{0x5C, 1, {0x07} },
	{0x61, 1, {0x07} },
	{0x62, 1, {0x2A} },
	{0x63, 1, {0x2A} },
	{0x64, 1, {0x0D} },
	{0x65, 1, {0x28} },
	{0x66, 1, {0x29} },
	{0x67, 1, {0x11} },
	{0x68, 1, {0x13} },
	{0x69, 1, {0x15} },
	{0x6A, 1, {0x17} },
	{0x6B, 1, {0x19} },
	{0x6C, 1, {0x1B} },
	{0x6D, 1, {0x09} },
	{0x6E, 1, {0x07} },
	{0x6F, 1, {0x07} },
	{0x70, 1, {0x07} },
	{0x71, 1, {0x07} },
	{0x72, 1, {0x07} },
	{0x73, 1, {0x07} },
	{0x74, 1, {0x07} },
	{0x75, 1, {0x07} },
	{0x76, 1, {0x07} },
	{0x77, 1, {0x07} },
	{0x78, 1, {0x2A} },
	{0x79, 1, {0x2A} },
	{0x7A, 1, {0x0C} },
	{0x7B, 1, {0x28} },
	{0x7C, 1, {0x29} },
	{0x7D, 1, {0x10} },
	{0x7E, 1, {0x12} },
	{0x7F, 1, {0x14} },
	{0x80, 1, {0x16} },
	{0x81, 1, {0x18} },
	{0x82, 1, {0x1A} },
	{0x83, 1, {0x08} },
	{0x84, 1, {0x07} },
	{0x85, 1, {0x07} },
	{0x86, 1, {0x07} },
	{0x87, 1, {0x07} },
	{0x88, 1, {0x07} },
	{0x89, 1, {0x07} },
	{0x8A, 1, {0x07} },
	{0x8B, 1, {0x07} },
	{0x8C, 1, {0x07} },
	{0xA0, 1, {0x01} },
	{0xA2, 1, {0x00} },
	{0xA3, 1, {0x00} },
	{0xA4, 1, {0x00} },
	{0xA5, 1, {0x00} },
	{0xA6, 1, {0x00} },
	{0xA7, 1, {0x00} },
	{0xA8, 1, {0x00} },
	{0xA9, 1, {0x04} },
	{0xAA, 1, {0x04} },
	{0xAB, 1, {0x00} },
	{0xAC, 1, {0x00} },
	{0xAD, 1, {0x04} },
	{0xAE, 1, {0x04} },
	{0xB0, 1, {0x33} },
	{0xB1, 1, {0x33} },
	{0xB2, 1, {0x00} },
	{0xB9, 1, {0x40} },
	{0xC3, 1, {0xFF} },
	{0xCA, 1, {0x44} },
	{0xD0, 1, {0x01} },
	{0xD1, 1, {0x00} },
	{0xDC, 1, {0x37} },
	{0xDD, 1, {0x42} },
	{0xE2, 1, {0x00} },
	{0xE6, 1, {0x23} },
	{0xE7, 1, {0x54} },
	{0xED, 1, {0x00} },
	{0xFF, 3, {0x98,0x82,0x02} },
	{0xF1, 1, {0x1C} },
	{0x4B, 1, {0x5A} },
	{0x50, 1, {0xCA} },
	{0x51, 1, {0x00} },
	{0x06, 1, {0x8F} },
	{0x0B, 1, {0xA0} },
	{0x0C, 1, {0x00} },
	{0x0D, 1, {0x12} },
	{0x0E, 1, {0xE4} },
	{0x4E, 1, {0x11} },
	{0xFF, 3, {0x98,0x82,0x05} },
	{0x03, 1, {0x01} },
	{0x04, 1, {0x13} },
	{0x63, 1, {0x9C} },
	{0x64, 1, {0x9C} },
	{0x68, 1, {0x8F} },
	{0x69, 1, {0x95} },
	{0x6A, 1, {0xCB} },
	{0x6B, 1, {0xBD} },
	{0x46, 1, {0x00} },
	{0x85, 1, {0x37} },
	{0xFF, 3, {0x98,0x82,0x06} },
	{0xD9, 1, {0x10} },
	{0xC0, 1, {0x40} },
	{0xC1, 1, {0x16} },
	{0x06, 1, {0xA4} },
	{0xFF, 3, {0x98,0x82,0x03} },
	{0x83, 1, {0x30} },
	{0x84, 1, {0x00} },
	{0xFF, 3, {0x98,0x82,0x08} },
	{0xE0, 27, {0x00,0x24,0x51,0x75,0xA7,0x50,0xD3,0xF8,0x23,0x46,0x95,0x7F,0xAF,0xDA,0x04,0xAA,0x31,0x67,0x8A,0xB7,0xFE,0xDE,0x12,0x52,0x88,0x03,0xEC} },
	{0xE1, 27, {0x00,0x24,0x51,0x75,0xA7,0x50,0xD3,0xF8,0x23,0x46,0x95,0x7F,0xAF,0xDA,0x04,0xAA,0x31,0x67,0x8A,0xB7,0xFE,0xDE,0x12,0x52,0x88,0x03,0xEC} },
	{0xFF, 3, {0x98,0x82,0x0B} },
	{0x9A, 1, {0x44} },
	{0x9B, 1, {0x82} },
	{0x9C, 1, {0x03} },
	{0x9D, 1, {0x03} },
	{0x9E, 1, {0x71} },
	{0x9F, 1, {0x71} },
	{0xAB, 1, {0xE0} },
	{0xFF, 3, {0x98,0x82,0x0E} },
	{0x11, 1, {0x10} },
	{0x13, 1, {0x10} },
	{0x00, 1, {0xA0} },
	{0xFF, 3, {0x98,0x82,0x03} },
	{0x85, 1, {0x40} },
	{0x86, 1, {0x10} },
	{0x87, 1, {0x10} },
	{0xAF, 1, {0x18} },
	{0x88, 1, {0xCC} },
	{0x89, 1, {0xE5} },
	{0x8A, 1, {0xED} },
	{0x8B, 1, {0xE5} },
	{0x8C, 1, {0x9B} },
	{0x8D, 1, {0xBA} },
	{0x8E, 1, {0x99} },
	{0x8F, 1, {0xA7} },
	{0x90, 1, {0xB2} },
	{0x91, 1, {0xC5} },
	{0x92, 1, {0xD5} },
	{0x93, 1, {0xE6} },
	{0x94, 1, {0xF6} },
	{0x95, 1, {0xF6} },
	{0x96, 1, {0x70} },
	{0x97, 1, {0xAD} },
	{0x98, 1, {0x93} },
	{0x99, 1, {0xA0} },
	{0x9A, 1, {0xA3} },
	{0x9B, 1, {0xBD} },
	{0x9C, 1, {0xCD} },
	{0x9D, 1, {0xDD} },
	{0x9E, 1, {0xEE} },
	{0x9F, 1, {0xEE} },
	{0xFF, 3, {0x98,0x82,0x00} },
	{0x68, 2, {0x04,0x00} },
	{0x51, 2, {0x00,0x00} },
	{0x55, 1, {0x01} },
	{0x53, 1, {0x24} },
	{0x5E, 2, {0x00,0x50} },
	{0x35, 1, {0x00} },
	{0x11, 1, {0x00} },
	{REGFLAG_DELAY, 120, {} },
	{0x29, 1, {0x00} },
	{REGFLAG_DELAY, 20, {} },
};

static struct LCM_setting_table bl_level[] = {
	{0x51, 2, {0x00,0xFF} },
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
	params->dsi.vertical_backporch = 16;
	params->dsi.vertical_frontporch = 240;
	params->dsi.vertical_active_line = FRAME_HEIGHT;
	params->dsi.horizontal_sync_active = 8;
	params->dsi.horizontal_backporch = 26;
	params->dsi.horizontal_frontporch = 24;
	params->dsi.horizontal_active_pixel = FRAME_WIDTH;
	params->dsi.ssc_disable = 1;
	params->dsi.CLK_HS_PRPR = 7;
	params->dsi.data_rate = 733;
	params->dsi.esd_check_enable = 0;
	params->dsi.customization_esd_check_enable = 0;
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
	dprintf(0, "[LK/LCM]lcm_init ili9882n ls\n");
	MDELAY(5);
	mt_set_gpio_out(GPIO_LCM_RST_PIN, 0);
	MDELAY(10);
	mt_set_gpio_out(GPIO_LCM_RST_PIN, 1);
	MDELAY(15);
	push_table(NULL, init_setting_vdo,
		sizeof(init_setting_vdo) / sizeof(struct LCM_setting_table), 1);
	dprintf(0, "[LK/LCM]ili9882n ls----lcm mode = vdo mode ----\n");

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
	{
		static struct LCM_setting_table unlock_cmd[] = {
			{0xFF, 3, {0x98, 0x81, 0x00} },
		};

		push_table(NULL, unlock_cmd,
			sizeof(unlock_cmd) / sizeof(struct LCM_setting_table), 1);
	}
	array[0] = 0x00023700;
	dsi_set_cmdq(array, 1, 1);
	read_reg_v2(0xDA, buffer, 1);
	id = buffer[0];
	dprintf(0, "[LK/LCM]%s,ili9882n_ls_id=0x%x\n", __func__, id);
	return (id == 0x73) ? 1 : 0;
}


static void lcm_setbacklight_cmdq(void *handle, unsigned int level)
{
	unsigned int bl;
	unsigned int klevel;

	if (level <= 255)
		klevel = level * 2047 / 255;
	else if (level <= 2047)
		klevel = level;
	else
		klevel = 2047;
	bl_level[0].para_list[0] = 0x0F & (klevel >> 7);
	bl_level[0].para_list[1] = 0xFF & (klevel << 1);
	push_table(handle, bl_level, sizeof(bl_level) / sizeof(struct LCM_setting_table), 1);

}

static void lcm_setbacklight(unsigned int level)
{
	lcm_setbacklight_cmdq(NULL, level);
}

LCM_DRIVER ilt9882n_ls_psc_hdp_dsi_vdo_lcm_drv = {
	.name = "ilt9882n_ls_psc_hdp_dsi_vdo_lcm",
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
