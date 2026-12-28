#include <debug.h>
#include <reg.h>
#include <string.h>
#include <printf.h>
#include <target.h>
#include <env.h>
#include <dev/mrdump.h>
#include <platform/mt_reg_base.h>
#include <platform/boot_mode.h>
#include <platform/sec_devinfo.h>
#include <platform/sha256_export.h>
#include <target/cust_key.h>
#include <target/fleur_board.h>
#include <platform/mt_gpt.h>
#include <platform/mt_rtc.h>
#include <platform/mtk_key.h>
#include <platform/mt_gpio.h>
#include <ufs_aio_interface.h>
#include <boot_menu.h>
#include <mt_boot.h>

extern int IMM_GetOneChannelValue_Cali(int Channel, int *voltage);
extern u32 get_hrid_size(void);

struct fleur_board_entry {
	const char *board;
	const char *hwc;
	const char *hwversion;
	const char *hwlevel_str;
	int hwlevel;
	const char *sku;
};

static const struct fleur_board_entry fleur_board_table[] = {
	{"miel",  "India",  "androidboot.hwversion=1.10.1", "androidboot.hwlevel=0.1", 0, "miel"},
	{"miel",  "India",  "androidboot.hwversion=1.10.2", "androidboot.hwlevel=0.2", 1, "miel"},
	{"miel",  "India",  "androidboot.hwversion=1.10.0", "androidboot.hwlevel=0",   2, "miel"},
	{"miel",  "India",  "androidboot.hwversion=1.11.0", "androidboot.hwlevel=1",   3, "miel"},
	{"miel",  "India",  "androidboot.hwversion=1.11.1", "androidboot.hwlevel=1.1", 4, "miel"},
	{"miel",  "India",  "androidboot.hwversion=1.12.0", "androidboot.hwlevel=2",   5, "miel"},
	{"miel",  "India",  "androidboot.hwversion=1.19.0", "androidboot.hwlevel=MP",  6, "miel"},

	{"miel",  "Global", "androidboot.hwversion=1.20.1", "androidboot.hwlevel=0.1", 0, "miel"},
	{"miel",  "Global", "androidboot.hwversion=1.20.2", "androidboot.hwlevel=0.2", 1, "miel"},
	{"miel",  "Global", "androidboot.hwversion=1.20.0", "androidboot.hwlevel=0",   2, "miel"},
	{"miel",  "Global", "androidboot.hwversion=1.21.0", "androidboot.hwlevel=1",   3, "miel"},
	{"miel",  "Global", "androidboot.hwversion=1.21.1", "androidboot.hwlevel=1.1", 4, "miel"},
	{"miel",  "Global", "androidboot.hwversion=1.22.0", "androidboot.hwlevel=2",   5, "miel"},
	{"miel",  "Global", "androidboot.hwversion=1.29.0", "androidboot.hwlevel=MP",  6, "miel"},

	{"miel",  "Global", "androidboot.hwversion=1.40.1", "androidboot.hwlevel=0.1", 0, "miel"},
	{"miel",  "Global", "androidboot.hwversion=1.40.2", "androidboot.hwlevel=0.2", 1, "miel"},
	{"miel",  "Global", "androidboot.hwversion=1.40.0", "androidboot.hwlevel=0",   2, "miel"},
	{"miel",  "Global", "androidboot.hwversion=1.41.0", "androidboot.hwlevel=1",   3, "miel"},
	{"miel",  "Global", "androidboot.hwversion=1.41.1", "androidboot.hwlevel=1.1", 4, "miel"},
	{"miel",  "Global", "androidboot.hwversion=1.42.0", "androidboot.hwlevel=2",   5, "miel"},
	{"miel",  "Global", "androidboot.hwversion=1.49.0", "androidboot.hwlevel=MP",  6, "miel"},

	{"miel",  "India",  "androidboot.hwversion=1.10.6", "androidboot.hwlevel=0.1", 0, "mielp"},
	{"miel",  "India",  "androidboot.hwversion=1.10.7", "androidboot.hwlevel=0.2", 1, "mielp"},
	{"miel",  "India",  "androidboot.hwversion=1.10.5", "androidboot.hwlevel=0",   2, "mielp"},
	{"miel",  "India",  "androidboot.hwversion=1.11.5", "androidboot.hwlevel=1",   3, "mielp"},
	{"miel",  "India",  "androidboot.hwversion=1.11.6", "androidboot.hwlevel=1.1", 4, "mielp"},
	{"miel",  "India",  "androidboot.hwversion=1.12.5", "androidboot.hwlevel=2",   5, "mielp"},
	{"miel",  "India",  "androidboot.hwversion=1.19.5", "androidboot.hwlevel=MP",  6, "mielp"},

	{"fleur", "Global", "androidboot.hwversion=2.20.1", "androidboot.hwlevel=0.1", 0, "fleurp"},
	{"fleur", "Global", "androidboot.hwversion=2.20.2", "androidboot.hwlevel=0.2", 1, "fleurp"},
	{"fleur", "Global", "androidboot.hwversion=2.20.0", "androidboot.hwlevel=0",   2, "fleurp"},
	{"fleur", "Global", "androidboot.hwversion=2.21.0", "androidboot.hwlevel=1",   3, "fleurp"},
	{"fleur", "Global", "androidboot.hwversion=2.21.1", "androidboot.hwlevel=1.1", 4, "fleurp"},
	{"fleur", "Global", "androidboot.hwversion=2.22.0", "androidboot.hwlevel=2",   5, "fleurp"},
	{"fleur", "Global", "androidboot.hwversion=2.29.0", "androidboot.hwlevel=MP",  6, "fleurp"},

	{"fleur", "Global", "androidboot.hwversion=2.30.1", "androidboot.hwlevel=0.1", 0, "fleur"},
	{"fleur", "Global", "androidboot.hwversion=2.30.2", "androidboot.hwlevel=0.2", 1, "fleur"},
	{"fleur", "Global", "androidboot.hwversion=2.30.0", "androidboot.hwlevel=0",   2, "fleur"},
	{"fleur", "Global", "androidboot.hwversion=2.31.0", "androidboot.hwlevel=1",   3, "fleur"},
	{"fleur", "Global", "androidboot.hwversion=2.31.1", "androidboot.hwlevel=1.1", 4, "fleur"},
	{"fleur", "Global", "androidboot.hwversion=2.32.0", "androidboot.hwlevel=2",   5, "fleur"},
	{"fleur", "Global", "androidboot.hwversion=2.39.0", "androidboot.hwlevel=MP",  6, "fleur"},
};

