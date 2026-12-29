#define LOG_TAG "LCM_DRV"

#ifdef BUILD_LK
#include <platform/upmu_common.h>
#include <platform/upmu_hw.h>
#include <platform/mt_gpio.h>
#include <platform/mt_i2c.h>
#include <platform/mt_pmic.h>
#include <string.h>
#else
#include <linux/string.h>
#include <linux/kernel.h>
#include <linux/module.h>
#include <linux/fs.h>
#include <linux/init.h>
#include <linux/platform_device.h>
#include "disp_dts_gpio.h"
#include <linux/i2c.h>
#endif

#include "lcm_drv.h"

#ifdef BUILD_LK
#define LCM_LOGI(string, args...) dprintf(1, "[LK/"LOG_TAG"]"string, ##args)
#define LCM_LOGD(string, args...) dprintf(0, "[LK/"LOG_TAG"]"string, ##args)
#define LCM_LOGE(string, args...) dprintf(0, "[LK/"LOG_TAG"]"string, ##args)
#else
#define LCM_LOGI(fmt, args...) pr_notice("[KERNEL/"LOG_TAG"]"fmt, ##args)
#define LCM_LOGD(fmt, args...) pr_debug("[KERNEL/"LOG_TAG"]"fmt, ##args)
#define LCM_LOGE(fmt, args...) pr_err("[KERNEL/"LOG_TAG"]"fmt, ##args)
#endif

extern int IMM_GetOneChannelValue(int dwChannel, int data[4], int *rawdata);

#define AUXADC_LCM_VOLTAGE_CHANNEL 2
#define FRAME_WIDTH 720
#define FRAME_HEIGHT 1612

#define REGFLAG_DELAY      0xFFFC
#define REGFLAG_END_OF_TABLE 0xFFFD

#define GPIO_LCM_RST        (0x80000000 | 0xae)
#define GPIO_LCM_RST2       (0x80000000 | 0x2d)
#define GPIO_LCD_BIAS_ENP   (0x80000000 | 0x9a)
#define GPIO_LCD_BIAS_ENN   (0x80000000 | 0x9f)

#define I2C_I2C_LCD_BIAS_CHANNEL 5
#define OCP2130_SLAVE_ADDR 0x3E
#define OCP2131_SLAVE_ADDR 0x3E

static LCM_UTIL_FUNCS lcm_util;

#define MDELAY(n) (lcm_util.mdelay(n))
#define UDELAY(n) (lcm_util.udelay(n))
#define dsi_set_cmdq_V2(cmd, count, ppara, force_update) \
    lcm_util.dsi_set_cmdq_V2(cmd, count, ppara, force_update)

struct LCM_setting_table {
	unsigned int cmd;
	unsigned char count;
	unsigned char para_list[123];
};

static void lcm_set_util_funcs(const LCM_UTIL_FUNCS *util)
{
	memcpy(&lcm_util, util, sizeof(LCM_UTIL_FUNCS));
}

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
		case REGFLAG_END_OF_TABLE:
			break;
		default:
			dsi_set_cmdq_V2(cmd, table[i].count, table[i].para_list,
			                force_update);
			break;
		}
	}
}

static struct mt_i2c_t ocp_i2c;
static int ocp2130_i2c_write_byte(u8 addr, u8 value)
{
	u8 write_data[2];
	u32 ret_code;

	write_data[0] = addr;
	write_data[1] = value;

	ocp_i2c.id = I2C_I2C_LCD_BIAS_CHANNEL;
	ocp_i2c.addr = OCP2130_SLAVE_ADDR;
	ocp_i2c.mode = ST_MODE;
	ocp_i2c.speed = 100;

	ret_code = i2c_write(&ocp_i2c, write_data, 2);
	LCM_LOGI("%s: i2c_write: addr:0x%x, value:0x%x ret_code: %d\n",
	         __func__, addr, value, ret_code);
	return (int)ret_code;
}

