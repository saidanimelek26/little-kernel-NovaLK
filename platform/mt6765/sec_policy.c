/* Copyright Statement:
 *
 * This software/firmware and related documentation ("MediaTek Software") are
 * protected under relevant copyright laws. The information contained herein
 * is confidential and proprietary to MediaTek Inc. and/or its licensors.
 * Without the prior written permission of MediaTek inc. and/or its licensors,
 * any reproduction, modification, use or disclosure of MediaTek Software,
 * and information contained herein, in whole or in part, shall be strictly prohibited.
 */
/* MediaTek Inc. (C) 2015. All rights reserved.
 *
 * BY OPENING THIS FILE, RECEIVER HEREBY UNEQUIVOCALLY ACKNOWLEDGES AND AGREES
 * THAT THE SOFTWARE/FIRMWARE AND ITS DOCUMENTATIONS ("MEDIATEK SOFTWARE")
 * RECEIVED FROM MEDIATEK AND/OR ITS REPRESENTATIVES ARE PROVIDED TO RECEIVER ON
 * AN "AS-IS" BASIS ONLY. MEDIATEK EXPRESSLY DISCLAIMS ANY AND ALL WARRANTIES,
 * EXPRESS OR IMPLIED, INCLUDING BUT NOT LIMITED TO THE IMPLIED WARRANTIES OF
 * MERCHANTABILITY, FITNESS FOR A PARTICULAR PURPOSE OR NONINFRINGEMENT.
 * NEITHER DOES MEDIATEK PROVIDE ANY WARRANTY WHATSOEVER WITH RESPECT TO THE
 * SOFTWARE OF ANY THIRD PARTY WHICH MAY BE USED BY, INCORPORATED IN, OR
 * SUPPLIED WITH THE MEDIATEK SOFTWARE, AND RECEIVER AGREES TO LOOK ONLY TO SUCH
 * THIRD PARTY FOR ANY WARRANTY CLAIM RELATING THERETO. RECEIVER EXPRESSLY ACKNOWLEDGES
 * THAT IT IS RECEIVER'S SOLE RESPONSIBILITY TO OBTAIN FROM ANY THIRD PARTY ALL PROPER LICENSES
 * CONTAINED IN MEDIATEK SOFTWARE. MEDIATEK SHALL ALSO NOT BE RESPONSIBLE FOR ANY MEDIATEK
 * SOFTWARE RELEASES MADE TO RECEIVER'S SPECIFICATION OR TO CONFORM TO A PARTICULAR
 * STANDARD OR OPEN FORUM. RECEIVER'S SOLE AND EXCLUSIVE REMEDY AND MEDIATEK'S ENTIRE AND
 * CUMULATIVE LIABILITY WITH RESPECT TO THE MEDIATEK SOFTWARE RELEASED HEREUNDER WILL BE,
 * AT MEDIATEK'S OPTION, TO REVISE OR REPLACE THE MEDIATEK SOFTWARE AT ISSUE,
 * OR REFUND ANY SOFTWARE LICENSE FEES OR SERVICE CHARGE PAID BY RECEIVER TO
 * MEDIATEK FOR SUCH MEDIATEK SOFTWARE AT ISSUE.
 */

#include <debug.h>
#include <stdlib.h>
#include <string.h>
#include <lock_state.h>
#include <platform/boot_mode.h>
#include <platform/verified_boot.h>
#include <platform/sec_policy.h>
#include <verified_boot_common.h>

/* RPMB helpers from the storage and crypto layers. */
extern int mmc_rpmb_read_data(unsigned int blkAddr, unsigned int *buf,
			      unsigned int bufLen);
extern int mmc_rpmb_write_data(unsigned int blkAddr, unsigned int *buf,
			       unsigned int bufLen);
extern int sha256(unsigned char *data, unsigned long data_len,
		  unsigned char *output_hash);

#define SHA256_HASH_SZ (32)

unsigned char g_binding_hash[SHA256_HASH_SZ] = {0};

