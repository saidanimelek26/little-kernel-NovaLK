#include <platform/mt_typedefs.h>
#include <platform/errno.h>
#include <platform/mt_i2c.h>
#include <platform/mt_pmic.h>
#include <platform/boot_mode.h>
#include <printf.h>
#include "bq2589x.h"
#include "mtk_charger_intf.h"

#define BQ2589X_I2C_BUS			I2C5
#define BQ2589X_SLAVE_ADDR		0x6A

#define BQ2589X_REG_00			0x00
#define BQ2589X_REG_02			0x02
#define BQ2589X_REG_03			0x03
#define BQ2589X_REG_04			0x04
#define BQ2589X_REG_05			0x05
#define BQ2589X_REG_06			0x06
#define BQ2589X_REG_07			0x07
#define BQ2589X_REG_0B			0x0B
#define BQ2589X_REG_0D			0x0D
#define BQ2589X_REG_14			0x14
#define BQ2589X_REG_NUM			21

#define BQ2589X_ENILIM_MASK		0x40
#define BQ2589X_IINLIM_MASK		0x3F
#define BQ2589X_IINLIM_BASE		100
#define BQ2589X_IINLIM_LSB		50

#define BQ2589X_MAXC_EN_MASK		0x04
#define BQ2589X_FORCE_DPDM_MASK		0x02

#define BQ2589X_WDT_RESET_MASK		0x40
#define BQ2589X_CHG_CONFIG_MASK		0x10

#define BQ2589X_ICHG_MASK		0x7F
#define BQ2589X_ICHG_LSB		64

#define BQ2589X_IPRECHG_MASK		0xF0
#define BQ2589X_IPRECHG_SHIFT		4
#define BQ2589X_IPRECHG_BASE		64
#define BQ2589X_IPRECHG_LSB		64

#define BQ2589X_VREG_MASK		0xFC
#define BQ2589X_VREG_SHIFT		2
#define BQ2589X_VREG_BASE		3840
#define BQ2589X_VREG_LSB		16

#define BQ2589X_EN_TERM_MASK		0x80
#define BQ2589X_WDT_MASK		0x30
#define BQ2589X_WDT_40S			0x10

#define BQ2589X_VBUS_STAT_SHIFT		5

#define BQ2589X_VINDPM_MASK		0x7F
#define BQ2589X_VINDPM_BASE		2600
#define BQ2589X_VINDPM_LSB		100

#define BQ2589X_REG_RST_MASK		0x80
#define BQ2589X_PN_SHIFT		3
#define BQ2589X_PN_MASK			0x07
#define BQ2589X_REV_MASK		0x03

struct bq2589x_chip {
	struct mtk_charger_info mchr_info;
	struct mt_i2c_t i2c;
	u32 vreg;
	u32 ichg;
	u32 mivr;
	u32 aicr;
	u32 iprechg;
	u8 pn;
	u8 rev;
};

static int bq2589x_read_byte(struct bq2589x_chip *chip, u8 reg, u8 *data)
{
	u8 buf = reg;
	int ret;

	ret = i2c_write_read(&chip->i2c, &buf, 1, 1);
	if (ret != I2C_OK) {
		dprintf(CRITICAL, "%s: I2CR[0x%02X] failed, code = %d\n",
			__func__, reg, ret);
		return ret;
	}
	*data = buf;
	return 0;
}

static int bq2589x_write_byte(struct bq2589x_chip *chip, u8 reg, u8 data)
{
	u8 buf[2] = {reg, data};
	int ret;

	ret = i2c_write(&chip->i2c, buf, 2);
	if (ret != I2C_OK)
		dprintf(CRITICAL, "%s: I2CW[0x%02X]=0x%02X failed, code = %d\n",
			__func__, reg, data, ret);
	return ret;
}

static int bq2589x_update_bits(struct bq2589x_chip *chip, u8 reg, u8 mask, u8 val)
{
	u8 tmp = 0;
	int ret;

	ret = bq2589x_read_byte(chip, reg, &tmp);
	if (ret < 0)
		return ret;

	tmp &= ~mask;
	tmp |= (val & mask);
	return bq2589x_write_byte(chip, reg, tmp);
}

static int bq2589x_dump_register(struct mtk_charger_info *mchr_info)
{
	struct bq2589x_chip *chip = (struct bq2589x_chip *)mchr_info;
	u8 reg, val = 0;
	int ret = 0;

	for (reg = 0; reg < BQ2589X_REG_NUM; reg++) {
		ret = bq2589x_read_byte(chip, reg, &val);
		if (ret == 0)
			dprintf(INFO, "%s: Reg[%02X] = 0x%02X\n", __func__, reg, val);
	}
	return ret;
}

