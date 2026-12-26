#include <debug.h>
#include <reg.h>
#include <string.h>
#include <printf.h>
#include <target.h>
#include <platform/mt_reg_base.h>
#include <platform/boot_mode.h>
#include <target/cust_key.h>
#include <target/fleur_board.h>
#include <platform/mt_gpt.h>
#include <platform/mt_rtc.h>
#include <platform/mtk_key.h>
#include <platform/mt_gpio.h>
#include <boot_menu.h>
#include <mt_boot.h>

extern int IMM_GetOneChannelValue_Cali(int Channel, int *voltage);

static int g_board_id_inited;
static int g_board_id_hwlevel;
static char g_board_id_str[32] = "fleur";
static char g_hwc[32] = "Global";
static char g_hwversion[48] = "androidboot.hwversion=2.3";
static char g_product_sku[32] = "fleur";

static void fleur_cfg_id_gpio(u32 pin)
{
	if (mt_set_gpio_mode(pin, GPIO_MODE_00))
		dprintf(CRITICAL, "mt_set_gpio_mode %u fail\n", pin);
	if (mt_set_gpio_pull_enable(pin, GPIO_PULL_DISABLE))
		dprintf(CRITICAL, "mt_set_gpio_pull_enable %u fail\n", pin);
	if (mt_set_gpio_dir(pin, GPIO_DIR_IN))
		dprintf(CRITICAL, "mt_set_gpio_dir %u fail\n", pin);
}

void fleur_board_id_init(void)
{
	int id0, id1, id2, id3 = 0;
	int adc_uv = 0;

	if (g_board_id_inited)
		return;

	fleur_cfg_id_gpio(GPIO17);
	fleur_cfg_id_gpio(GPIO19);
	fleur_cfg_id_gpio(GPIO21);

	id0 = mt_get_gpio_in(GPIO17);
	id1 = mt_get_gpio_in(GPIO19);
	id2 = mt_get_gpio_in(GPIO21);

	if (id0 || id1 || id2) {
		fleur_cfg_id_gpio(GPIO40);
		id3 = mt_get_gpio_in(GPIO40);
	}

	IMM_GetOneChannelValue_Cali(2, &adc_uv);
	dprintf(CRITICAL, "board_id0=%d board_id1=%d board_id2=%d board_id3=%d adc=%d\n",
		id0, id1, id2, id3, adc_uv);

	if (id3 == 0) {
		if (adc_uv >= 1 && adc_uv <= 226000) {
			strcpy(g_board_id_str, "miel");
			strcpy(g_hwc, "Global");
			strcpy(g_hwversion, "androidboot.hwversion=1.2");
			strcpy(g_product_sku, "miel");
		} else if (adc_uv >= 226001 && adc_uv <= 317000) {
			strcpy(g_board_id_str, "miel");
			strcpy(g_hwc, "India");
			strcpy(g_hwversion, "androidboot.hwversion=1.1");
			strcpy(g_product_sku, "miel");
		} else if (adc_uv >= 317001 && adc_uv <= 404000) {
			strcpy(g_board_id_str, "fleur");
			strcpy(g_hwc, "Global");
			strcpy(g_hwversion, "androidboot.hwversion=2.3");
			strcpy(g_product_sku, "fleur");
		} else if (adc_uv >= 404001 && adc_uv <= 496000) {
			strcpy(g_board_id_str, "miel");
			strcpy(g_hwc, "Global");
			strcpy(g_hwversion, "androidboot.hwversion=1.4");
			strcpy(g_product_sku, "miel");
		} else if (adc_uv >= 496001 && adc_uv <= 585000) {
			strcpy(g_board_id_str, "fleur");
			strcpy(g_hwc, "Global");
			strcpy(g_hwversion, "androidboot.hwversion=2.2");
			strcpy(g_product_sku, "fleurp");
		} else if (adc_uv >= 585001 && adc_uv <= 673000) {
			strcpy(g_board_id_str, "miel");
			strcpy(g_hwc, "India");
			strcpy(g_hwversion, "androidboot.hwversion=1.1");
			strcpy(g_product_sku, "mielp");
		} else {
			dprintf(CRITICAL, "get board_id_str fail\n");
		}
	}

	g_board_id_hwlevel = ((id0 & 1) << 2) | ((id1 & 1) << 1) | (id2 & 1);
	g_board_id_inited = 1;

	dprintf(CRITICAL, "board_id_hwlevel=%d board_id_str=%s hwc=%s sku=%s\n",
		g_board_id_hwlevel, g_board_id_str, g_hwc, g_product_sku);
}

void fleur_append_cmdline(void)
{
	char buf[96];

	fleur_board_id_init();

	snprintf(buf, sizeof(buf), "androidboot.hwc=%s", g_hwc);
	cmdline_append(buf);

	snprintf(buf, sizeof(buf), "androidboot.product.vendor.sku=%s", g_product_sku);
	cmdline_append(buf);

	snprintf(buf, sizeof(buf), "androidboot.product.hardware.sku=%s", g_product_sku);
	cmdline_append(buf);

	cmdline_append(g_hwversion);

	snprintf(buf, sizeof(buf), "androidboot.hwlevel=%d", g_board_id_hwlevel);
	cmdline_append(buf);

	if (strstr(g_hwc, "CN"))
		cmdline_append("androidboot.rsc=PRC");
	else
		cmdline_append("androidboot.rsc=ROW");
}

const char *fleur_get_board_str(void)
{
	fleur_board_id_init();
	return g_board_id_str;
}

const char *fleur_get_hwc(void)
{
	fleur_board_id_init();
	return g_hwc;
}

const char *fleur_get_sku(void)
{
	fleur_board_id_init();
	return g_product_sku;
}

const char *fleur_get_hwversion(void)
{
	fleur_board_id_init();
	return g_hwversion;
}

int fleur_get_hwlevel(void)
{
	fleur_board_id_init();
	return g_board_id_hwlevel;
}

void target_early_init(void)
{
}

void target_init(void)
{
}

unsigned board_machtype(void)
{
	return MACH_TYPE;
}

void target_fastboot_init(void)
{
	novalk_fastboot_ui_show();
}

extern BOOTMODE g_boot_mode;

BOOL fastboot_trigger(void)
{
	ulong begin = get_timer(0);

	dprintf(INFO, "\n Check FASTBOOT\n");

	if (Check_RTC_PDN1_bit13()) {
		dprintf(INFO, "[FASTBOOT] reboot to boot loader\n");
		g_boot_mode = FASTBOOT;
		Set_Clr_RTC_PDN1_bit13(false);
		return TRUE;
	}

	while (get_timer(begin) < 50) {
		if (mtk_detect_key(MT65XX_MENU_OK_KEY)) {
			dprintf(INFO, "[FASTBOOT] Key Detect\n");
			g_boot_mode = FASTBOOT;
			return TRUE;
		}
	}

	return FALSE;
}