static int g_board_id_inited;
static int g_board_id_hwlevel;
static char g_board_id_str[32] = "fleur";
static char g_hwc[32] = "Global";
static char g_hwversion[48] = "androidboot.hwversion=2.3";
static char g_hwlevel_str[48] = "androidboot.hwlevel=MP";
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
	unsigned int i;
	int matched = 0;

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

	for (i = 0; i < countof(fleur_board_table); i++) {
		const struct fleur_board_entry *e = &fleur_board_table[i];

		if (strcmp(e->board, g_board_id_str) == 0 &&
		    strcmp(e->hwc, g_hwc) == 0 &&
		    strncmp(e->hwversion, g_hwversion, strlen(g_hwversion)) == 0 &&
		    e->hwlevel == g_board_id_hwlevel &&
		    strcmp(e->sku, g_product_sku) == 0) {
			strcpy(g_hwversion, e->hwversion);
			strcpy(g_hwlevel_str, e->hwlevel_str);
			matched = 1;
			break;
		}
	}

	if (!matched) {
		strcpy(g_hwversion, "androidboot.hwversion=Unknown");
		strcpy(g_hwlevel_str, "androidboot.hwlevel=Unknown");
		strcpy(g_hwc, "Unknown");
		strcpy(g_board_id_str, "Unknown");
	}

	g_board_id_inited = 1;

	dprintf(CRITICAL, "board=%s hwc=%s sku=%s %s %s\n",
		g_board_id_str, g_hwc, g_product_sku, g_hwversion, g_hwlevel_str);
}