static struct LCM_setting_table lcm_initialization_setting[] = {
	{0xFF, 1, {0x20}},
	{0xFB, 1, {0x01}},
	{0x01, 1, {0x55}},
	{0x03, 1, {0x55}},
	{0x05, 1, {0xAB}},
	{0x06, 1, {0xC0}},
	{0x07, 1, {0xC8}},
	{0x08, 1, {0x8C}},
	{0x0D, 1, {0x80}},
	{0x1F, 1, {0x55}},
	{0x88, 1, {0x00}},
	{0x89, 1, {0x69}},
	{0x8B, 1, {0x69}},
	{0x94, 1, {0xC0}},
	{0x95, 1, {0x09}},
	{0x96, 1, {0x09}},
	{0xFF, 1, {0x23}},
	{0xFB, 1, {0x01}},
	{0x11, 1, {0x00}},
	{0x12, 1, {0xB5}},
	{0x15, 1, {0xE7}},
	{0x16, 1, {0x14}},
	{0xFF, 1, {0x24}},
	{0xFB, 1, {0x01}},
	{0x00, 1, {0x00}},
	{0x01, 1, {0x08}},
	{0x02, 1, {0x09}},
	{0x03, 1, {0x00}},
	{0x04, 1, {0x00}},
	{0x05, 1, {0x00}},
	{0x06, 1, {0x00}},
	{0x07, 1, {0x00}},
	{0x08, 1, {0x00}},
	{0x09, 1, {0x22}},
	{0x0A, 1, {0x23}},
	{0x0B, 1, {0x26}},
	{0x0C, 1, {0x13}},
	{0x0D, 1, {0x12}},
	{0x0E, 1, {0x11}},
	{0x0F, 1, {0x10}},
	{0x10, 1, {0x0F}},
	{0x11, 1, {0x0E}},
	{0x12, 1, {0x0D}},
	{0x13, 1, {0x0C}},
	{0x14, 1, {0x05}},
	{0x15, 1, {0x04}},
	{0x16, 1, {0x00}},
	{0x17, 1, {0x08}},
	{0x18, 1, {0x09}},
	{0x19, 1, {0x00}},
	{0x1A, 1, {0x00}},
	{0x1B, 1, {0x00}},
	{0x1C, 1, {0x00}},
	{0x1D, 1, {0x00}},
	{0x1E, 1, {0x00}},
	{0x1F, 1, {0x22}},
	{0x20, 1, {0x23}},
	{0x21, 1, {0x26}},
	{0x22, 1, {0x13}},
	{0x23, 1, {0x12}},
	{0x24, 1, {0x11}},
	{0x25, 1, {0x10}},
	{0x26, 1, {0x0F}},
	{0x27, 1, {0x0E}},
	{0x28, 1, {0x0D}},
	{0x29, 1, {0x0C}},
	{0x2A, 1, {0x05}},
	{0x2B, 1, {0x04}},
	{0x2F, 1, {0x0A}},
	{0x30, 1, {0x06}},
	{0x33, 1, {0x30}},
	{0x34, 1, {0x32}},
	{0x37, 1, {0xAA}},
	{0x39, 1, {0x00}},
	{0x3A, 1, {0xB2}},
	{0x3B, 1, {0xB0}},
	{0x3D, 1, {0x52}},
	{0x3F, 1, {0x32}},
	{0x40, 1, {0x30}},
	{0x43, 1, {0x06}},
	{0x44, 1, {0x0A}},
	{0x47, 1, {0x55}},
	{0x49, 1, {0x00}},
	{0x4A, 1, {0xB2}},
	{0x4B, 1, {0xB0}},
	{0x4C, 1, {0x52}},
	{0x4D, 1, {0x21}},
	{0x4E, 1, {0x43}},
	{0x4F, 1, {0x65}},
	{0x50, 1, {0x87}},
	{0x51, 1, {0x56}},
	{0x52, 1, {0x34}},
	{0x53, 1, {0x12}},
	{0x54, 1, {0x78}},
	{0x55, 2, {0x43, 0x03}},
	{0x56, 1, {0x08}},
	{0x58, 1, {0x21}},
	{0x59, 1, {0x40}},
	{0x5A, 1, {0xB2}},
	{0x5B, 1, {0xB0}},
	{0x5E, 2, {0x00, 0x04}},
	{0x61, 1, {0x4C}},
	{0x63, 1, {0x60}},
	{0x91, 1, {0x00}},
	{0x92, 1, {0xCE}},
	{0x93, 2, {0xC3, 0x00}},
	{0x94, 1, {0x18}},
	{0xAB, 1, {0x55}},
	{0xC5, 1, {0x00}},
	{0xC7, 1, {0x17}},
	{0xC8, 1, {0x14}},
	{0xC9, 1, {0x17}},
	{0xCA, 1, {0x14}},
	{0xDB, 1, {0x05}},
	{0xDC, 1, {0xCA}},
	{0xDF, 1, {0x05}},
	{0xE0, 1, {0xCA}},
	{0xE1, 1, {0x05}},
	{0xE2, 1, {0xCA}},
	{0xEF, 1, {0x05}},
	{0xF0, 1, {0xCA}},
	{0xF7, 1, {0xAA}},
	{0xFF, 1, {0x25}},
	{0xFB, 1, {0x01}},
	{0x13, 1, {0x02}},
	{0x14, 1, {0x72}},
	{0x15, 1, {0x01}},
	{0x16, 1, {0x8A}},
	{0x1E, 1, {0x00}},
	{0x1F, 1, {0xAA}},
	{0x20, 1, {0xB0}},
	{0x25, 1, {0x00}},
	{0x26, 1, {0xAA}},
	{0x27, 1, {0xB0}},
	{0xFF, 1, {0x26}},
	{0xFB, 1, {0x01}},
	{0x00, 1, {0x80}},
	{0x02, 1, {0x0D}},
	{0x04, 1, {0x2F}},
	{0x0A, 1, {0x05}},
	{0x1D, 1, {0x00}},
	{0x1E, 1, {0xCE}},
	{0x1F, 1, {0xCE}},
	{0x24, 1, {0x00}},
	{0x2F, 1, {0x00}},
	{0x39, 1, {0x10}},
	{0x3A, 1, {0xCE}},
	{0x3B, 1, {0x00}},
	{0x40, 1, {0x82}},
	{0x41, 1, {0x82}},
	{0x42, 1, {0x82}},
	{0x4A, 1, {0x82}},
	{0x4D, 1, {0x6B}},
	{0x4E, 1, {0x6F}},
	{0x4F, 1, {0x6B}},
	{0x50, 1, {0x6F}},
	{0x51, 1, {0x6B}},
	{0x52, 1, {0x6F}},
	{0x56, 1, {0x6B}},
	{0x58, 1, {0x6F}},
	{0x5B, 1, {0x6B}},
	{0x5C, 1, {0x6F}},
	{0xFF, 1, {0x27}},
	{0xFB, 1, {0x01}},
	{0x58, 1, {0xAC}},
	{0x59, 2, {0x00, 0x12}},
	{0x5A, 2, {0x00, 0xC2}},
	{0x5D, 2, {0x00, 0x01}},
	{0x5E, 2, {0x00, 0xAF}},
	{0x5F, 1, {0x02}},
	{0x60, 2, {0x06, 0x78}},
	{0xC0, 1, {0x08}},
	{0xE2, 1, {0x39}},
	{0xE3, 1, {0x01}},
	{0xE4, 1, {0x00}},
	{0xE5, 1, {0x9D}},
	{0xE6, 1, {0x00}},
	{0xEF, 1, {0x00}},
	{0xF0, 1, {0x77}},
	{0xF1, 1, {0x00}},
	{0xF2, 1, {0x00}},
	{0xF3, 1, {0x40}},
	{0xF4, 1, {0x00}},
	{0xF5, 1, {0x77}},
	{0xFF, 1, {0x2A}},
	{0xFB, 1, {0x01}},
	{0x14, 1, {0x7E}},
	{0x15, 1, {0x7E}},
	{0x16, 1, {0x7E}},
	{0x23, 1, {0x08}},
	{0x27, 1, {0x00}},
	{0x28, 1, {0xC3}},
	{0x2B, 1, {0x00}},
	{0x2D, 1, {0xC3}},
	{0x32, 1, {0x01}},
	{0x33, 1, {0x2A}},
	{0x36, 1, {0x01}},
	{0x37, 1, {0x2A}},
	{0x99, 1, {0x95}},
	{0x9A, 1, {0x0B}},
	{0xA2, 1, {0x3F}},
	{0xA3, 1, {0xF0}},
	{0xA4, 1, {0x03}},
	{0xAC, 1, {0x00}},
	{0xAD, 1, {0x78}},
	{0xAE, 1, {0xB4}},
	{0xAF, 1, {0x43}},
	{0xB0, 1, {0x90}},
	{0xB1, 1, {0x93}},
	{0xB3, 1, {0x66}},
	{0xC4, 1, {0x80}},
	{0xC5, 1, {0x12}},
	{0xC6, 1, {0x01}},
	{0xC7, 1, {0x29}},
	{0xC8, 1, {0x10}},
	{0xC9, 1, {0x01}},
	{0xCA, 1, {0x16}},
	{0xCB, 1, {0x26}},
	{0xCC, 1, {0x78}},
	{0xFF, 1, {0x24}},
	{0xFB, 1, {0x01}},
	{0x2F, 1, {0x09}},
	{0x30, 1, {0x05}},
	{0x43, 1, {0x05}},
	{0x44, 1, {0x09}},
	{0x55, 1, {0x41}},
	{0x59, 1, {0x20}},
	{0x5A, 1, {0x1E}},
	{0xFF, 1, {0x20}},
	{0xFB, 1, {0x01}},
	{0x05, 1, {0xAB}},
	{0x07, 1, {0xA0}},
	{0x08, 1, {0x78}},
	{0xFF, 1, {0x27}},
	{0xFB, 1, {0x01}},
	{0x78, 1, {0x85}},
	{0x79, 1, {0x04}},
	{0x7A, 1, {0x04}},
	{0x7C, 1, {0xB2}},
	{0x7D, 1, {0xB0}},
	{0x83, 1, {0x0A}},
	{0x84, 1, {0x06}},
	{0x87, 1, {0x30}},
	{0x88, 1, {0x32}},
	{0x8B, 1, {0x32}},
	{0x8C, 1, {0x30}},
	{0x8F, 1, {0x06}},
	{0x90, 1, {0x0A}},
	{0x93, 1, {0xA5}},
	{0x94, 1, {0x5A}},
	{0x96, 1, {0x09}},
	{0x97, 1, {0x00}},
	{0xA9, 1, {0x28}},
	{0xAA, 1, {0x14}},
	{0xAD, 1, {0x35}},
	{0xB4, 1, {0x90}},
	{0xC4, 1, {0xB2}},
	{0xC5, 1, {0xB0}},
	{0xC8, 1, {0xB2}},
	{0xC9, 1, {0xB0}},
	{0xFF, 1, {0x24}},
	{0xFB, 1, {0x01}},
	{0x5E, 1, {0x00}},
	{0xC5, 1, {0x02}},
	{0xC7, 1, {0x17}},
	{0xC8, 1, {0x14}},
	{0xC9, 1, {0x17}},
	{0xCA, 1, {0x14}},
	{0xFF, 1, {0x10}},
	{0xFB, 1, {0x01}},
	{0x3B, 2, {0x03, 0x18}},
	{0xBA, 1, {0x02}},
	{0x11, 0, {0}},
	{REGFLAG_DELAY, 120, {0}},
	{0x29, 0, {0}},
	{REGFLAG_DELAY, 20, {0}},
};