struct policy_part_map g_policy_map[] = {
	{0,                 "default",     0, 0, 0, DEFAULT_SEC_POLICY_1, DEFAULT_SEC_POLICY_2, DEFAULT_SEC_POLICY_3, DEFAULT_SEC_POLICY_4, 0},
	{PL_SW_ID,          "preloader",   0, 0, 0, PL_SEC_POLICY_1, PL_SEC_POLICY_2, PL_SEC_POLICY_3, PL_SEC_POLICY_4, PL_BINDING_HASH},
	{LK_SW_ID,          "lk",          0, 0, 0, LK_SEC_POLICY_1, LK_SEC_POLICY_2, LK_SEC_POLICY_3, LK_SEC_POLICY_4, LK_BINDING_HASH},
	{LOGO_SW_ID,        "logo",        0, 0, 0, LOGO_SEC_POLICY_1, LOGO_SEC_POLICY_2, LOGO_SEC_POLICY_3, LOGO_SEC_POLICY_4, LOGO_BINDING_HASH},
	{BOOT_SW_ID,        "boot",        0, 0, 0, BOOT_SEC_POLICY_1, BOOT_SEC_POLICY_2, BOOT_SEC_POLICY_3, BOOT_SEC_POLICY_4, BOOT_BINDING_HASH},
	{RECOVERY_SW_ID,    "recovery",    0, 0, 0, RECOVERY_SEC_POLICY_1, RECOVERY_SEC_POLICY_2, RECOVERY_SEC_POLICY_3, RECOVERY_SEC_POLICY_4, RECOVERY_BINDING_HASH},
	{SYSTEM_SW_ID,      "system",      0, 0, 0, SYSTEM_SEC_POLICY_1, SYSTEM_SEC_POLICY_2, SYSTEM_SEC_POLICY_3, SYSTEM_SEC_POLICY_4, SYSTEM_BINDING_HASH},
	{TEE1_SW_ID,        "tee1",        0, 0, 0, TEE1_SEC_POLICY_1, TEE1_SEC_POLICY_2, TEE1_SEC_POLICY_3, TEE1_SEC_POLICY_4, TEE1_BINDING_HASH},
	{TEE2_SW_ID,        "tee2",        0, 0, 0, TEE2_SEC_POLICY_1, TEE2_SEC_POLICY_2, TEE2_SEC_POLICY_3, TEE2_SEC_POLICY_4, TEE2_BINDING_HASH},
	{OEMKEYSTORE_SW_ID, "oemkeystore", 0, 0, 0, OEMKEYSTORE_SEC_POLICY_1, OEMKEYSTORE_SEC_POLICY_2, OEMKEYSTORE_SEC_POLICY_3, OEMKEYSTORE_SEC_POLICY_4, OEMKEYSTORE_BINDING_HASH},
	{KEYSTORE_SW_ID,    "keystore",    0, 0, 0, KEYSTORE_SEC_POLICY_1, KEYSTORE_SEC_POLICY_2, KEYSTORE_SEC_POLICY_3, KEYSTORE_SEC_POLICY_4, KEYSTORE_BINDING_HASH},
	{USERDATA_SW_ID,    "userdata",    0, 0, 0, USERDATA_SEC_POLICY_1, USERDATA_SEC_POLICY_2, USERDATA_SEC_POLICY_3, USERDATA_SEC_POLICY_4, USERDATA_BINDING_HASH},
	{MD1IMG_SW_ID,      "md1img",      0, 0, 0, MD1IMG_SEC_POLICY_1, MD1IMG_SEC_POLICY_2, MD1IMG_SEC_POLICY_3, MD1IMG_SEC_POLICY_4, MD1IMG_BINDING_HASH},
	{MD1DSP_SW_ID,      "md1dsp",      0, 0, 0, MD1DSP_SEC_POLICY_1, MD1DSP_SEC_POLICY_2, MD1DSP_SEC_POLICY_3, MD1DSP_SEC_POLICY_4, MD1DSP_BINDING_HASH},
	{MD1ARM7_SW_ID,     "md1arm7",     0, 0, 0, MD1ARM7_SEC_POLICY_1, MD1ARM7_SEC_POLICY_2, MD1ARM7_SEC_POLICY_3, MD1ARM7_SEC_POLICY_4, MD1ARM7_BINDING_HASH},
	{MD3IMG_SW_ID,      "md3img",      0, 0, 0, MD3IMG_SEC_POLICY_1, MD3IMG_SEC_POLICY_2, MD3IMG_SEC_POLICY_3, MD3IMG_SEC_POLICY_4, MD3IMG_BINDING_HASH},	
	{SCP1_SW_ID,        "scp1",      0, 0, 0, SCP1_SEC_POLICY_1, SCP1_SEC_POLICY_2, SCP1_SEC_POLICY_3, SCP1_SEC_POLICY_4, SCP1_BINDING_HASH},
	{SCP2_SW_ID,        "scp2",      0, 0, 0, SCP2_SEC_POLICY_1, SCP2_SEC_POLICY_2, SCP2_SEC_POLICY_3, SCP2_SEC_POLICY_4, SCP2_BINDING_HASH},
	{DTBO_SW_ID,        "dtbo",      0, 0, 0, DTBO_SEC_POLICY_1, DTBO_SEC_POLICY_2, DTBO_SEC_POLICY_3, DTBO_SEC_POLICY_4, DTBO_BINDING_HASH},
	/*Custom img*/
	{0, CUST1_IMG_NAME, 0, 0, 0, CUST1_SEC_POLICY_1, CUST1_SEC_POLICY_2, CUST1_SEC_POLICY_3, CUST1_SEC_POLICY_4 , CUST1_BINDING_HASH},
	{0, CUST2_IMG_NAME, 0, 0, 0, CUST2_SEC_POLICY_1, CUST2_SEC_POLICY_2, CUST2_SEC_POLICY_3, CUST2_SEC_POLICY_4 , CUST2_BINDING_HASH},
	/*End of array*/
	{0, "NULL", "NULL", "NULL", "NULL", 0 , 0, 0, 0, 0},
};

