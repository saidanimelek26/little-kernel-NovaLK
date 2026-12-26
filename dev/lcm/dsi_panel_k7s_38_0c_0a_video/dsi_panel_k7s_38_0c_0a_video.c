#ifndef BUILD_LK
#include <linux/string.h>
#else
#include <string.h>
#endif

#ifdef BUILD_LK
#include <platform/mt_gpio.h>
#include <platform/mt_pmic.h>
#include <platform/upmu_common.h>
#include <debug.h>
#endif

#include "lcm_drv.h"

#define LCM_DSI_CMD_MODE	0
#define FRAME_WIDTH		1080
#define FRAME_HEIGHT		2400

#define GPIO_LCM_VDDI_EN	(GPIO8 | 0x80000000)
#define GPIO_LCM_VCI_EN		(GPIO166 | 0x80000000)
#define GPIO_LCM_SUSPEND_PIN	(GPIO178 | 0x80000000)

#define REGFLAG_DELAY		0xFFFC
#define REGFLAG_UDELAY		0xFFFB
#define REGFLAG_END_OF_TABLE	0xFFFD

static LCM_UTIL_FUNCS lcm_util = {0};

#define SET_RESET_PIN(v)	(lcm_util.set_reset_pin((v)))
#define MDELAY(n)		(lcm_util.mdelay(n))
#define UDELAY(n)		(lcm_util.udelay(n))

#define dsi_set_cmdq_V2(cmd, count, ppara, force_update) \
	lcm_util.dsi_set_cmdq_V2(cmd, count, ppara, force_update)
#define dsi_set_cmdq_V3(para_tbl, size, force_update) \
	lcm_util.dsi_set_cmdq_V3(para_tbl, size, force_update)
#define dsi_set_cmdq(pdata, queue_size, force_update) \
	lcm_util.dsi_set_cmdq(pdata, queue_size, force_update)
#define read_reg_v2(cmd, buffer, buffer_size) \
	lcm_util.dsi_dcs_read_lcm_reg_v2(cmd, buffer, buffer_size)

struct LCM_setting_table {
	unsigned int cmd;
	unsigned char count;
	unsigned char para_list[64];
};