static struct LCM_setting_table lcm_deep_sleep_mode_in_setting[] = {
	{0x28, 0, {0}},
	{REGFLAG_DELAY, 20, {0}},
	{0x10, 0, {0}},
	{REGFLAG_DELAY, 100, {0}},
};

static void lcm_get_params(LCM_PARAMS *params)
{
	memset(params, 0, sizeof(LCM_PARAMS));

	params->type = LCM_TYPE_DSI;
	params->lcm_if = LCM_INTERFACE_DSI0;
	params->lcm_cmd_if = LCM_INTERFACE_DSI0;
	params->width = FRAME_WIDTH;
	params->height = FRAME_HEIGHT;
	params->physical_width = 67;
	params->physical_height = 152;

	params->dsi.mode = BURST_VDO_MODE;
	params->dsi.LANE_NUM = LCM_THREE_LANE;
	params->dsi.data_format.color_order = LCM_COLOR_ORDER_RGB;
	params->dsi.data_format.trans_seq = LCM_DSI_TRANS_SEQ_MSB_FIRST;
	params->dsi.data_format.padding = LCM_DSI_PADDING_ON_LSB;
	params->dsi.data_format.format = LCM_DSI_FORMAT_RGB888;

	params->dsi.PS = LCM_PACKED_PS_24BIT_RGB888;
	params->dsi.vertical_sync_active = 2;
	params->dsi.vertical_backporch = 197;
	params->dsi.vertical_frontporch = 20;
	params->dsi.vertical_active_line = FRAME_HEIGHT;
	params->dsi.horizontal_sync_active = 20;
	params->dsi.horizontal_backporch = 100;
	params->dsi.horizontal_frontporch = 85;
	params->dsi.horizontal_active_pixel = FRAME_WIDTH;

	params->dsi.PLL_CLOCK = 432;
	params->dsi.ssc_disable = 1;
	params->dsi.ssc_range = 4;
	params->dsi.HS_TRAIL = 15;
	params->dsi.clk_lp_per_line_enable = 0;

	params->dsi.customization_esd_check_enable = 0;
	params->dsi.esd_check_enable = 0;
	params->dsi.lcm_esd_check_table[0].cmd = 0x0A;
	params->dsi.lcm_esd_check_table[0].count = 1;
	params->dsi.lcm_esd_check_table[0].para_list[0] = 0x9C;

}