static int bq2589x_enable_charging(struct mtk_charger_info *mchr_info, bool en)
{
	struct bq2589x_chip *chip = (struct bq2589x_chip *)mchr_info;

	return bq2589x_update_bits(chip, BQ2589X_REG_03, BQ2589X_CHG_CONFIG_MASK,
				   en ? BQ2589X_CHG_CONFIG_MASK : 0);
}

static int bq2589x_get_ichg(struct mtk_charger_info *mchr_info, unsigned int *ichg)
{
	struct bq2589x_chip *chip = (struct bq2589x_chip *)mchr_info;
	u8 val = 0;
	int ret;

	ret = bq2589x_read_byte(chip, BQ2589X_REG_04, &val);
	if (ret < 0)
		return ret;

	*ichg = (unsigned int)(val & BQ2589X_ICHG_MASK) * BQ2589X_ICHG_LSB;
	return 0;
}

static int bq2589x_set_ichg(struct mtk_charger_info *mchr_info, unsigned int ichg)
{
	struct bq2589x_chip *chip = (struct bq2589x_chip *)mchr_info;
	u8 regval;

	if (ichg >= 10000)
		ichg /= 1000;
	regval = (u8)(ichg / BQ2589X_ICHG_LSB);
	return bq2589x_update_bits(chip, BQ2589X_REG_04, BQ2589X_ICHG_MASK, regval);
}

static int bq2589x_get_aicr(struct mtk_charger_info *mchr_info, unsigned int *aicr)
{
	struct bq2589x_chip *chip = (struct bq2589x_chip *)mchr_info;
	u8 val = 0;
	int ret;

	ret = bq2589x_read_byte(chip, BQ2589X_REG_00, &val);
	if (ret < 0)
		return ret;

	*aicr = BQ2589X_IINLIM_BASE +
		(unsigned int)(val & BQ2589X_IINLIM_MASK) * BQ2589X_IINLIM_LSB;
	return 0;
}

static int bq2589x_set_aicr(struct mtk_charger_info *mchr_info, unsigned int aicr)
{
	struct bq2589x_chip *chip = (struct bq2589x_chip *)mchr_info;
	u8 regval;

	if (aicr >= 10000)
		aicr /= 1000;
	if (aicr <= BQ2589X_IINLIM_BASE)
		regval = 0;
	else
		regval = (u8)((aicr - BQ2589X_IINLIM_BASE) / BQ2589X_IINLIM_LSB);

	return bq2589x_update_bits(chip, BQ2589X_REG_00, BQ2589X_IINLIM_MASK, regval);
}

static int bq2589x_set_mivr(struct mtk_charger_info *mchr_info, unsigned int mivr)
{
	struct bq2589x_chip *chip = (struct bq2589x_chip *)mchr_info;
	u8 regval;

	if (mivr >= 100000)
		mivr /= 1000;
	if (mivr <= BQ2589X_VINDPM_BASE)
		regval = 0;
	else
		regval = (u8)((mivr - BQ2589X_VINDPM_BASE) / BQ2589X_VINDPM_LSB);

	return bq2589x_update_bits(chip, BQ2589X_REG_0D, BQ2589X_VINDPM_MASK, regval);
}

static int bq2589x_set_vreg(struct bq2589x_chip *chip, u32 vreg_mv)
{
	u8 regval;

	if (vreg_mv <= BQ2589X_VREG_BASE)
		regval = 0;
	else
		regval = (u8)(((vreg_mv - BQ2589X_VREG_BASE) / BQ2589X_VREG_LSB)
			      << BQ2589X_VREG_SHIFT);

	return bq2589x_update_bits(chip, BQ2589X_REG_06, BQ2589X_VREG_MASK, regval);
}

static int bq2589x_set_iprechg(struct bq2589x_chip *chip, u32 iprechg_ma)
{
	u8 regval;

	if (iprechg_ma <= BQ2589X_IPRECHG_BASE)
		regval = 0;
	else
		regval = (u8)(((iprechg_ma - BQ2589X_IPRECHG_BASE) / BQ2589X_IPRECHG_LSB)
			      << BQ2589X_IPRECHG_SHIFT);

	return bq2589x_update_bits(chip, BQ2589X_REG_05, BQ2589X_IPRECHG_MASK, regval);
}

static int bq2589x_enable_wdt(struct mtk_charger_info *mchr_info, bool en)
{
	struct bq2589x_chip *chip = (struct bq2589x_chip *)mchr_info;

	return bq2589x_update_bits(chip, BQ2589X_REG_07, BQ2589X_WDT_MASK,
				   en ? BQ2589X_WDT_40S : 0);
}

