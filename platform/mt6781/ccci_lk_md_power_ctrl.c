/* Copyright Statement:
*
* This software/firmware and related documentation ("MediaTek Software") are
* protected under relevant copyright laws. The information contained herein
* is confidential and proprietary to MediaTek Inc. and/or its licensors.
* Without the prior written permission of MediaTek inc. and/or its licensors,
* any reproduction, modification, use or disclosure of MediaTek Software,
* and information contained herein, in whole or in part, shall be strictly prohibited.
*/
#include <platform/upmu_hw.h>
#include <platform/sec_devinfo.h>
#include <platform/spm.h>
#include <debug.h>
#include <boot_mode.h>

#define STA_POWER_DOWN  0
#define STA_POWER_ON    1

#define MD1_BOOT_VECTOR_EN   (0x20000024)
#define SLEEP_BASE_MD_SRCKEN (SLEEP_BASE + 0x08)
#define MD_SRCLKEN_O1_EN     (0x1 << 21)

static void md_power_off(void)
{
	unsigned int val;

	val = get_devinfo_with_index(3);
	if ((val & (0x1 << 0)) == 0)
		spm_mtcmos_ctrl_md1(STA_POWER_DOWN);
	else
		dprintf(CRITICAL, "[ccci-off]md1 effused,no need power off\n");
}

static int load_md_image = -1;

void load_success_notify(int error_no)
{
	load_md_image = 0;
	dprintf(CRITICAL, "[ccci-on]load_md_image = %d\n", load_md_image);
}

static void md_power_on(void)
{
	unsigned int reg_value;

	dprintf(CRITICAL, "no need MD srcclkena setting\n");

	DRV_WriteReg32(SLEEP_BASE, (0xB16 << 16) | 0x1);

	reg_value = DRV_Reg32(SLEEP_BASE_MD_SRCKEN);
	reg_value |= MD_SRCLKEN_O1_EN;
	DRV_WriteReg32(SLEEP_BASE_MD_SRCKEN, reg_value);
	dprintf(CRITICAL, "[srclken_o1_on] md_srclkena done!\n");

	spm_mtcmos_ctrl_md1(STA_POWER_ON);
	dprintf(CRITICAL, "MD1 MTCMOS power on done!\n");

	DRV_WriteReg32(MD1_BOOT_VECTOR_EN, 1);
	dprintf(CRITICAL, "DUMMY_AP_MODE:Trigger MD run\n");
	DRV_WriteReg32(MD1_BOOT_VECTOR_EN, 1);
}

int md_power_control(BOOTMODE mode)
{
	int power_off = (mode == RECOVERY_BOOT);

#if defined(MTK_KERNEL_POWER_OFF_CHARGING) || defined(MTK_CHARGER_NEW_ARCH)
	if (mode == KERNEL_POWER_OFF_CHARGING_BOOT ||
	    mode == LOW_POWER_OFF_CHARGING_BOOT)
		power_off = 1;
#endif

	if (!power_off && load_md_image == 0) {
#if !defined(MACH_FPGA)
		md_power_on();
#endif
	} else {
#if !defined(NO_MD_POWER_DOWN)
		md_power_off();
#endif
	}

	return 0;
}