static void lcm_init_power(void)
{
	mt_set_gpio_mode(GPIO_LCD_BIAS_ENP, GPIO_MODE_00);
	mt_set_gpio_dir(GPIO_LCD_BIAS_ENP, GPIO_DIR_OUT);
	mt_set_gpio_out(GPIO_LCD_BIAS_ENP, GPIO_OUT_ONE);
	MDELAY(5);

	mt_set_gpio_mode(GPIO_LCD_BIAS_ENN, GPIO_MODE_00);
	mt_set_gpio_dir(GPIO_LCD_BIAS_ENN, GPIO_DIR_OUT);
	mt_set_gpio_out(GPIO_LCD_BIAS_ENN, GPIO_OUT_ONE);

	ocp2130_i2c_write_byte(0x00, 0x14);
	MDELAY(1);
	ocp2130_i2c_write_byte(0x01, 0x14);
	MDELAY(10);
}

static void lcm_init(void)
{
	mt_set_gpio_mode(GPIO_LCM_RST, GPIO_MODE_00);
	mt_set_gpio_dir(GPIO_LCM_RST, GPIO_DIR_OUT);
	mt_set_gpio_out(GPIO_LCM_RST, GPIO_OUT_ONE);
	MDELAY(2);
	mt_set_gpio_out(GPIO_LCM_RST, GPIO_OUT_ZERO);
	MDELAY(2);
	mt_set_gpio_out(GPIO_LCM_RST, GPIO_OUT_ONE);
	MDELAY(5);

	mt_set_gpio_out(GPIO_LCM_RST2, GPIO_OUT_ONE);
	MDELAY(5);
	mt_set_gpio_out(GPIO_LCM_RST2, GPIO_OUT_ZERO);
	MDELAY(5);
	mt_set_gpio_out(GPIO_LCM_RST2, GPIO_OUT_ONE);
	MDELAY(25);

	push_table(lcm_initialization_setting,
	           sizeof(lcm_initialization_setting) / sizeof(struct LCM_setting_table), 1);
}

