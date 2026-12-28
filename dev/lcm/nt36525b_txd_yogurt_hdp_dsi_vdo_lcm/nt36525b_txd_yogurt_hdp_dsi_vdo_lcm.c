#define PARA_SIZE 64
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
	{0xFF, 1, {0x20}},
	{0xFB, 1, {0x01}},
	{0xB0, 16, {0x00,0x08,0x00,0x09,0x00,0x2C,0x00,0x41,0x00,0x54,0x00,0x65,0x00,0x75,0x00,0x83}},
	{0xB1, 16, {0x00,0x90,0x00,0xBF,0x00,0xE3,0x01,0x1F,0x01,0x4C,0x01,0x96,0x01,0xD2,0x01,0xD3}},
	{0xB2, 16, {0x02,0x0D,0x02,0x4D,0x02,0x7A,0x02,0xB2,0x02,0xE0,0x03,0x0F,0x03,0x23,0x03,0x34}},
	{0xB3, 12, {0x03,0x48,0x03,0x5F,0x03,0x7B,0x03,0xA3,0x03,0xD1,0x03,0xDF}},
	{0xB4, 16, {0x00,0x08,0x00,0x09,0x00,0x2C,0x00,0x41,0x00,0x54,0x00,0x65,0x00,0x75,0x00,0x83}},
	{0xB5, 16, {0x00,0x90,0x00,0xBF,0x00,0xE3,0x01,0x1F,0x01,0x4C,0x01,0x96,0x01,0xD2,0x01,0xD3}},
	{0xB6, 16, {0x02,0x0D,0x02,0x4D,0x02,0x7A,0x02,0xB2,0x02,0xE0,0x03,0x0F,0x03,0x23,0x03,0x34}},
	{0xB7, 12, {0x03,0x48,0x03,0x5F,0x03,0x7B,0x03,0xA3,0x03,0xD1,0x03,0xDF}},
	{0xB8, 16, {0x00,0x08,0x00,0x09,0x00,0x2C,0x00,0x41,0x00,0x54,0x00,0x65,0x00,0x75,0x00,0x83}},
	{0xB9, 16, {0x00,0x90,0x00,0xBF,0x00,0xE3,0x01,0x1F,0x01,0x4C,0x01,0x96,0x01,0xD2,0x01,0xD3}},
	{0xBA, 16, {0x02,0x0D,0x02,0x4D,0x02,0x7A,0x02,0xB2,0x02,0xE0,0x03,0x0F,0x03,0x23,0x03,0x34}},
	{0xBB, 12, {0x03,0x48,0x03,0x5F,0x03,0x7B,0x03,0xA3,0x03,0xD1,0x03,0xDF}},
	{0xFF, 1, {0x21}},
	{0xFB, 1, {0x01}},
	{0xB0, 16, {0x00,0x00,0x00,0x01,0x00,0x24,0x00,0x39,0x00,0x4C,0x00,0x5D,0x00,0x6D,0x00,0x7B}},
	{0xB1, 16, {0x00,0x88,0x00,0xB7,0x00,0xDB,0x01,0x17,0x01,0x44,0x01,0x8E,0x01,0xCA,0x01,0xCB}},
	{0xB2, 16, {0x02,0x05,0x02,0x45,0x02,0x72,0x02,0xAA,0x02,0xD8,0x03,0x07,0x03,0x1B,0x03,0x2C}},
	{0xB3, 12, {0x03,0x40,0x03,0x57,0x03,0x73,0x03,0x9B,0x03,0xC9,0x03,0xD7}},
	{0xB4, 16, {0x00,0x00,0x00,0x01,0x00,0x24,0x00,0x39,0x00,0x4C,0x00,0x5D,0x00,0x6D,0x00,0x7B}},
	{0xB5, 16, {0x00,0x88,0x00,0xB7,0x00,0xDB,0x01,0x17,0x01,0x44,0x01,0x8E,0x01,0xCA,0x01,0xCB}},
	{0xB6, 16, {0x02,0x05,0x02,0x45,0x02,0x72,0x02,0xAA,0x02,0xD8,0x03,0x07,0x03,0x1B,0x03,0x2C}},
	{0xB7, 12, {0x03,0x40,0x03,0x57,0x03,0x73,0x03,0x9B,0x03,0xC9,0x03,0xD7}},
	{0xB8, 16, {0x00,0x00,0x00,0x01,0x00,0x24,0x00,0x39,0x00,0x4C,0x00,0x5D,0x00,0x6D,0x00,0x7B}},
	{0xB9, 16, {0x00,0x88,0x00,0xB7,0x00,0xDB,0x01,0x17,0x01,0x44,0x01,0x8E,0x01,0xCA,0x01,0xCB}},
	{0xBA, 16, {0x02,0x05,0x02,0x45,0x02,0x72,0x02,0xAA,0x02,0xD8,0x03,0x07,0x03,0x1B,0x03,0x2C}},
	{0xBB, 12, {0x03,0x40,0x03,0x57,0x03,0x73,0x03,0x9B,0x03,0xC9,0x03,0xD7}},
	{0xFF, 1, {0x23}},
	{0xFB, 1, {0x01}},
	{0x00, 1, {0x80}},
	{0x12, 1, {0xB4}},
	{0x15, 1, {0xE9}},
	{0x16, 1, {0x0B}},
	{0x07, 1, {0x00}},
	{0x08, 1, {0x01}},
	{0x09, 1, {0x00}},
	{0xFF, 1, {0x23}},
	{0xFB, 1, {0x01}},
	{0x00, 1, {0x80}},
	{0x10, 1, {0x0C}},
	{0x11, 1, {0x00}},
	{0x12, 1, {0xAB}},
	{0x15, 1, {0xF5}},
	{0x16, 1, {0x0B}},
	{0x29, 1, {0x20}},
	{0x2A, 1, {0x20}},
	{0x2B, 1, {0x20}},
	{0x30, 1, {0xFF}},
	{0x31, 1, {0xFC}},
	{0x32, 1, {0xF8}},
	{0x33, 1, {0xF4}},
	{0x34, 1, {0xF2}},
	{0x35, 1, {0xF0}},
	{0x36, 1, {0xEF}},
	{0x37, 1, {0xED}},
	{0x38, 1, {0xEC}},
	{0x39, 1, {0xEA}},
	{0x3A, 1, {0xE9}},
	{0x3B, 1, {0xE8}},
	{0x3D, 1, {0xE7}},
	{0x3F, 1, {0xE6}},
	{0x40, 1, {0xE5}},
	{0x41, 1, {0xE3}},
	{0x58, 1, {0xFF}},
	{0x59, 1, {0xFB}},
	{0x5A, 1, {0xEE}},
	{0x5B, 1, {0xE8}},
	{0x5C, 1, {0xE3}},
	{0x5D, 1, {0xDE}},
	{0x5E, 1, {0xD6}},
	{0x5F, 1, {0xD4}},
	{0x60, 1, {0xD2}},
	{0x61, 1, {0xD0}},
	{0x62, 1, {0xCC}},
	{0x63, 1, {0xCC}},
	{0x64, 1, {0xCA}},
	{0x65, 1, {0xC8}},
	{0x66, 1, {0xC4}},
	{0x67, 1, {0xC0}},
	{0xFF, 1, {0x10}},
	{0xFB, 1, {0x01}},
	{0xBA, 1, {0x02}},
	{0x53, 1, {0x24}},
	{0x68, 2, {0x04,0x01}},
	{0x55, 1, {0x01}},
	{0x35, 1, {0x00}},
	{0x29, 1, {0x00}},
	{REGFLAG_DELAY, 20, {}},
	{0x11, 1, {0x00}},
	{REGFLAG_DELAY, 120, {}},
};
static struct LCM_setting_table lcm_suspend_setting[] = {
	{0x28, 0, {}},
	{REGFLAG_DELAY, 20, {}},
	{0x10, 0, {}},
	{REGFLAG_DELAY, 120, {}},
};
static struct LCM_setting_table bl_level[] = {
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
    params->dsi.vertical_backporch = 254;
    params->dsi.vertical_frontporch = 8;
    params->dsi.vertical_active_line = FRAME_HEIGHT;

    params->dsi.horizontal_sync_active = 4;
    params->dsi.horizontal_backporch = 44;
    params->dsi.horizontal_frontporch = 8;
    params->dsi.horizontal_active_pixel = FRAME_WIDTH;

    params->dsi.ssc_disable = 1;
    params->dsi.CLK_HS_PRPR = 7;
    params->dsi.data_rate = 733;

    params->dsi.esd_check_enable = 0;
    params->dsi.customization_esd_check_enable = 1;
    params->dsi.lcm_esd_check_table[0].cmd = 0x0A;
    params->dsi.lcm_esd_check_table[0].count = 1;
    params->dsi.lcm_esd_check_table[0].para_list[0] = 0x9C;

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
    if (ret == 0x57)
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
    MDELAY(15);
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

    bl_level[0].para_list[0] = (bl_lvl >> 8) & 0xFF;
    bl_level[0].para_list[1] = bl_lvl & 0xFF;
    push_table(bl_level, 2, 1);
}

LCM_DRIVER nt36525b_txd_yogurt_hdp_dsi_vdo_lcm_drv = {
    .name = "nt36525b_txd_yogurt_hdp_dsi_vdo_lcm",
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
