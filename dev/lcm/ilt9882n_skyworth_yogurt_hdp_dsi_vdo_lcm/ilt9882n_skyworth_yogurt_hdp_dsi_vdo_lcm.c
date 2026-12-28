#define PARA_SIZE 259
#define LOG_TAG "LCM"

#include "lcm_drv.h"

#define LCM_LOGI(string, args...)  dprintf(ALWAYS, "[LK/"LOG_TAG"]"string, ##args)

static LCM_UTIL_FUNCS lcm_util;

#define MDELAY(n)       (lcm_util.mdelay(n))
#define UDELAY(n)       (lcm_util.udelay(n))
#define dsi_set_cmdq(pdata, queue_size, force_update) \
        lcm_util.dsi_set_cmdq(pdata, queue_size, force_update)
#define dsi_set_cmdq_V2(cmd, count, ppara, force_update) \
        lcm_util.dsi_set_cmdq_V2(cmd, count, ppara, force_update)
#define read_reg_v2(cmd, buffer, buffer_size) \
        lcm_util.dsi_dcs_read_lcm_reg_v2(cmd, buffer, buffer_size)

#define FRAME_WIDTH   (720)
#define FRAME_HEIGHT  (1600)

#define GPIO_LCM_RST_PIN   (GPIO45 | 0x80000000)
#define GPIO_LCD_VSP_PIN   (GPIO150 | 0x80000000)
#define GPIO_LCD_VSN_PIN   (GPIO151 | 0x80000000)
#define GPIO_LCM_RST2_PIN  (GPIO174 | 0x80000000)

#define REGFLAG_DELAY       0xFFFC
#define REGFLAG_UDELAY      0xFFFB
#define REGFLAG_END_OF_TABLE    0xFFFD
#define REGFLAG_RESET_LOW   0xFFFE
#define REGFLAG_RESET_HIGH  0xFFFF

struct LCM_setting_table {
    unsigned int cmd;
    unsigned char count;
    unsigned char para_list[PARA_SIZE];
};

extern unsigned char lcd_gate_ic_id;

static void lcm_gpio_out(unsigned int pin, unsigned int val)
{
    mt_set_gpio_mode(pin, GPIO_MODE_GPIO);
    mt_set_gpio_dir(pin, GPIO_DIR_OUT);
    mt_set_gpio_out(pin, val ? GPIO_OUT_ONE : GPIO_OUT_ZERO);
}

static int bias_i2c_write(unsigned char reg, unsigned char val)
{
    mt_i2c i2c;
    unsigned char buf[2];
    int ret;

    i2c.id = 3;
    i2c.addr = 0x3E;
    i2c.mode = ST_MODE;
    i2c.speed = 100;
    buf[0] = reg;
    buf[1] = val;
    ret = i2c_write(&i2c, buf, 2);
    if (ret < 0)
        LCM_LOGI("bias i2c write reg 0x%02x val 0x%02x fail\n", reg, val);
    return ret;
}

static int bias_i2c_read(unsigned char reg, unsigned char *val)
{
    mt_i2c i2c;
    unsigned char buf[1];
    int ret;

    i2c.id = 3;
    i2c.addr = 0x3E;
    i2c.mode = ST_MODE;
    i2c.speed = 100;
    buf[0] = reg;
    ret = i2c_write(&i2c, buf, 1);
    if (ret < 0)
        return ret;
    ret = i2c_read(&i2c, buf, 1);
    if (ret < 0)
        return ret;
    *val = buf[0];
    return 0;
}

static void push_table(struct LCM_setting_table *table, unsigned int count, unsigned char force_update)
{
    unsigned int i, cmd;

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
            dsi_set_cmdq_V2(cmd, table[i].count, table[i].para_list, force_update);
            break;
        }
    }
}