static void fleur_append_chip_cpu_id(void)
{
	u32 hrid[4] = {0, 0, 0, 0};
	u32 uid[3] = {0, 0, 0};
	u32 hrid_sz;
	u32 i;
	char buf[96];
#ifdef MTK_UFS_SUPPORT
	struct ufs_unique_id ufs_id;
	unsigned char hash[SHA256_HASH_SZ];
#endif

	hrid_sz = get_hrid_size();
	if (hrid_sz > 4)
		hrid_sz = 4;
	for (i = 0; i < hrid_sz; i++)
		hrid[i] = get_devinfo_with_index(12 + i);

#ifdef MTK_UFS_SUPPORT
	memset(&ufs_id, 0, sizeof(ufs_id));
	memset(hash, 0, sizeof(hash));
	if (ufs_get_unique_id(&ufs_id) == 0) {
		if (sha256((unsigned char *)ufs_id.sn, sizeof(ufs_id.sn), hash) == 0) {
			memcpy(&uid[0], &hash[0], 4);
			memcpy(&uid[1], &hash[4], 4);
			memcpy(&uid[2], &hash[8], 4);
		}
	}
#endif

	snprintf(buf, sizeof(buf), "androidboot.chipid=0x%08x%08x%08x%08x",
		 hrid[0], hrid[1], hrid[2], hrid[3]);
	cmdline_append(buf);

	snprintf(buf, sizeof(buf), "androidboot.cpuid=0x%08x%08x%08x%08x%08x%08x%08x",
		 hrid[0], hrid[1], hrid[2], hrid[3], uid[0], uid[1], uid[2]);
	cmdline_append(buf);
}

static void fleur_append_sim_config(void)
{
	const char *sim_cfg = get_env("sim_config");

	if (!sim_cfg || (strcmp(sim_cfg, "1") != 0 && strcmp(sim_cfg, "2") != 0)) {
		set_env("sim_config", "2");
		sim_cfg = "2";
	}

	if (strcmp(sim_cfg, "1") == 0) {
		cmdline_append("androidboot.opt_sim_count=1");
		cmdline_append("androidro.vendor.mtk_data_config=0");
		cmdline_append("androidro.miui.singlesim=1");
	} else {
		cmdline_append("androidboot.opt_sim_count=2");
		cmdline_append("androidro.vendor.mtk_data_config=1");
	}
}

void fleur_append_cmdline(void)
{
	char buf[96];
	u32 fuse_val;
	u32 dp_val;
	int cam_cfg;
	int bat_id;

	fleur_board_id_init();

	if (strstr(g_hwc, "CN"))
		cmdline_append("androidboot.rsc=PRC");
	else
		cmdline_append("androidboot.rsc=ROW");

	fleur_append_chip_cpu_id();
	fleur_append_sim_config();

	bat_id = fleur_get_battery_id();
	snprintf(buf, sizeof(buf), "battery_id=%d", bat_id);
	cmdline_append(buf);

	snprintf(buf, sizeof(buf), "androidboot.product.vendor.sku=%s", g_product_sku);
	cmdline_append(buf);

	snprintf(buf, sizeof(buf), "androidboot.product.hardware.sku=%s", g_product_sku);
	cmdline_append(buf);

	snprintf(buf, sizeof(buf), "androidboot.hwname=%s", g_board_id_str);
	cmdline_append(buf);

	cmdline_append(g_hwlevel_str);

	snprintf(buf, sizeof(buf), "androidboot.hwc=%s", g_hwc);
	cmdline_append(buf);

	cmdline_append(g_hwversion);

	cam_cfg = (strcmp(g_product_sku, "fleurp") == 0 ||
		   strcmp(g_product_sku, "mielp") == 0) ? 1 : 0;
	snprintf(buf, sizeof(buf), "androidboot.camera.config=%d", cam_cfg);
	cmdline_append(buf);

	fuse_val = get_devinfo_with_index(27);
	snprintf(buf, sizeof(buf), "androidboot.secureboot=%d",
		 (fuse_val == 0x4E) ? 1 : 0);
	cmdline_append(buf);

	snprintf(buf, sizeof(buf), "androidboot.fuse_state=0x%x", fuse_val);
	cmdline_append(buf);

	dp_val = (mrdump_check_enable() <= MRDUMP_ALWAYS_ENABLE) ? 0x0B : 0x20;
	snprintf(buf, sizeof(buf), "androidboot.dp=0x%X", dp_val);
	cmdline_append(buf);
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

const char *fleur_get_hwlevel_str(void)
{
	fleur_board_id_init();
	return g_hwlevel_str;
}

int fleur_get_hwlevel(void)
{
	fleur_board_id_init();
	return g_board_id_hwlevel;
}

unsigned int customized_get_rf_id(void)
{
	int hwlevel = fleur_get_hwlevel();

	dprintf(CRITICAL, "board_id_hwlevel = %d,%s\n", hwlevel, "customized_get_rf_id");
	return (unsigned int)hwlevel;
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