unsigned int get_policy_entry_idx(const char *part_name)
{
	unsigned int i = 0;
	unsigned int num_of_entries = sizeof(g_policy_map)/sizeof(struct policy_part_map);

	while (i < num_of_entries) {
		if (0 == strcmp(part_name, g_policy_map[i].part_name1))
			break;
		else if (0 == strcmp(part_name, g_policy_map[i].part_name2))
			break;
		else if (0 == strcmp(part_name, g_policy_map[i].part_name3))
			break;
		else if (0 == strcmp(part_name, g_policy_map[i].part_name4))
			break;
		i++;
	}

	if (i == num_of_entries) {
		dprintf(CRITICAL, "[SEC_POLICY] reached the end, use default policy\n");
		i = 0;
	}

	return i;
}

static unsigned int get_default_lock_state(unsigned int *lock_state)
{
	unsigned int ret = 0;

	*lock_state = LKS_LOCK;

	return ret;
}

static unsigned int get_sec_state(unsigned int *sboot_state, unsigned int *lock_state)
{
	unsigned int ret = 0;
	unsigned int default_lock_state = 0;

	ret = get_sboot_state(sboot_state);
	if (ret)
		*sboot_state = 0;

	ret = get_lock_state(lock_state);
	/* dont't process return value here */

	if ((LKS_DEFAULT == *lock_state) || (LKS_MP_DEFAULT == *lock_state)) {
		ret = get_default_lock_state(&default_lock_state);
		if (ret)
			*lock_state = LKS_LOCK;
		*lock_state = default_lock_state;
	} else if ((LKS_UNLOCK != *lock_state) && (LKS_LOCK != *lock_state))
        *lock_state = LKS_LOCK;

	dprintf(CRITICAL, "[SEC_POLICY] sboot_state = 0x%x\n", *sboot_state);
	if (!default_lock_state)
		dprintf(CRITICAL, "[SEC_POLICY] lock_state = 0x%x\n", *lock_state);
	else
		dprintf(CRITICAL, "[SEC_POLICY] lock_state(default) = 0x%x\n", *lock_state);

	return 0;
}

static char get_sec_policy(unsigned int policy_entry_idx)
{
	unsigned int sboot_state = 0;
	unsigned int lock_state = 0;
	unsigned char sec_policy = 0;
	unsigned int ret = 0;

	ret = get_sec_state(&sboot_state, &lock_state);
	if (ret) /* security policy not available */
		return 0;
	/* this API won't return error, so we don't process it here */

	if (sboot_state == 0 && lock_state == LKS_UNLOCK)
		sec_policy = g_policy_map[policy_entry_idx].sec_sbcdis_unlock_policy;
	else if (sboot_state == 0 && lock_state != LKS_UNLOCK)
		sec_policy = g_policy_map[policy_entry_idx].sec_sbcdis_lock_policy;
	else if (sboot_state == 1 && lock_state == LKS_UNLOCK)
		sec_policy = g_policy_map[policy_entry_idx].sec_sbcen_unlock_policy;
	else if (sboot_state == 1 && lock_state != LKS_UNLOCK)
		sec_policy = g_policy_map[policy_entry_idx].sec_sbcen_lock_policy;

	return sec_policy;
}