static void lcm_set_util_funcs(const LCM_UTIL_FUNCS *util)
{
    memcpy(&lcm_util, util, sizeof(LCM_UTIL_FUNCS));
}
static struct LCM_setting_table init_setting[] = {
	{0x11, 1, {0x00}},
	{REGFLAG_DELAY, 120, {}},
	{0xFF, 3, {0x98,0x82,0x05}},
	{0x63, 1, {0x88}},
	{0x64, 1, {0x88}},
	{0xFF, 3, {0x98,0x82,0x06}},
	{0x06, 1, {0xA4}},
	{0xFF, 3, {0x98,0x82,0x03}},
	{0x83, 1, {0x20}},
	{0x84, 1, {0x00}},
	{0x86, 1, {0x3F}},
	{0x87, 1, {0x3F}},
	{0xAF, 1, {0x18}},
	{0x8C, 1, {0xE3}},
	{0x8D, 1, {0xDD}},
	{0x8E, 1, {0xDD}},
	{0x8F, 1, {0xE6}},
	{0x90, 1, {0xEF}},
	{0x91, 1, {0xE6}},
	{0x92, 1, {0xEE}},
	{0x93, 1, {0xEE}},
	{0x94, 1, {0xEE}},
	{0x96, 1, {0xBD}},
	{0x97, 1, {0xBD}},
	{0x98, 1, {0xC5}},
	{0x99, 1, {0xC5}},
	{0x9A, 1, {0xCD}},
	{0x9B, 1, {0xD5}},
	{0x9C, 1, {0xDD}},
	{0x9D, 1, {0xE6}},
	{0x9E, 1, {0xEE}},
	{0x9F, 1, {0xF6}},
	{0xFF, 3, {0x98,0x82,0x08}},
	{0xE0, 27, {0x00,0x24,0x70,0xA3,0xE3,0x55,0x17,0x41,0x71,0x98,0xA9,0xD6,0x07,0x34,0x5E,0xEA,0x8A,0xBE,0xDE,0x07,0xFF,0x28,0x52,0x86,0xB1,0x03,0xEC}},
	{0xE1, 27, {0x00,0x24,0x70,0xA3,0xE3,0x55,0x17,0x41,0x71,0x98,0xA9,0xD6,0x07,0x34,0x5E,0xEA,0x8A,0xBE,0xDE,0x07,0xFF,0x28,0x52,0x86,0xB1,0x03,0xEC}},
	{0xFF, 3, {0x98,0x82,0x0A}},
	{0x00, 174, {0x00,0x01,0x04,0x07,0x0C,0x10,0x14,0x18,0x1C,0x20,0x24,0x28,0x2C,0x30,0x34,0x38,0x3C,0x41,0x44,0x48,0x4C,0x50,0x54,0x58,0x60,0x68,0x70,0x80,0x90,0x98,0x9F,0xA7,0xB0,0xB7,0xBF,0xC8,0xD0,0xD7,0xE0,0xE8,0xF0,0xF8,0xFA,0xFB,0xFE,0xFF,0xCC,0x51,0x66,0xA9,0xF3,0x51,0x91,0xF4,0xBD,0x5C,0xC1,0x00,0x00,0x01,0x04,0x08,0x0C,0x10,0x14,0x18,0x1C,0x20,0x24,0x28,0x2C,0x30,0x34,0x38,0x3C,0x40,0x44,0x48,0x4C,0x50,0x54,0x58,0x60,0x68,0x70,0x80,0x8F,0x98,0x9F,0xA7,0xB0,0xB7,0xBF,0xC8,0xCF,0xD7,0xE0,0xE8,0xF0,0xF7,0xF9,0xFB,0xFD,0xFF,0x0C,0x65,0x66,0x54,0xBF,0x41,0x50,0xF7,0x14,0x4F,0xFC,0x03,0x00,0x01,0x04,0x08,0x0C,0x10,0x14,0x18,0x1C,0x1F,0x24,0x28,0x2B,0x2F,0x33,0x37,0x3B,0x40,0x43,0x47,0x4B,0x4E,0x52,0x56,0x5E,0x66,0x6E,0x7E,0x8E,0x96,0x9E,0xA5,0xAE,0xB5,0xBD,0xC6,0xCE,0xD6,0xDE,0xE7,0xEF,0xF7,0xF9,0xFB,0xFD,0xFF,0x18,0x11,0x0C,0xAE,0xB3,0xF9,0xA6,0xC4,0xBD,0x39,0x98,0x03}},
	{0x80, 1, {0x01}},
	{0xFF, 3, {0x98,0x82,0x00}},
	{0x51, 2, {0x00,0x00}},
	{0x68, 2, {0x04,0x00}},
	{0x55, 1, {0x02}},
	{0x53, 1, {0x24}},
	{0x35, 1, {0x00}},
	{0x29, 1, {0x00}},
	{REGFLAG_DELAY, 20, {}},
};
static struct LCM_setting_table lcm_suspend_setting[] = {
	{0x28, 0, {}},
	{REGFLAG_DELAY, 20, {}},
	{0x10, 0, {}},
	{REGFLAG_DELAY, 120, {}},
};
static struct LCM_setting_table bl_level[] = {
	{0xFF, 3, {0x98,0x82,0x00}},
	{0x51, 2, {0x0F,0xFF}},
	{REGFLAG_END_OF_TABLE, 0, {}},
};