static void lcm_suspend(void)
{
	push_table(lcm_deep_sleep_mode_in_setting,
	           sizeof(lcm_deep_sleep_mode_in_setting) / sizeof(struct LCM_setting_table), 1);
}

static void lcm_resume(void)
{
}

static unsigned int lcm_compare_id(void)
{
	int data[4] = {0, 0, 0, 0};
	int rawdata = 0;
	int lcm_vol = 0;
	int res;

	res = IMM_GetOneChannelValue(AUXADC_LCM_VOLTAGE_CHANNEL, data, &rawdata);
	if (res < 0) {
		LCM_LOGI("(%s) nt36528_hdp_dsi_vdo_cpt_mdt_x665e get lcm chip id vol fail\n", __func__);
		return 0;
	}

	lcm_vol = data[0] * 1000 + data[1] * 10;
	LCM_LOGI("(%s) nt36528_hdp_dsi_vdo_cpt_mdt_x665e lcm chip id adc raw data:%d, lcm_vol:%d\n",
	         __func__, rawdata, lcm_vol);

	return (lcm_vol < 100) ? 1 : 0;
}

LCM_DRIVER nt36528_hdp_dsi_vdo_cpt_mdt_x665e_lcm_drv = {
	.name = "nt36528_hdp_dsi_vdo_cpt_mdt_x665e",
	.set_util_funcs = lcm_set_util_funcs,
	.get_params = lcm_get_params,
	.init = lcm_init,
	.suspend = lcm_suspend,
	.resume = lcm_resume,
	.init_power = lcm_init_power,
	.compare_id = lcm_compare_id,
};
