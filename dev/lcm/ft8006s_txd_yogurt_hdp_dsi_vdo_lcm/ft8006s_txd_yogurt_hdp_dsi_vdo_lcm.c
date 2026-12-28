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
	{0x35, 1, {0x00}},
	{0x11, 1, {0x00}},
	{REGFLAG_DELAY, 120, {}},
	{0x41, 1, {0x5A}},
	{0x41, 2, {0x5A,0x24}},
	{0x90, 1, {0x5A}},
	{0x41, 2, {0x5A,0x0A}},
	{0x80, 16, {0xFF,0x92,0x25,0x03,0x00,0x0B,0x14,0x21,0x2F,0x3D,0x41,0x70,0x31,0x6F,0xC8,0x8F}},
	{0x90, 16, {0xA3,0x73,0x6B,0x58,0x44,0x30,0x1E,0x09,0x00,0x0B,0x14,0x21,0x2F,0x3D,0x41,0x70}},
	{0xA0, 13, {0x31,0x6F,0xC8,0x8F,0xA3,0x73,0x6B,0x58,0x44,0x30,0x1E,0x09,0x00}},
	{0x41, 2, {0x5A,0x14}},
	{0x80, 16, {0x01,0x02,0x41,0x36,0xE1,0xEF,0xF7,0xFB,0xFD,0x7E,0x01,0x00,0x00,0x90,0xC5,0x84}},
	{0x90, 16, {0x02,0x4F,0x20,0x1E,0x14,0x78,0x02,0x5B,0xA0,0xC0,0x13,0xD8,0x04,0x05,0x9E,0x00}},
	{0xA0, 16, {0x00,0xFC,0x7E,0x00,0x00,0xE0,0xF7,0x03,0x00,0x20,0x8B,0xB5,0xE2,0xF7,0x47,0x20}},
	{0xB0, 16, {0xD8,0x89,0xDF,0x1F,0x01,0x00,0x10,0x00,0x00,0x54,0x32,0x25,0x2B,0x00,0x40,0xA1}},
	{0xC0, 16, {0x50,0xB8,0x0B,0x0A,0x3C,0x81,0x51,0x1C,0x77,0x40,0x81,0x27,0x30,0x8A,0xE3,0x16}},
	{0xD0, 16, {0x28,0xF0,0x04,0x46,0x71,0xDC,0x06,0x05,0x9E,0xC0,0x28,0x8E,0x5B,0xA1,0xC0,0x13}},
	{0xE0, 16, {0x18,0xC5,0x71,0x3B,0x14,0x78,0x02,0xA3,0x38,0x5C,0x84,0x02,0x4F,0x60,0x14,0x87}},
	{0xF0, 16, {0xAB,0x50,0xE0,0x09,0x8C,0xE2,0x18,0x01,0xBF,0xDF,0x08,0x00,0x00,0x00,0x00,0x00}},
	{0x41, 2, {0x5A,0x18}},
	{0xAF, 1, {0xB4}},
	{0x41, 2, {0x5A,0x19}},
	{0x80, 16, {0x80,0x91,0xA3,0xA7,0xA3,0xA2,0x9E,0x99,0x93,0x8E,0x89,0x84,0x77,0x87,0xF2,0xFF}},
	{0x90, 7, {0xFF,0x6F,0xF6,0xEF,0xBF,0xAF,0x0F}},
	{0xA0, 4, {0x00,0x00,0x46,0x00}},
	{0x51, 1, {0x00}},
	{0x52, 1, {0x00}},
	{0x53, 1, {0x24}},
	{0x55, 1, {0x00}},
	{0x42, 1, {0x24}},
	{0x90, 1, {0x00}},
	{0x41, 2, {0x5A,0x2F}},
	{0x19, 1, {0x01}},
	{0x4C, 1, {0x03}},
	{0x29, 1, {0x00}},
	{REGFLAG_DELAY, 20, {}},
};
static struct LCM_setting_table lcm_suspend_setting[] = {
	{0x28, 0, {}},
	{REGFLAG_DELAY, 20, {}},
	{0x10, 0, {}},
	{REGFLAG_DELAY, 120, {}},
	{0x17, 1, {0x5A}},
	{0x18, 1, {0x5A}},
	{REGFLAG_DELAY, 150, {}},
};
static struct LCM_setting_table bl_level[] = {
	{0x51, 1, {0x00}},
	{0x52, 1, {0x00}},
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

    params->dsi.vertical_sync_active = 8;
    params->dsi.vertical_backporch = 110;
    params->dsi.vertical_frontporch = 130;
    params->dsi.vertical_active_line = FRAME_HEIGHT;

    params->dsi.horizontal_sync_active = 10;
    params->dsi.horizontal_backporch = 25;
    params->dsi.horizontal_frontporch = 25;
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
    if (ret == 0x66)
        return ret;
    return 0;
}

static void lcm_init_lcm(void)
{
    LCM_LOGI("%s: enter\n", __func__);
    MDELAY(5);
    lcm_gpio_out(GPIO_LCM_RST2_PIN, 0);
    MDELAY(5);
    lcm_gpio_out(GPIO_LCM_RST2_PIN, 1);
    MDELAY(5);
    lcm_gpio_out(GPIO_LCM_RST_PIN, 0);
    MDELAY(5);
    lcm_gpio_out(GPIO_LCM_RST_PIN, 1);
    MDELAY(36);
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
    unsigned int bl_lvl = (level * 0x7FF) / 0xFF;

    MDELAY(50);
    bl_level[0].para_list[0] = (bl_lvl >> 3) & 0xFF;
    bl_level[1].para_list[0] = (bl_lvl & 0x07) << 1;
    push_table(bl_level, 2, 1);
}

LCM_DRIVER ft8006s_txd_yogurt_hdp_dsi_vdo_lcm_drv = {
    .name = "ft8006s_txd_yogurt_hdp_dsi_vdo_lcm",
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
