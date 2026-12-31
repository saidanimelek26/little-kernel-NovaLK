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

#ifndef __BOOT_INFO_H__
#define __BOOT_INFO_H__
#include <stdint.h>
#include <bootimg.h>

enum boot_img_layout {
	BOOT_LAYOUT_UNKNOWN = 0,
	BOOT_LAYOUT_V0,
	BOOT_LAYOUT_V1,
	BOOT_LAYOUT_V2,
	BOOT_LAYOUT_V3_VENDOR_BOOT,
	BOOT_LAYOUT_V4_VENDOR_BOOT,
	BOOT_LAYOUT_V4_INIT_VENDOR_BOOT,
};

struct boot_info {
	uint32_t type;
	uint32_t layout;
	uint32_t hdr_loaded;
	uint32_t img_loaded;
	uint32_t verified;
	uint32_t vfy_skipped;
	uint32_t bootimg_os_version;
	uint32_t bootimg_hdr_version;
	uint32_t bootimg_hdr_sz;
	uint32_t bootimg_load_addr;
	uint32_t bootimg_buf_sz;
	uint32_t bootimg_sz;
	uint32_t vendorbootimg_load_addr;
	uint32_t vendorbootimg_buf_sz;
	uint32_t vendorboot_hdr_version;
	uint32_t vendorboot_hdr_sz;
	uint32_t vendor_page_sz;
	uint32_t vendorboot_ramdisk_offset;
	uint32_t vendorboot_dtb_offset;
	uint32_t vendor_ramdisk_table_offset;
	uint32_t vendor_ramdisk_table_sz;
	uint32_t vendor_ramdisk_table_entry_num;
	uint32_t vendor_ramdisk_table_entry_sz;
	uint32_t bootconfig_offset;
	uint32_t bootconfig_sz;
	uint32_t bootconfig_addr;
	uint32_t bootconfig_total_sz;
	uint32_t boot_signature_offset;
	uint32_t boot_signature_sz;
	uint32_t initbootimg_load_addr;
	uint32_t initbootimg_buf_sz;
	uint32_t initboot_hdr_version;
	uint32_t initboot_hdr_sz;
	uint32_t initboot_ramdisk_offset;
	uint32_t initboot_ramdisk_sz;
	uint32_t initboot_signature_offset;
	uint32_t initboot_signature_sz;
	uint32_t generic_ramdisk_from_initboot;
	uint32_t kernel_sz;
	uint32_t kernel_addr;
	uint32_t dtb_load_addr;
	uint32_t dtb_img_size;
	uint64_t dtb_hdr_addr;
	uint32_t dtbo_load_addr;
	uint32_t dtbo_img_size;
	uint32_t tags_addr;
	uint32_t page_sz;
	uint32_t second_addr;
	uint32_t second_sz;
	uint32_t ramdisk_addr;
	uint32_t bootimg_ramdisk_sz;
	uint32_t vendorboot_ramdisk_sz;
	uint32_t selected_vendor_ramdisk_sz;
	uint64_t recovery_dtbo_offset;
	uint32_t recovery_dtbo_size;
	uint32_t recovery_dtbo_loaded;
	uint32_t kernel_with_mkimg_hdr;
	uint32_t recovery_img_loaded;
};
char *get_bootimg_partition_name(uint32_t bootimg_type);

uint32_t bootimg_hdr_valid(uint8_t *buf);
uint32_t vendor_bootimg_hdr_valid(const uint8_t *buf);
uint32_t init_bootimg_hdr_valid(const uint8_t *buf, uint32_t buf_sz);
uint32_t bootimg_has_separate_vendor_boot(uint32_t hdr_ver);
uint32_t bootimg_is_init_boot_candidate(uint32_t hdr_ver);
uint32_t load_bootimg_hdr(uint32_t bootimg_type);
int load_bootinfo_bootimg(void *bootimg_addr);
int load_bootinfo_bootimg_with_size(void *bootimg_addr, uint32_t bootimg_sz);

uint32_t get_page_sz(void);
uint32_t get_vendor_page_sz(void);
uint32_t get_kernel_target_addr(void);
uint32_t get_kernel_addr(void);
int32_t get_kernel_sz(void);
uint32_t get_kernel_real_sz(void);
uint32_t get_ramdisk_target_addr(void);
uint32_t get_bootimg_sz(void);
uint32_t get_tags_addr(void);
uint32_t get_os_version(void);
uint32_t get_header_version(void);
uint32_t get_header_size(void);
uint32_t get_boot_img_layout(void);
const char *get_boot_img_layout_name(void);
uint32_t get_vendor_boot_hdr_version(void);
uint32_t get_vendor_boot_hdr_size(void);
uint32_t get_vendor_ramdisk_table_entry_num(void);
uint32_t get_init_boot_hdr_version(void);
uint32_t get_init_boot_ramdisk_sz(void);
uint32_t get_boot_signature_sz(void);
uint32_t get_init_boot_signature_sz(void);
uint32_t get_bootconfig_addr(void);
uint32_t get_bootconfig_sz(void);
uint32_t get_bootconfig_total_sz(void);
int bootimg_is_gki_boot(void);
int bootimg_uses_bootconfig(void);
int bootconfig_finalize(uint32_t ramdisk_addr, uint32_t ramdisk_sz,
			uint32_t ramdisk_max_sz, const char *cmdline,
			char *out_cmdline, uint32_t out_cmdline_sz,
			uint32_t *out_ramdisk_sz);
uint32_t get_recovery_dtbo_sz(void);
uint64_t get_recovery_dtbo_offset(void);
uint32_t get_recovery_dtbo_loaded(void);
void set_recovery_dtbo_loaded(void);
void set_bootimg_loaded(uint32_t addr);
void set_bootimg_verified(void);
void set_bootimg_verify_skipped(void);
uint32_t get_bootimg_load_addr(void);
void set_dtbo_load_addr(uint32_t dtbo_load_addr);
void set_dtbo_img_size(uint32_t dtbo_img_size);
uint32_t get_dtbo_load_addr(void);
uint32_t get_dtbo_img_size(void);
uint32_t get_main_dtb_size(void);
uint32_t get_main_dtb_load_addr(void);
uint32_t get_recovery_img_loaded(void);
void set_recovery_img_loaded(void);
int relocate_ramdisk(uint32_t *ramdisk_addr, uint32_t *ramdisk_real_sz);
int platform_match_vendor_ramdisk_board_id(const uint32_t board_id[VENDOR_RAMDISK_TABLE_ENTRY_BOARD_ID_SIZE]);

#endif /* __BOOT_INFO_H__ */