static LCM_setting_table_V3 init_setting_v3[] = {
	{REGFLAG_ESCAPE_ID, REGFLAG_DELAY_MS_V3, 100, {}},
	{0x05, 0x11, 0, {}},
	{REGFLAG_ESCAPE_ID, REGFLAG_DELAY_MS_V3, 20, {}},

	{0x39, 0xF1, 4, {0x5A, 0x5A, 0x5A, 0x5A}},
	{0x39, 0xB0, 4, {0x00, 0x2C, 0xE0, 0x01}},
	{0x39, 0xE0, 11, {0x00, 0x03, 0x95, 0x07, 0x85, 0x03, 0x39, 0x05, 0x6D, 0x05, 0x51}},
	{0x39, 0xB0, 4, {0x00, 0x41, 0xE0, 0x01}},
	{0x15, 0xE0, 1, {0x03}},
	{0x39, 0xF1, 4, {0xA5, 0xA5, 0xA5, 0xA5}},

	{0x39, 0xF1, 2, {0x5A, 0x5A}},
	{0x39, 0xB2, 2, {0x01, 0x30}},
	{0x39, 0xF1, 2, {0xA5, 0xA5}},

	{0x39, 0xF1, 4, {0x5A, 0x5A, 0x5A, 0x5A}},
	{0x39, 0xB0, 4, {0x00, 0x08, 0xEA, 0x01}},
	{0x39, 0xEA, 2, {0xF6, 0x89}},
	{0x39, 0xB0, 4, {0x00, 0x0A, 0xEA, 0x01}},
	{0x39, 0xEA, 3, {0x55, 0x01, 0x04}},
	{0x39, 0xB0, 4, {0x00, 0x0D, 0xEA, 0x01}},
	{0x39, 0xEA, 2, {0xFF, 0xFF}},
	{0x39, 0xB0, 4, {0x00, 0x74, 0xE1, 0x01}},
	{0x15, 0xE1, 1, {0x3F}},
	{0x39, 0xB0, 4, {0x00, 0x10, 0xEA, 0x01}},
	{0x15, 0xEA, 1, {0x01}},
	{0x39, 0xB0, 4, {0x00, 0x0B, 0xCE, 0x01}},
	{0x39, 0xCE, 3, {0x11, 0xFC, 0xFC}},
	{0x39, 0xF1, 4, {0xA5, 0xA5, 0xA5, 0xA5}},

	{0x39, 0xF1, 2, {0x5A, 0x5A}},
	{0x15, 0x60, 1, {0x21}},
	{0x15, 0xF7, 1, {0x07}},
	{0x39, 0xF1, 2, {0xA5, 0xA5}},

	{0x39, 0xF1, 4, {0x5A, 0x5A, 0x5A, 0x5A}},
	{0x39, 0xB0, 4, {0x00, 0x32, 0xF6, 0x01}},
	{0x39, 0xF6, 5, {0x24, 0x00, 0x19, 0x00, 0x00}},
	{0x39, 0xF1, 4, {0xA5, 0xA5, 0xA5, 0xA5}},

	{0x39, 0xF1, 2, {0x5A, 0x5A}},
	{0x39, 0xB0, 3, {0x00, 0x09, 0xCD}},
	{0x39, 0xCD, 3, {0x08, 0x48, 0x20}},
	{0x39, 0xF1, 2, {0xA5, 0xA5}},

	{0x15, 0x9D, 1, {0x01}},
	{0x39, 0x9E, 89, {
		0x11, 0x00, 0x00, 0x89, 0x30, 0x80, 0x09, 0x60,
		0x04, 0x38, 0x00, 0x28, 0x02, 0x1C, 0x02, 0x1C,
		0x02, 0x00, 0x02, 0x0E, 0x00, 0x20, 0x03, 0xDD,
		0x00, 0x07, 0x00, 0x0C, 0x02, 0x77, 0x02, 0x8B,
		0x18, 0x00, 0x10, 0xF0, 0x03, 0x0C, 0x20, 0x00,
		0x06, 0x0B, 0x0B, 0x33, 0x0E, 0x1C, 0x2A, 0x38,
		0x46, 0x54, 0x62, 0x69, 0x70, 0x77, 0x79, 0x7B,
		0x7D, 0x7E, 0x01, 0x02, 0x01, 0x00, 0x09, 0x40,
		0x09, 0xBE, 0x19, 0xFC, 0x19, 0xFA, 0x19, 0xF8,
		0x1A, 0x38, 0x1A, 0x78, 0x1A, 0xB6, 0x2A, 0xF6,
		0x2B, 0x34, 0x2B, 0x74, 0x3B, 0x74, 0x6B, 0xF4,
		0x00
	}},

	{0x39, 0xF1, 2, {0x5A, 0x5A}},
	{0x39, 0xB0, 4, {0x00, 0x0D, 0xB2, 0x01}},
	{0x15, 0xB2, 1, {0x20}},
	{0x39, 0xB0, 4, {0x00, 0x0C, 0xB2, 0x01}},
	{0x15, 0xB2, 1, {0x30}},
	{0x39, 0xF1, 2, {0xA5, 0xA5}},
	{0x15, 0x53, 1, {0x30}},
	{0x15, 0xF7, 1, {0x07}},

	{REGFLAG_ESCAPE_ID, REGFLAG_DELAY_MS_V3, 140, {}},
	{0x05, 0x29, 0, {}},
	{REGFLAG_ESCAPE_ID, REGFLAG_DELAY_MS_V3, 10, {}}
};

static struct LCM_setting_table lcm_suspend_setting[] = {
	{0x28, 0, {}},
	{REGFLAG_DELAY, 10, {}},
	{0x10, 0, {}},
	{REGFLAG_DELAY, 150, {}},
	{REGFLAG_END_OF_TABLE, 0, {}}
};

static LCM_setting_table_V3 bl_level[] = {
	{0x39, 0x51, 2, {0x03, 0xFF}}
};

