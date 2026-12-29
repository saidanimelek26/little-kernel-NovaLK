#include <sys/types.h>
#include <platform/mt_typedefs.h>
#include <platform/timer.h>
#include <platform/mt_pmic.h>
#include <platform/upmu_common.h>
#include <platform/errno.h>
#include <printf.h>
#include <string.h>
#include "mtk_charger.h"
#include "mtk_charger_intf.h"
#include "mt6357_pulse_charger.h"

static int mt_charger_enable_charging(struct mtk_charger_info *mchr_info,
				      bool enable);
static int mt_charger_get_ichg(struct mtk_charger_info *mchr_info,
			       unsigned int *ichg);
static int mt_charger_set_ichg(struct mtk_charger_info *mchr_info,
			       unsigned int ichg);
static int mt6357_enable_wdt(struct mtk_charger_info *mchr_info, bool en);

static int mt6357_enable_wdt(struct mtk_charger_info *mchr_info, bool en)
{
	dprintf(INFO, "%s: en = %d\n", __func__, en);

	pmic_set_register_value(PMIC_RG_CHRWDT_TD, 3);
	pmic_set_register_value(PMIC_RG_CHRWDT_WR, 1);
	pmic_set_register_value(PMIC_RG_INT_EN_WATCHDOG, 1);
	pmic_set_register_value(PMIC_RG_CHRWDT_EN, en);

	return 0;
}

static int mt_charger_enable_charging(struct mtk_charger_info *mchr_info,
				      bool enable)
{
	pmic_set_register_value(PMIC_RG_USBDL_RST, 1);
	pmic_set_register_value(PMIC_RG_BC11_RST, 1);

	if (!enable) {
		pmic_set_register_value(PMIC_RG_CS_VTH, 0xe);
		mdelay(20);
	}

	pmic_set_register_value(PMIC_RG_CSDAC_EN, enable);
	pmic_set_register_value(PMIC_RG_CHR_EN, enable);
	pmic_set_register_value(PMIC_RG_CSDAC_MODE, 1);
	pmic_set_register_value(PMIC_RG_CSDAC_EN, 1);

	return 0;
}

static int mt_charger_get_ichg(struct mtk_charger_info *mchr_info,
			       unsigned int *ichg)
{
	*ichg = pmic_get_register_value(PMIC_RG_CS_VTH) & 0xff;
	dprintf(INFO, "%s: ichg = %d\n", __func__, *ichg);

	return 0;
}

static int mt_charger_set_ichg(struct mtk_charger_info *mchr_info,
			       unsigned int ichg)
{
	unsigned int val = (ichg * 33) / 56;
	unsigned int reg_ichg;

	dprintf(INFO, "mt_charger_set_ichg2 ichg=%d\n", val);

	if (val < 200)
		reg_ichg = 0xf;
	else if (val < 300)
		reg_ichg = 0xe;
	else if (val < 450)
		reg_ichg = 0xd;
	else if (val < 550)
		reg_ichg = 0xc;
	else if (val < 650)
		reg_ichg = 0xb;
	else if (val < 700)
		reg_ichg = 0xa;
	else if (val < 800)
		reg_ichg = 0x9;
	else if (val < 900)
		reg_ichg = 0x8;
	else if (val < 1000)
		reg_ichg = 0x7;
	else if (val < 1100)
		reg_ichg = 0x6;
	else if (val < 1200)
		reg_ichg = 0x5;
	else
		reg_ichg = 4;

	dprintf(INFO, "%s: ichg = %d reg_ichg=%d\n", __func__, val, reg_ichg);
	pmic_set_register_value(PMIC_RG_CS_VTH, reg_ichg);

	return 0;
}

static int mt6357_set_battery_voreg(unsigned int voreg)
{
	unsigned int reg_vchg = 0;

	dprintf(INFO, "%s: vchg = %d reg_vchg=%d\n", __func__, voreg,
		reg_vchg);
	pmic_set_register_value(PMIC_RG_VBAT_CV_VTH, reg_vchg);
	pmic_set_register_value(PMIC_RG_VBAT_CV_EN, 1);

	return 0;
}

static struct mtk_charger_ops mt6357_mchr_ops = {
	.enable_charging = mt_charger_enable_charging,
	.get_ichg = mt_charger_get_ichg,
	.set_ichg = mt_charger_set_ichg,
	.enable_wdt = mt6357_enable_wdt,
};

static struct mtk_charger_info g_mt6357_chg_info = {
	.name = "primary_charger",
	.alias_name = NULL,
	.device_id = 0xff,
	.mchr_ops = &mt6357_mchr_ops,
};

static int mt6357_chg_init_setting(void)
{
	int ret;

	dprintf(INFO, "%s: starts\n", __func__);
	dprintf(INFO, "[chr_debug]6357_wdt test");
	mt6357_enable_wdt(&g_mt6357_chg_info, true);
	mt_charger_enable_charging(&g_mt6357_chg_info, true);

	ret = mt_charger_set_ichg(&g_mt6357_chg_info, 0x208);
	if (ret < 0)
		dprintf(INFO, "%s: set ichg failed\n", __func__);

	mt6357_set_battery_voreg(0x1130);
	mtk_charger_set_info(&g_mt6357_chg_info);

	return 0;
}

int mt6357_chg_probe(void)
{
	return mt6357_chg_init_setting();
}