static void lcm_get_params(LCM_PARAMS *params)
{
    memset(params, 0, sizeof(LCM_PARAMS));

    params->type = LCM_TYPE_DSI;
    params->width = FRAME_WIDTH;
    params->height = FRAME_HEIGHT;
    params->physical_width = 67;
    params->physical_height = 150;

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
    params->dsi.horizontal_backporch = 34;
    params->dsi.horizontal_frontporch = 20;
    params->dsi.horizontal_active_pixel = FRAME_WIDTH;

    params->dsi.ssc_disable = 1;
    params->dsi.CLK_HS_PRPR = 7;
    params->dsi.data_rate = 733;

    params->dsi.esd_check_enable = 0;
    params->dsi.customization_esd_check_enable = 1;
    params->dsi.lcm_esd_check_table[0].cmd = 0x09;
    params->dsi.lcm_esd_check_table[0].count = 3;
    params->dsi.lcm_esd_check_table[0].para_list[0] = 0x80;
    params->dsi.lcm_esd_check_table[0].para_list[1] = 0x03;

#ifdef MTK_ROUND_CORNER_SUPPORT
    params->round_corner_params.round_corner_en = 1;
    params->round_corner_params.full_content = 1;
    params->round_corner_params.w = 720;
    params->round_corner_params.h = 136;
    params->round_corner_params.w_bot = 720;
    params->round_corner_params.h_bot = 133;
#endif
}

static void lcm_init_power(void)
{
    unsigned char gate_id = 0;

    LCM_LOGI("%s: enter\n", __func__);
    MDELAY(1);
    lcm_gpio_out(GPIO_LCD_VSP_PIN, 1);
    MDELAY(3);
    lcm_gpio_out(GPIO_LCD_VSN_PIN, 1);
    if (bias_i2c_read(0x03, &gate_id) == 0) {
        LCM_LOGI("lcm gate driver IC read 03 = %d\n", gate_id);
        if (gate_id == 0x33 || gate_id == 0x03)
            lcd_gate_ic_id = gate_id;
    } else {
        LCM_LOGI("LCD gate driver IC read error\n");
    }
    bias_i2c_write(0x00, 0x14);
    bias_i2c_write(0x01, 0x14);
    MDELAY(6);
    LCM_LOGI("%s: exit\n", __func__);
}

static void lcm_resume_power(void)
{
}

static void lcm_suspend_power(void)
{
    LCM_LOGI("%s: enter\n", __func__);
    lcm_gpio_out(GPIO_LCD_VSP_PIN, 0);
    MDELAY(1);
    lcm_gpio_out(GPIO_LCD_VSN_PIN, 0);
    LCM_LOGI("%s: exit\n", __func__);
}

static unsigned int lcm_compare_id(void)
{
    unsigned char id = 0;
    unsigned int ret = 0;
    unsigned int cmdq[1];

    LCM_LOGI("%s: HW check\n", __func__);
    MDELAY(10);
    lcm_gpio_out(GPIO_LCM_RST_PIN, 1);
    MDELAY(10);
    lcm_gpio_out(GPIO_LCM_RST_PIN, 0);
    MDELAY(10);
    lcm_gpio_out(GPIO_LCM_RST_PIN, 1);
    MDELAY(10);
    cmdq[0] = 0x00023700;
    dsi_set_cmdq(cmdq, 1, 1);
    read_reg_v2(0xDA, &id, 1);
    ret = id;
    LCM_LOGI("%s: panel id=0x%x\n", __func__, id);
    if (ret == 0x5A)
        return ret;
    return 0;
}

static void lcm_init_lcm(void)
{
    LCM_LOGI("%s: enter\n", __func__);
    MDELAY(5);
    lcm_gpio_out(GPIO_LCM_RST_PIN, 0);
    MDELAY(10);
    lcm_gpio_out(GPIO_LCM_RST_PIN, 1);
    MDELAY(5);
    lcm_gpio_out(GPIO_LCM_RST2_PIN, 1);
    MDELAY(12);
    push_table(init_setting, sizeof(init_setting) / sizeof(struct LCM_setting_table), 1);
    LCM_LOGI("%s: exit\n", __func__);
}

static void lcm_suspend(void)
{
    LCM_LOGI("%s: enter\n", __func__);
    push_table(lcm_suspend_setting, sizeof(lcm_suspend_setting) / sizeof(struct LCM_setting_table), 1);
    MDELAY(10);
    LCM_LOGI("%s: exit\n", __func__);
}

static void lcm_resume(void)
{
    lcm_init_lcm();
}

static void lcm_set_backlight(unsigned int level)
{
    unsigned int bl_lvl = (level * 0xFFF) / 0xFF;

    MDELAY(50);
    bl_level[1].para_list[0] = (bl_lvl >> 8) & 0xFF;
    bl_level[1].para_list[1] = bl_lvl & 0xFF;
    push_table(bl_level, 3, 1);
}

LCM_DRIVER ilt9882n_skyworth_yogurt_hdp_dsi_vdo_lcm_drv = {
    .name = "ilt9882n_skyworth_yogurt_hdp_dsi_vdo_lcm",
    .set_util_funcs = lcm_set_util_funcs,
    .get_params = lcm_get_params,
    .init = lcm_init_lcm,
    .suspend = lcm_suspend,
    .resume = lcm_resume,
    .compare_id = lcm_compare_id,
    .init_power = lcm_init_power,
    .suspend_power = lcm_suspend_power,
    .resume_power = lcm_resume_power,
    .set_backlight = lcm_set_backlight,
};
