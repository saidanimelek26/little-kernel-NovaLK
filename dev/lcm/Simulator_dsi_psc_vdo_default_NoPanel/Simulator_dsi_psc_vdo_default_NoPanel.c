/***********************************************************
** Copyright (C), 2008-2016, OPPO Mobile Comm Corp., Ltd.
** File: Simulator_dsi_psc_vdo_default_NoPanel.c
** Description: source file for virtual panel in LK stage
****************************************************************/

#include "lcm_drv.h"

#include <platform/mt_gpio.h>

static LCM_UTIL_FUNCS lcm_util;

#define MDELAY(n)	(lcm_util.mdelay(n))

#define FRAME_WIDTH		(720)
#define FRAME_HEIGHT		(1520)

#define LCM_PHYSICAL_WIDTH	(68000)
#define LCM_PHYSICAL_HEIGHT	(143000)

#define GPIO_LCM_RST_PIN	45
#define GPIO_LCD_BIAS_ENP_PIN	150
#define GPIO_LCD_BIAS_ENN_PIN	151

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
	params->dsi.LANE_NUM = LCM_FOUR_LANE;
	params->dsi.data_format.color_order = LCM_COLOR_ORDER_RGB;
	params->dsi.data_format.trans_seq = LCM_DSI_TRANS_SEQ_MSB_FIRST;
	params->dsi.data_format.padding = LCM_DSI_PADDING_ON_LSB;
	params->dsi.data_format.format = LCM_DSI_FORMAT_RGB888;
	params->dsi.packet_size = 256;
	params->dsi.PS = LCM_PACKED_PS_24BIT_RGB888;
	params->dsi.vertical_sync_active = 4;
	params->dsi.vertical_backporch = 16;
	params->dsi.vertical_frontporch = 40;
	params->dsi.vertical_frontporch_for_low_power = 540;
	params->dsi.vertical_active_line = FRAME_HEIGHT;
	params->dsi.horizontal_sync_active = 20;
	params->dsi.horizontal_backporch = 80;
	params->dsi.horizontal_frontporch = 80;
	params->dsi.horizontal_active_pixel = FRAME_WIDTH;
	params->dsi.PLL_CLOCK = 255;
	params->dsi.clk_lp_per_line_enable = 0;
	params->dsi.esd_check_enable = 0;
}

static void lcm_init_power(void)
{
	MDELAY(1);
	mt_set_gpio_out(GPIO_LCM_RST_PIN, 0);
	mt_set_gpio_out(174, 0);
	mt_set_gpio_out(GPIO_LCD_BIAS_ENN_PIN, 0);
	MDELAY(3);
	mt_set_gpio_out(GPIO_LCD_BIAS_ENP_PIN, 0);
	MDELAY(3);
}

static void lcm_init(void)
{
}

static void lcm_suspend(void)
{
}

static void lcm_resume(void)
{
}

static unsigned int lcm_compare_id(void)
{
	return 1;
}

static void lcm_setbacklight(unsigned int level)
{
}

static void lcm_setbacklight_cmdq(void *handle, unsigned int level)
{
}

LCM_DRIVER Simulator_dsi_psc_vdo_default_NoPanel_drv = {
	.name = "Simulator_dsi_psc_vdo_default_NoPanel",
	.set_util_funcs = lcm_set_util_funcs,
	.get_params = lcm_get_params,
	.init = lcm_init,
	.suspend = lcm_suspend,
	.resume = lcm_resume,
	.init_power = lcm_init_power,
	.compare_id = lcm_compare_id,
	.set_backlight = lcm_setbacklight,
	.set_backlight_cmdq = lcm_setbacklight_cmdq,
};
