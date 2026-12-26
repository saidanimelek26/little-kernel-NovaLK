#include <string.h>
#include "lcm_drv.h"

#define FRAME_WIDTH  (1080)
#define FRAME_HEIGHT (2400)

static LCM_UTIL_FUNCS lcm_util;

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
	params->dsi.mode = SYNC_PULSE_VDO_MODE;
	params->dsi.LANE_NUM = LCM_FOUR_LANE;
	params->dsi.data_format.color_order = LCM_COLOR_ORDER_RGB;
	params->dsi.data_format.trans_seq = LCM_DSI_TRANS_SEQ_MSB_FIRST;
	params->dsi.data_format.padding = LCM_DSI_PADDING_ON_LSB;
	params->dsi.data_format.format = LCM_DSI_FORMAT_RGB888;
	params->dsi.packet_size = 256;
	params->dsi.PS = LCM_PACKED_PS_24BIT_RGB888;
	params->dsi.PLL_CLOCK = 500;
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

static void lcm_setbacklight_cmdq(void *handle, unsigned int level)
{
	(void)handle;
	(void)level;
}

LCM_DRIVER fleur_placeholder_dsi_vdo_lcm_drv = {
	.name = "fleur_placeholder_dsi_vdo",
	.set_util_funcs = lcm_set_util_funcs,
	.get_params = lcm_get_params,
	.init = lcm_init,
	.suspend = lcm_suspend,
	.resume = lcm_resume,
	.compare_id = lcm_compare_id,
	.set_backlight_cmdq = lcm_setbacklight_cmdq,
};