static unsigned char chr_to_hex(unsigned char input)
{
	unsigned char output = 0;
	if (input >= '0' && input <= '9')
		output = input - '0' + 0x0;
	if (input >= 'A' && input <= 'F')
		output = input - 'A' + 0xa;
	if (input >= 'a' && input <= 'f')
		output = input - 'a' + 0xa;

	return output;
}

unsigned char *get_binding_hash(unsigned int policy_entry_idx)
{
	unsigned int i = 0;

	if (!g_policy_map[policy_entry_idx].hash)
		return NULL;

	for (i = 0; i < SHA256_HASH_SZ; i++) {
		unsigned char chr0, chr1 = 0;
		chr0 = g_policy_map[policy_entry_idx].hash[i * 2];
		chr1 = g_policy_map[policy_entry_idx].hash[i * 2 + 1];
		g_binding_hash[i] = (chr_to_hex(chr0) << 4) | (chr_to_hex(chr1));
	}

	return g_binding_hash;
}

/* bypass hashbind: return 0, need hashbind: return 1 */
unsigned int get_hash_binding_policy(unsigned int policy_entry_idx)
{
	unsigned char sec_policy = 0;
	sec_policy = get_sec_policy(policy_entry_idx);

	if (HASH_BIND_BIT_SET(sec_policy))
		/* need hash bind */
		return 1;
	else
		/* skip hash bind */
		return 0;
}

/* bypass auth check: return 0, need auth check: return 1 */
unsigned int get_vfy_policy(unsigned int policy_entry_idx)
{
	unsigned char sec_policy = 0;
	sec_policy = get_sec_policy(policy_entry_idx);

	if (VFY_BIT_SET(sec_policy))
		/* need verify */
		return 1;
	else
		/* skip verify */
		return 0;
}

/* bypass dl check: return 0, need dl check: return 1 */
unsigned int get_dl_policy(unsigned int policy_entry_idx)
{
	unsigned char sec_policy = 0;
	sec_policy = get_sec_policy(policy_entry_idx);

	if (DL_FORBIDDEN_BIT_SET(sec_policy))
		/* dl is forbidden */
		return 1;
	else
		/* dl is permitted */
		return 0;
}

unsigned int get_sw_id(unsigned int policy_entry_idx)
{
	return g_policy_map[policy_entry_idx].sw_id;
}

unsigned int is_all_partition_writable(unsigned int *write_all_perm)
{
	unsigned int ret = 0;
	unsigned int i = 0;
	unsigned int num_of_entries = sizeof(g_policy_map)/sizeof(struct policy_part_map);

	*write_all_perm = 1;

	for (i = 0; i < num_of_entries; i++) {
		/* if any partition in the table is not writeable, then write/format
		without specifying partion name is not allowed */
		if (get_dl_policy(i)) {
			*write_all_perm = 0;
			break;
		}
	}

	return ret;
}

#if defined(MTK_EMMC_SUPPORT)
/*
 * Boot info in the RPMB partition (block 476, 1024 bytes).
 * Layout of the first 32 bytes, all u32 little endian:
 *   +0  preserved from the previous record
 *   +4  sboot_state
 *   +8  boot_mode
 *   +12 lock_state
 *   +16 lock_state after the default-lock substitution below
 *   +20 2 when booting into recovery (or mode 11), else 0
 *   +24 valid flag, always written as 1
 *   +28 cleared when +16 is 0 (except for mode 11)
 * The SHA256 of the first 992 bytes is stored at +992.  If the
 * stored hash does not match, the old record is discarded and a
 * fresh zeroed one is written instead.
 */
#define RPMB_BOOT_INFO_BLOCK	476
#define RPMB_BOOT_INFO_SIZE	1024
#define RPMB_BOOT_HASH_OFFSET	992

int g_rpmb_boot_info_ok;

static unsigned char *g_rpmb_boot_buf;

static int mode_uses_default_lock(void)
{
	switch (g_boot_mode) {
	case META_BOOT:
	case RECOVERY_BOOT:
	case SW_REBOOT:
	case ALARM_BOOT:
		return 1;
	default:
		return 0;
	}
}