static void push_table(struct LCM_setting_table *table, unsigned int count,
		       unsigned char force_update)
{
	unsigned int i;

	for (i = 0; i < count; i++) {
		unsigned int cmd = table[i].cmd;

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
			dsi_set_cmdq_V2(cmd, table[i].count,
					table[i].para_list, force_update);
			break;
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
	params->physical_width = 67;
	params->physical_height = 149;

	params->dsi.mode = BURST_VDO_MODE;
	params->dsi.switch_mode = CMD_MODE;
	params->dsi.switch_mode_enable = 0;

	params->dsi.LANE_NUM = LCM_FOUR_LANE;
	params->dsi.data_format.color_order = LCM_COLOR_ORDER_RGB;
	params->dsi.data_format.trans_seq = LCM_DSI_TRANS_SEQ_MSB_FIRST;
	params->dsi.data_format.padding = LCM_DSI_PADDING_ON_LSB;
	params->dsi.data_format.format = LCM_DSI_FORMAT_RGB888;

	params->dsi.packet_size = 256;
	params->dsi.PS = LCM_PACKED_PS_24BIT_RGB888;

	params->dsi.vertical_sync_active = 2;
	params->dsi.vertical_backporch = 10;
	params->dsi.vertical_frontporch = 1236;
	params->dsi.vertical_active_line = FRAME_HEIGHT;

	params->dsi.horizontal_sync_active = 80;
	params->dsi.horizontal_backporch = 130;
	params->dsi.horizontal_frontporch = 184;
	params->dsi.horizontal_active_pixel = FRAME_WIDTH;

	params->dsi.PLL_CLOCK = 550;
	params->dsi.data_rate = 1100;
	params->dsi.ssc_disable = 1;

	params->dsi.dsc_enable = 1;
	params->dsi.dsc_params.ver = 17;
	params->dsi.dsc_params.slice_mode = 1;
	params->dsi.dsc_params.rgb_swap = 0;
	params->dsi.dsc_params.dsc_cfg = 34;
	params->dsi.dsc_params.rct_on = 1;
	params->dsi.dsc_params.bit_per_channel = 8;
	params->dsi.dsc_params.dsc_line_buf_depth = 9;
	params->dsi.dsc_params.bp_enable = 1;
	params->dsi.dsc_params.bit_per_pixel = 128;
	params->dsi.dsc_params.pic_height = 2400;
	params->dsi.dsc_params.pic_width = 1080;
	params->dsi.dsc_params.slice_height = 40;
	params->dsi.dsc_params.slice_width = 540;
	params->dsi.dsc_params.chunk_size = 540;
	params->dsi.dsc_params.xmit_delay = 512;
	params->dsi.dsc_params.dec_delay = 526;
	params->dsi.dsc_params.scale_value = 32;
	params->dsi.dsc_params.increment_interval = 989;
	params->dsi.dsc_params.decrement_interval = 7;
	params->dsi.dsc_params.line_bpg_offset = 12;
	params->dsi.dsc_params.nfl_bpg_offset = 631;
	params->dsi.dsc_params.slice_bpg_offset = 651;
	params->dsi.dsc_params.initial_offset = 6144;
	params->dsi.dsc_params.final_offset = 4336;
	params->dsi.dsc_params.flatness_minqp = 3;
	params->dsi.dsc_params.flatness_maxqp = 12;
	params->dsi.dsc_params.rc_model_size = 8192;
	params->dsi.dsc_params.rc_edge_factor = 6;
	params->dsi.dsc_params.rc_quant_incr_limit0 = 11;
	params->dsi.dsc_params.rc_quant_incr_limit1 = 11;
	params->dsi.dsc_params.rc_tgt_offset_hi = 3;
	params->dsi.dsc_params.rc_tgt_offset_lo = 3;

	params->dsi.clk_lp_per_line_enable = 0;
	params->dsi.esd_check_enable = 0;
	params->dsi.customization_esd_check_enable = 0;
	params->dsi.lcm_esd_check_table[0].cmd = 0x00;
	params->dsi.lcm_esd_check_table[0].count = 1;
	params->dsi.lcm_esd_check_table[0].para_list[0] = 0x00;
}

static void lcm_init_power(void)
{
	mt_set_gpio_mode(GPIO_LCM_VDDI_EN, GPIO_MODE_00);
	mt_set_gpio_dir(GPIO_LCM_VDDI_EN, GPIO_DIR_OUT);
	mt_set_gpio_out(GPIO_LCM_VDDI_EN, GPIO_OUT_ONE);

	mt_set_gpio_mode(GPIO_LCM_VCI_EN, GPIO_MODE_00);
	mt_set_gpio_dir(GPIO_LCM_VCI_EN, GPIO_DIR_OUT);
	mt_set_gpio_out(GPIO_LCM_VCI_EN, GPIO_OUT_ONE);
}

static void lcm_suspend_power(void)
{
	mt_set_gpio_mode(GPIO_LCM_SUSPEND_PIN, GPIO_MODE_00);
	mt_set_gpio_dir(GPIO_LCM_SUSPEND_PIN, GPIO_DIR_OUT);
	mt_set_gpio_out(GPIO_LCM_SUSPEND_PIN, GPIO_OUT_ZERO);
}

static void lcm_resume_power(void)
{
	lcm_init_power();
}

static void lcm_init(void)
{
	SET_RESET_PIN(0);
	SET_RESET_PIN(1);
	MDELAY(1);
	SET_RESET_PIN(0);
	MDELAY(10);
	SET_RESET_PIN(1);
	MDELAY(120);

	dsi_set_cmdq_V3(init_setting_v3,
			sizeof(init_setting_v3) / sizeof(LCM_setting_table_V3), 1);
}

static void lcm_suspend(void)
{
	push_table(lcm_suspend_setting,
		   sizeof(lcm_suspend_setting) / sizeof(struct LCM_setting_table), 1);
	SET_RESET_PIN(0);
	MDELAY(10);
}

static void lcm_resume(void)
{
	lcm_init();
}

static unsigned int lcm_compare_id(void)
{
	unsigned int id = 0;
	unsigned int version_id = 0;
	unsigned char buffer[2] = {0};
	unsigned int array[16];

	SET_RESET_PIN(1);
	SET_RESET_PIN(0);
	MDELAY(1);
	SET_RESET_PIN(1);
	MDELAY(20);

	array[0] = 0x00023700;
	dsi_set_cmdq(array, 1, 1);

	read_reg_v2(0xDA, buffer, 2);
	id = buffer[0];
	read_reg_v2(0xDB, buffer, 2);
	version_id = buffer[0];

	dprintf(INFO, "[LK/LCM] dsi_panel_k7s_38_0c_0a_video id=0x%x, version_id=0x%x\n",
		id, version_id);

	if ((id >= 0xA1 && id <= 0xA5) || id <= 0x01 || id == 0xB3)
		return 1;

	return 0;
}

static void lcm_setbacklight(unsigned int level)
{
	unsigned int dbv;

	dbv = (level <= 255) ? (level << 2) : level;
	if (dbv > 0x7FF)
		dbv = 0x7FF;

	bl_level[0].para_list[0] = (unsigned char)((dbv >> 8) & 0x07);
	bl_level[0].para_list[1] = (unsigned char)(dbv & 0xFF);

	dsi_set_cmdq_V3(bl_level, 1, 1);
}

LCM_DRIVER dsi_panel_k7s_38_0c_0a_video_lcm_drv = {
	.name = "dsi_panel_k7s_38_0c_0a_video",
	.set_util_funcs = lcm_set_util_funcs,
	.get_params = lcm_get_params,
	.init = lcm_init,
	.suspend = lcm_suspend,
	.resume = lcm_resume,
	.compare_id = lcm_compare_id,
	.init_power = lcm_init_power,
	.resume_power = lcm_resume_power,
	.suspend_power = lcm_suspend_power,
	.set_backlight = lcm_setbacklight,
};