static int bq2589x_reset_wdt(struct mtk_charger_info *mchr_info)
{
	struct bq2589x_chip *chip = (struct bq2589x_chip *)mchr_info;

	return bq2589x_update_bits(chip, BQ2589X_REG_03, BQ2589X_WDT_RESET_MASK,
				   BQ2589X_WDT_RESET_MASK);
}

static int bq2589x_sw_reset(struct mtk_charger_info *mchr_info)
{
	struct bq2589x_chip *chip = (struct bq2589x_chip *)mchr_info;

	return bq2589x_update_bits(chip, BQ2589X_REG_14, BQ2589X_REG_RST_MASK,
				   BQ2589X_REG_RST_MASK);
}

static void bq2589x_update_vbus_stat(struct bq2589x_chip *chip)
{
	static const CHARGER_TYPE vbus_map[6] = {
		STANDARD_HOST,
		CHARGING_HOST,
		STANDARD_CHARGER,
		STANDARD_CHARGER,
		NONSTANDARD_CHARGER,
		NONSTANDARD_CHARGER,
	};
	u8 val = 0;
	u8 stat;

	if (bq2589x_read_byte(chip, BQ2589X_REG_0B, &val) < 0)
		return;

	stat = val >> BQ2589X_VBUS_STAT_SHIFT;
	if (g_boot_arg && stat >= 1 && stat <= 6)
		g_boot_arg->charger_type = vbus_map[stat - 1];
}

static const struct mtk_charger_ops bq2589x_mchr_ops = {
	.dump_register = bq2589x_dump_register,
	.enable_charging = bq2589x_enable_charging,
	.get_ichg = bq2589x_get_ichg,
	.set_ichg = bq2589x_set_ichg,
	.get_aicr = bq2589x_get_aicr,
	.set_aicr = bq2589x_set_aicr,
	.set_mivr = bq2589x_set_mivr,
	.enable_wdt = bq2589x_enable_wdt,
	.reset_wdt = bq2589x_reset_wdt,
	.sw_reset = bq2589x_sw_reset,
};

static struct bq2589x_chip g_bq2589x = {
	.mchr_info = {
		.name = "primary_charger",
		.alias_name = "bq2589x",
		.device_id = 0xFF,
		.mchr_ops = &bq2589x_mchr_ops,
	},
	.i2c = {
		.id = BQ2589X_I2C_BUS,
		.addr = BQ2589X_SLAVE_ADDR,
		.mode = FS_MODE,
		.speed = 400,
	},
	.vreg = 4450,
	.ichg = 500,
	.mivr = 4500,
	.aicr = 100,
	.iprechg = 250,
};

int bq2589x_probe(void)
{
	u8 val = 0;
	int ret;

	ret = bq2589x_read_byte(&g_bq2589x, BQ2589X_REG_14, &val);
	if (ret < 0)
		return ret;

	g_bq2589x.pn = (val >> BQ2589X_PN_SHIFT) & BQ2589X_PN_MASK;
	g_bq2589x.rev = val & BQ2589X_REV_MASK;
	g_bq2589x.mchr_info.device_id = g_bq2589x.rev;

	dprintf(INFO, "[bq2589x] PN:%u rev:%u\n", g_bq2589x.pn, g_bq2589x.rev);

	bq2589x_set_vreg(&g_bq2589x, g_bq2589x.vreg);
	bq2589x_set_ichg(&g_bq2589x.mchr_info, g_bq2589x.ichg);
	bq2589x_set_aicr(&g_bq2589x.mchr_info, g_bq2589x.aicr);
	bq2589x_set_mivr(&g_bq2589x.mchr_info, g_bq2589x.mivr);
	bq2589x_set_iprechg(&g_bq2589x, g_bq2589x.iprechg);
	bq2589x_update_bits(&g_bq2589x, BQ2589X_REG_07, BQ2589X_EN_TERM_MASK,
			    BQ2589X_EN_TERM_MASK);
	bq2589x_update_bits(&g_bq2589x, BQ2589X_REG_07, BQ2589X_WDT_MASK, 0);
	bq2589x_update_bits(&g_bq2589x, BQ2589X_REG_02, BQ2589X_MAXC_EN_MASK, 0);
	bq2589x_update_bits(&g_bq2589x, BQ2589X_REG_00, BQ2589X_ENILIM_MASK, 0);

	ret = mtk_charger_set_info(&g_bq2589x.mchr_info);
	if (ret < 0)
		return ret;

	bq2589x_update_vbus_stat(&g_bq2589x);
	return 0;
}
