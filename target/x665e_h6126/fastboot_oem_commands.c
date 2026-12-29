#include <debug.h>
#include <reg.h>
#include <string.h>
#include <stdlib.h>
#include <printf.h>
#include <target.h>
#include <platform/mt_typedefs.h>
#include <platform/mt_reg_base.h>
#include <platform/boot_mode.h>
#include <platform/mt_leds.h>
#include <platform/mt_rtc.h>
#include <platform/mtk_wdt.h>
#include <platform/mt_gpt.h>
#include <dev/udc.h>
#ifdef SAMSUNG_ODIN_SUPPORT
#ifdef MTK_PARTITION_COMMON
#include <env.h>
#else
#include <platform/env.h>
#endif
#endif
#ifdef MTK_TPD_SUPPORT
#include <dev/tpd.h>
#endif

extern void fastboot_register(const char *prefix,
			      void (*handle)(const char *arg, void *data, unsigned sz),
			      unsigned allowed_when_security_on,
			      unsigned forbidden_when_lock_on);
extern void fastboot_info(const char *reason);
extern void fastboot_okay(const char *info);
extern void fastboot_fail(const char *reason);
extern int get_bat_volt(int times);
extern unsigned get_unlocked_status(void);
extern kal_bool pmic_chrdet_status(void);

static int fb_bat_pct(int mv)
{
	if (mv <= 3400)
		return 0;
	if (mv >= 4300)
		return 100;
	return ((mv - 3400) * 100) / 900;
}

static u32 fb_ram_mb(void)
{
	u64 total = 0;
	u32 i;

	if (!g_boot_arg)
		return 0;
	for (i = 0; i < g_boot_arg->dram_rank_num && i < 4; i++)
		total += g_boot_arg->dram_rank_size[i];
	return (u32)(total >> 20);
}

static void cmd_oem_novalk_info(const char *arg, void *data, unsigned sz)
{
	char msg[60];
	int mv = get_bat_volt(1);
	u32 ram = fb_ram_mb();

	(void)arg;
	(void)data;
	(void)sz;

	fastboot_info("NovaLK 3.0 - Infinix Hot 12i (X665E)");
	fastboot_info("Author: Melek Saidani");
	snprintf(msg, sizeof(msg), "SoC: MT6765 HW=0x%04X SW=0x%04X",
		 mt_get_chip_hw_ver(), mt_get_chip_sw_ver());
	fastboot_info(msg);
	snprintf(msg, sizeof(msg), "RAM: %u MB  State: %s",
		 (unsigned)ram, get_unlocked_status() ? "UNLOCKED" : "LOCKED");
	fastboot_info(msg);
	snprintf(msg, sizeof(msg), "Battery: %d mV (%d%%) Charger: %s",
		 mv, fb_bat_pct(mv),
		 pmic_chrdet_status() == KAL_TRUE ? "ON" : "OFF");
	fastboot_info(msg);
#ifdef MTK_TPD_SUPPORT
	snprintf(msg, sizeof(msg), "Touch: %s (%s)",
		 tpd_available() ? tpd_name() : "NONE",
		 tpd_available() ? "READY" : "OFFLINE");
	fastboot_info(msg);
#endif
	snprintf(msg, sizeof(msg), "Backlight: %d%%", novalk_backlight_get_percent());
	fastboot_info(msg);
	fastboot_okay("");
}

static void cmd_oem_novalk_battery(const char *arg, void *data, unsigned sz)
{
	char msg[60];
	int mv = get_bat_volt(1);

	(void)arg;
	(void)data;
	(void)sz;

	snprintf(msg, sizeof(msg), "voltage=%dmV percent=%d%% charger=%s",
		 mv, fb_bat_pct(mv),
		 pmic_chrdet_status() == KAL_TRUE ? "connected" : "none");
	fastboot_info(msg);
	fastboot_okay("");
}

static void cmd_oem_novalk_backlight(const char *arg, void *data, unsigned sz)
{
	char msg[48];
	int pct;

	(void)data;
	(void)sz;

	while (arg && *arg == ' ')
		arg++;
	if (!arg || !*arg) {
		snprintf(msg, sizeof(msg), "backlight=%d%%",
			 novalk_backlight_get_percent());
		fastboot_info(msg);
		fastboot_okay("");
		return;
	}

	pct = atoi(arg);
	if (pct < 10 || pct > 100) {
		fastboot_fail("range must be 10..100");
		return;
	}
	novalk_backlight_set_percent(pct);
	snprintf(msg, sizeof(msg), "backlight set to %d%%", pct);
	fastboot_info(msg);
	fastboot_okay("");
}

static void cmd_oem_novalk_reboot_menu(const char *arg, void *data, unsigned sz)
{
	(void)arg;
	(void)data;
	(void)sz;

	fastboot_okay("");
	udc_stop();
	mdelay(300);
	Set_Clr_RTC_PDN1_bit13(false);
	Set_RTC_Recovery_Mode(false);
	mtk_arch_reset(1);
}

#ifdef SAMSUNG_ODIN_SUPPORT
static void cmd_oem_novalk_download(const char *arg, void *data, unsigned sz)
{
	(void)arg;
	(void)data;
	(void)sz;

	fastboot_okay("");
	udc_stop();
	mdelay(300);
	Set_Clr_RTC_PDN1_bit13(false);
	Set_RTC_Recovery_Mode(false);
	set_env("reboot_download_flag", "odin");
	mtk_arch_reset(1);
}
#endif

void fastboot_oem_register(void)
{
	fastboot_register("oem novalk-info", cmd_oem_novalk_info, TRUE, FALSE);
	fastboot_register("oem battery", cmd_oem_novalk_battery, TRUE, FALSE);
	fastboot_register("oem backlight", cmd_oem_novalk_backlight, TRUE, FALSE);
	fastboot_register("oem reboot-menu", cmd_oem_novalk_reboot_menu, TRUE, FALSE);
#ifdef SAMSUNG_ODIN_SUPPORT
	fastboot_register("oem download", cmd_oem_novalk_download, TRUE, FALSE);
#endif
}