int set_boot_info_to_rpmb(void)
{
	static unsigned char buf[RPMB_BOOT_INFO_SIZE];
	unsigned char hash[32];
	unsigned int sboot_state = 1;
	unsigned int lock_state = 1;
	unsigned int lock_field;
	unsigned int flag;
	unsigned int *rec = (unsigned int *)buf;
	int ret;

	ret = get_sboot_state(&sboot_state);
	if (ret)
		sboot_state = 1;
	ret = get_lock_state(&lock_state);
	if (ret) {
		lock_state = 1;
		lock_field = 1;
	} else {
		lock_field = lock_state;
	}

	dprintf(CRITICAL, "%s boot_mode:%d tmp_boot_mode:%d sboot_state:%d lock_state:%d\n",
		__func__, (int)g_boot_mode, (int)g_boot_mode, sboot_state, lock_field);

	if (sboot_state && lock_state) {
		if (g_boot_mode == META_BOOT)
			lock_field = g_boot_mode;
		else
			lock_field = mode_uses_default_lock() ? 1 : 0;
	}

	flag = (g_boot_mode == RECOVERY_BOOT || g_boot_mode == 11) ? 2 : 0;

	memset(buf, 0, sizeof(buf));
	ret = mmc_rpmb_read_data(RPMB_BOOT_INFO_BLOCK, (unsigned int *)buf,
				 RPMB_BOOT_INFO_SIZE);
	if (ret) {
		dprintf(CRITICAL, "%s read data error!!!\n", __func__);
		goto out;
	}
	if (sha256(buf, RPMB_BOOT_HASH_OFFSET, hash)) {
		dprintf(CRITICAL, "%s cal hash error!!!\n", __func__);
		goto out;
	}
	if (memcmp(buf + RPMB_BOOT_HASH_OFFSET, hash, sizeof(hash)) != 0)
		memset(buf, 0, sizeof(buf));

	rec[1] = sboot_state;
	rec[2] = (unsigned int)g_boot_mode;
	rec[3] = lock_state;
	rec[4] = lock_field;
	rec[5] = flag;
	rec[6] = 1;
	if (lock_field == 0 && g_boot_mode != 11)
		rec[7] = 0;

	if (sha256(buf, RPMB_BOOT_HASH_OFFSET, buf + RPMB_BOOT_HASH_OFFSET)) {
		dprintf(CRITICAL, "%s cal hash error!!!\n", __func__);
		goto out;
	}
	ret = mmc_rpmb_write_data(RPMB_BOOT_INFO_BLOCK, (unsigned int *)buf,
				  RPMB_BOOT_INFO_SIZE);
	if (ret) {
		dprintf(CRITICAL, "%s write data error!!!\n", __func__);
		goto out;
	}
	g_rpmb_boot_info_ok = 1;

out:
	dprintf(CRITICAL, "%s %d %d %d\n", __func__, rec[7], lock_field, flag);
	return 0;
}

int read_sec_boot_info_from_rpmb(void)
{
	unsigned char hash[32];
	int ret;

	if (!g_rpmb_boot_buf) {
		g_rpmb_boot_buf = malloc(RPMB_BOOT_INFO_SIZE);
		if (!g_rpmb_boot_buf)
			return -1;
	}
	memset(g_rpmb_boot_buf, 0, RPMB_BOOT_INFO_SIZE);

	ret = mmc_rpmb_read_data(RPMB_BOOT_INFO_BLOCK,
				 (unsigned int *)g_rpmb_boot_buf,
				 RPMB_BOOT_INFO_SIZE);
	if (ret) {
		dprintf(CRITICAL, "%s read data error!!!\n", __func__);
		return -1;
	}
	if (sha256(g_rpmb_boot_buf, RPMB_BOOT_HASH_OFFSET, hash)) {
		dprintf(CRITICAL, "%s cal hash error!!!\n", __func__);
		return -1;
	}
	if (memcmp(g_rpmb_boot_buf + RPMB_BOOT_HASH_OFFSET, hash,
		   sizeof(hash)) != 0) {
		memset(g_rpmb_boot_buf, 0, RPMB_BOOT_INFO_SIZE);
		return -1;
	}
	return 0;
}

int get_model_name_from_rpmb(char *model_name)
{
	unsigned int len;

	if (read_sec_boot_info_from_rpmb() != 0)
		return -1;

	strncpy(model_name, (const char *)g_rpmb_boot_buf + 32, 16);
	model_name[16] = '\0';
	len = strlen(model_name);
	if (len > 15)
		return -1;
	return (int)len;
}
#else /* !MTK_EMMC_SUPPORT */
int g_rpmb_boot_info_ok;

int set_boot_info_to_rpmb(void)
{
	return 0;
}

int read_sec_boot_info_from_rpmb(void)
{
	return -1;
}

int get_model_name_from_rpmb(char *model_name)
{
	return -1;
}
#endif /* MTK_EMMC_SUPPORT */


