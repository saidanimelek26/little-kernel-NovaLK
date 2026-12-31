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

#include <string.h>
#include <stdlib.h>
#include <stddef.h>
#include <pal_typedefs.h>
#include <pal_log.h>
#include <pal_assert.h>

#include <load_vfy_boot.h>
#include <boot_info.h>
#include <bootimg.h>
#include <boot_opt.h>
#include <img_workbuf.h>
#include <platform/boot_mode.h>
#include <part_interface.h>
#include <mkimg.h>
#include <odm_mdtbo.h>
#include <ufdt_overlay.h>
#include <platform/errno.h>
#include <mt_boot.h>
#include <target.h>

#define MIN_BOOT_PAGE_SIZE 2048U
#define MAX_BOOT_PAGE_SIZE 65536U

#ifndef UINT32_MAX
#define UINT32_MAX 0xffffffffU
#endif

static struct boot_info g_boot_info;

int __attribute__((weak)) platform_match_vendor_ramdisk_board_id(
	const uint32_t board_id[VENDOR_RAMDISK_TABLE_ENTRY_BOARD_ID_SIZE])
{
	(void)board_id;
	return 1;
}

static int add_u32_checked(uint32_t a, uint32_t b, uint32_t *out)
{
	if (a > UINT32_MAX - b)
		return -1;
	*out = a + b;
	return 0;
}

static int mul_u32_checked(uint32_t a, uint32_t b, uint32_t *out)
{
	if (a != 0 && b > UINT32_MAX / a)
		return -1;
	*out = a * b;
	return 0;
}

static int roundup_u32_checked(uint32_t val, uint32_t align, uint32_t *out)
{
	uint32_t mask;

	if (align == 0 || (align & (align - 1)) != 0)
		return -1;
	mask = align - 1;
	if (val > UINT32_MAX - mask)
		return -1;
	*out = (val + mask) & ~mask;
	return 0;
}

static int is_valid_page_size(uint32_t page_sz, uint32_t min_hdr_sz)
{
	if (page_sz < MIN_BOOT_PAGE_SIZE || page_sz > MAX_BOOT_PAGE_SIZE)
		return 0;
	if ((page_sz & (page_sz - 1)) != 0)
		return 0;
	if (page_sz < min_hdr_sz)
		return 0;
	return 1;
}

static int range_in_buf(uint32_t off, uint32_t sz, uint32_t buf_sz)
{
	uint32_t end;

	if (add_u32_checked(off, sz, &end) < 0)
		return 0;
	if (buf_sz != 0 && end > buf_sz)
		return 0;
	return 1;
}

static void write_le32(uint8_t *dst, uint32_t val)
{
	dst[0] = (uint8_t)(val & 0xffU);
	dst[1] = (uint8_t)((val >> 8) & 0xffU);
	dst[2] = (uint8_t)((val >> 16) & 0xffU);
	dst[3] = (uint8_t)((val >> 24) & 0xffU);
}

static uint32_t read_le32(const uint8_t *src)
{
	return ((uint32_t)src[0]) |
	       ((uint32_t)src[1] << 8) |
	       ((uint32_t)src[2] << 16) |
	       ((uint32_t)src[3] << 24);
}

static uint32_t bootconfig_checksum(const uint8_t *data, uint32_t len)
{
	uint32_t sum = 0;
	uint32_t i;

	for (i = 0; i < len; i++)
		sum += data[i];
	return sum;
}

static int bootconfig_has_trailer(const uint8_t *data, uint32_t len)
{
	if (!data || len < BOOTCONFIG_TRAILER_SIZE)
		return 0;
	return memcmp(data + len - BOOTCONFIG_MAGIC_SIZE,
		      BOOTCONFIG_MAGIC, BOOTCONFIG_MAGIC_SIZE) == 0;
}

static void append_bounded_cmdline(const uint8_t *src, uint32_t max_len)
{
	char tmp[VENDOR_BOOT_ARGS_SIZE + 1];
	uint32_t len = 0;

	if (!src || max_len == 0)
		return;
	if (max_len > VENDOR_BOOT_ARGS_SIZE)
		max_len = VENDOR_BOOT_ARGS_SIZE;

	while (len < max_len && src[len] != '\0')
		len++;

	if (len == 0)
		return;

	memcpy(tmp, src, len);
	tmp[len] = '\0';
	cmdline_append(tmp);
}

static int is_recovery_boot_ctx(void)
{
	return (g_boot_mode == RECOVERY_BOOT ||
		g_boot_info.type == BOOTIMG_TYPE_RECOVERY);
}

static int match_entry_board_id(const struct vendor_ramdisk_table_entry_v4 *entry)
{
	uint32_t board_id[VENDOR_RAMDISK_TABLE_ENTRY_BOARD_ID_SIZE];

	memcpy(board_id, (const uint8_t *)entry + offsetof(struct vendor_ramdisk_table_entry_v4, board_id),
	       sizeof(board_id));
	return platform_match_vendor_ramdisk_board_id(board_id);
}

static int should_load_vendor_ramdisk_entry(
	const struct vendor_ramdisk_table_entry_v4 *entry,
	int is_recovery,
	int has_recovery_entry,
	int ignore_board_id)
{
	if (!ignore_board_id && !match_entry_board_id(entry))
		return 0;

	switch (entry->ramdisk_type) {
	case VENDOR_RAMDISK_TYPE_NONE:
	case VENDOR_RAMDISK_TYPE_DLKM:
		return 1;
	case VENDOR_RAMDISK_TYPE_RECOVERY:
		return is_recovery ? 1 : 0;
	case VENDOR_RAMDISK_TYPE_PLATFORM:
		return (is_recovery && has_recovery_entry) ? 0 : 1;
	default:
		return 0;
	}
}

static int compute_vendor_ramdisk_selection(uint32_t *out_sz)
{
	const uint8_t *table_base;
	uint32_t i;
	uint32_t total = 0;
	uint32_t matched = 0;
	int is_recovery = is_recovery_boot_ctx();
	int has_recovery = 0;
	int pass;

	if (g_boot_info.vendorboot_hdr_version < BOOT_HEADER_VERSION_FOUR ||
	    g_boot_info.vendor_ramdisk_table_entry_num == 0) {
		*out_sz = g_boot_info.vendorboot_ramdisk_sz;
		return 0;
	}

	table_base = (const uint8_t *)(uintptr_t)(
		g_boot_info.vendorbootimg_load_addr +
		g_boot_info.vendor_ramdisk_table_offset);

	for (pass = 0; pass < 2; pass++) {
		total = 0;
		matched = 0;
		has_recovery = 0;
		for (i = 0; i < g_boot_info.vendor_ramdisk_table_entry_num; i++) {
			const struct vendor_ramdisk_table_entry_v4 *entry =
				(const struct vendor_ramdisk_table_entry_v4 *)(
					table_base + i * g_boot_info.vendor_ramdisk_table_entry_sz);
			if (entry->ramdisk_type == VENDOR_RAMDISK_TYPE_RECOVERY &&
			    (pass || match_entry_board_id(entry)))
				has_recovery = 1;
		}
		for (i = 0; i < g_boot_info.vendor_ramdisk_table_entry_num; i++) {
			const struct vendor_ramdisk_table_entry_v4 *entry =
				(const struct vendor_ramdisk_table_entry_v4 *)(
					table_base + i * g_boot_info.vendor_ramdisk_table_entry_sz);
			if (!should_load_vendor_ramdisk_entry(entry, is_recovery, has_recovery, pass))
				continue;
			if (add_u32_checked(total, entry->ramdisk_size, &total) < 0)
				return -1;
			matched++;
		}
		if (matched > 0)
			break;
	}

	*out_sz = total;
	return 0;
}

static int copy_vendor_ramdisk(uint8_t *dst, uint32_t dst_max, uint32_t *out_copied)
{
	const uint8_t *ramdisk_base;
	const uint8_t *table_base;
	uint32_t i;
	uint32_t copied = 0;
	uint32_t matched = 0;
	int is_recovery = is_recovery_boot_ctx();
	int has_recovery = 0;
	int pass;

	ramdisk_base = (const uint8_t *)(uintptr_t)(
		g_boot_info.vendorbootimg_load_addr +
		g_boot_info.vendorboot_ramdisk_offset);

	if (g_boot_info.vendorboot_hdr_version < BOOT_HEADER_VERSION_FOUR ||
	    g_boot_info.vendor_ramdisk_table_entry_num == 0) {
		if (g_boot_info.vendorboot_ramdisk_sz > dst_max)
			return -1;
		if (g_boot_info.vendorboot_ramdisk_sz > 0)
			memcpy(dst, ramdisk_base, g_boot_info.vendorboot_ramdisk_sz);
		*out_copied = g_boot_info.vendorboot_ramdisk_sz;
		return 0;
	}

	table_base = (const uint8_t *)(uintptr_t)(
		g_boot_info.vendorbootimg_load_addr +
		g_boot_info.vendor_ramdisk_table_offset);

	for (pass = 0; pass < 2; pass++) {
		copied = 0;
		matched = 0;
		has_recovery = 0;
		for (i = 0; i < g_boot_info.vendor_ramdisk_table_entry_num; i++) {
			const struct vendor_ramdisk_table_entry_v4 *entry =
				(const struct vendor_ramdisk_table_entry_v4 *)(
					table_base + i * g_boot_info.vendor_ramdisk_table_entry_sz);
			if (entry->ramdisk_type == VENDOR_RAMDISK_TYPE_RECOVERY &&
			    (pass || match_entry_board_id(entry)))
				has_recovery = 1;
		}
		for (i = 0; i < g_boot_info.vendor_ramdisk_table_entry_num; i++) {
			const struct vendor_ramdisk_table_entry_v4 *entry =
				(const struct vendor_ramdisk_table_entry_v4 *)(
					table_base + i * g_boot_info.vendor_ramdisk_table_entry_sz);
			uint32_t next;

			if (!should_load_vendor_ramdisk_entry(entry, is_recovery, has_recovery, pass))
				continue;
			if (add_u32_checked(copied, entry->ramdisk_size, &next) < 0 || next > dst_max)
				return -1;
			if (entry->ramdisk_size > 0)
				memcpy(dst + copied, ramdisk_base + entry->ramdisk_offset,
				       entry->ramdisk_size);
			copied = next;
			matched++;
		}
		if (matched > 0) {
			if (pass)
				pal_log_err("vendor ramdisk board_id mismatch; loaded fallback entries\n");
			break;
		}
	}

	*out_copied = copied;
	return 0;
}

static uint32_t get_generic_ramdisk_sz(void)
{
	if (g_boot_info.generic_ramdisk_from_initboot)
		return g_boot_info.initboot_ramdisk_sz;
	return g_boot_info.bootimg_ramdisk_sz;
}

static uint32_t get_generic_ramdisk_load_addr(void)
{
	uint32_t ramdisk_addr;
	int32_t kernel_sz;

	PAL_ASSERT(g_boot_info.hdr_loaded);
	PAL_ASSERT(g_boot_info.img_loaded);

	if (g_boot_info.generic_ramdisk_from_initboot) {
		if (g_boot_info.initboot_ramdisk_sz == 0)
			return 0;
		return g_boot_info.initbootimg_load_addr +
		       g_boot_info.initboot_ramdisk_offset;
	}

	if (g_boot_info.bootimg_ramdisk_sz == 0)
		return 0;

	kernel_sz = get_kernel_sz();
	ramdisk_addr = g_boot_info.bootimg_load_addr + g_boot_info.page_sz +
		       (uint32_t)kernel_sz;

	if (g_boot_info.kernel_with_mkimg_hdr && kernel_sz > 0)
		ramdisk_addr -= MKIMG_HDR_SZ;

	return ramdisk_addr;
}

static int append_bootconfig(uint8_t *dst, uint32_t offset, uint32_t dst_max,
			     uint32_t *out_written)
{
	const uint8_t *bc_src;
	uint32_t bc_sz = g_boot_info.bootconfig_sz;
	uint32_t next;

	*out_written = 0;
	if (g_boot_info.vendorboot_hdr_version < BOOT_HEADER_VERSION_FOUR || bc_sz == 0)
		return 0;

	bc_src = (const uint8_t *)(uintptr_t)(
		g_boot_info.vendorbootimg_load_addr + g_boot_info.bootconfig_offset);

	if (bootconfig_has_trailer(bc_src, bc_sz)) {
		uint32_t data_sz = read_le32(bc_src + bc_sz - BOOTCONFIG_TRAILER_SIZE);
		uint32_t stored_sum = read_le32(bc_src + bc_sz - BOOTCONFIG_TRAILER_SIZE + 4);

		if (data_sz <= bc_sz - BOOTCONFIG_TRAILER_SIZE) {
			uint32_t calc_sum = bootconfig_checksum(
				bc_src + (bc_sz - BOOTCONFIG_TRAILER_SIZE - data_sz), data_sz);
			if (calc_sum != stored_sum)
				pal_log_err("bootconfig checksum mismatch: calc=0x%x stored=0x%x\n",
					    calc_sum, stored_sum);
		}
		if (add_u32_checked(offset, bc_sz, &next) < 0 || next > dst_max)
			return -1;
		memcpy(dst + offset, bc_src, bc_sz);
		g_boot_info.bootconfig_addr = (uint32_t)(uintptr_t)(dst + offset);
		g_boot_info.bootconfig_total_sz = bc_sz;
		*out_written = bc_sz;
		return 0;
	}

	{
		uint32_t need_nl = (bc_src[bc_sz - 1] == '\n') ? 0U : 1U;
		uint32_t data_sz;
		uint32_t total_sz;
		uint32_t sum;
		uint8_t *out = dst + offset;

		if (add_u32_checked(bc_sz, need_nl, &data_sz) < 0 ||
		    add_u32_checked(data_sz, BOOTCONFIG_TRAILER_SIZE, &total_sz) < 0 ||
		    add_u32_checked(offset, total_sz, &next) < 0 ||
		    next > dst_max)
			return -1;

		memcpy(out, bc_src, bc_sz);
		if (need_nl)
			out[bc_sz] = '\n';
		sum = bootconfig_checksum(out, data_sz);
		write_le32(out + data_sz, data_sz);
		write_le32(out + data_sz + 4, sum);
		memcpy(out + data_sz + 8, BOOTCONFIG_MAGIC, BOOTCONFIG_MAGIC_SIZE);

		g_boot_info.bootconfig_addr = (uint32_t)(uintptr_t)out;
		g_boot_info.bootconfig_total_sz = total_sz;
		*out_written = total_sz;
	}
	return 0;
}

int relocate_ramdisk(uint32_t *ramdisk_addr, uint32_t *ramdisk_real_sz)
{
	uint32_t generic_load_addr;
	uint32_t generic_sz;
	uint32_t dst_max;
	uint32_t offset = 0;
	uint32_t written = 0;
	uint8_t *dst;

	PAL_ASSERT(g_boot_info.hdr_loaded);

	if (!ramdisk_addr || !ramdisk_real_sz || g_boot_info.ramdisk_addr == 0)
		return -1;

	dst = (uint8_t *)(uintptr_t)g_boot_info.ramdisk_addr;
#ifdef LK_RAMDISK_MAX_SIZE
	dst_max = LK_RAMDISK_MAX_SIZE;
#else
	if (add_u32_checked(g_boot_info.selected_vendor_ramdisk_sz,
			    get_generic_ramdisk_sz(), &dst_max) < 0 ||
	    add_u32_checked(dst_max, g_boot_info.bootconfig_total_sz, &dst_max) < 0)
		return -1;
#endif

	switch (g_boot_info.bootimg_hdr_version) {
	case BOOT_HEADER_VERSION_FOUR:
	case BOOT_HEADER_VERSION_THREE:
		if (copy_vendor_ramdisk(dst, dst_max, &written) < 0) {
			pal_log_err("vendor ramdisk copy failed\n");
			return -1;
		}
		offset = written;

		generic_sz = get_generic_ramdisk_sz();
		if (generic_sz > 0) {
			uint32_t next;

			generic_load_addr = get_generic_ramdisk_load_addr();
			if (!generic_load_addr)
				return -1;
			if (add_u32_checked(offset, generic_sz, &next) < 0 || next > dst_max) {
				pal_log_err("ramdisk buffer overflow\n");
				return -1;
			}
			memcpy(dst + offset, (const void *)(uintptr_t)generic_load_addr,
			       generic_sz);
			offset = next;
		}

		if (append_bootconfig(dst, offset, dst_max, &written) < 0) {
			pal_log_err("bootconfig append failed\n");
			return -1;
		}
		offset += written;

		*ramdisk_addr = g_boot_info.ramdisk_addr;
		*ramdisk_real_sz = offset;
		pal_log_info("ramdisk layout=%s vendor=%u generic=%u bootconfig=%u total=%u\n",
			     get_boot_img_layout_name(),
			     g_boot_info.selected_vendor_ramdisk_sz,
			     generic_sz,
			     g_boot_info.bootconfig_total_sz,
			     offset);
		break;
	case BOOT_HEADER_VERSION_TWO:
	case BOOT_HEADER_VERSION_ONE:
	case BOOT_HEADER_VERSION_ZERO:
		generic_sz = g_boot_info.bootimg_ramdisk_sz;
		if (generic_sz > dst_max)
			return -1;
#if (!defined(SYSTEM_AS_ROOT) && !defined(MTK_RECOVERY_RAMDISK_SPLIT))
		PAL_ASSERT(generic_sz != 0);
#endif
		if (generic_sz > 0) {
			generic_load_addr = get_generic_ramdisk_load_addr();
			PAL_ASSERT(generic_load_addr != 0);
			memcpy(dst, (const void *)(uintptr_t)generic_load_addr, generic_sz);
		}
		*ramdisk_addr = g_boot_info.ramdisk_addr;
		*ramdisk_real_sz = generic_sz;
		break;
	default:
		pal_log_err("invalid boot image version: %u\n", g_boot_info.bootimg_hdr_version);
		return -2;
	}
	return 0;
}

char *get_bootimg_partition_name(uint32_t bootimg_type)
{
	char *result = NULL;

	switch (bootimg_type) {
	case BOOTIMG_TYPE_RECOVERY:
#ifndef RECOVERY_AS_BOOT
#ifdef MTK_GPT_SCHEME_SUPPORT
		result = "recovery";
#else
		result = "RECOVERY";
#endif
		break;
#endif
	case BOOTIMG_TYPE_BOOT:
#ifdef MTK_GPT_SCHEME_SUPPORT
		result = "boot";
#else
		result = "BOOTIMG";
#endif
		break;
	default:
		break;
	}

	return result;
}

static int extract_fdt_from_dtb_blob(const uint8_t *dtb_ptr, uint32_t blob_sz,
				     uint32_t *out_addr, uint32_t *out_sz)
{
	uint32_t fdt_sz;

	if (!dtb_ptr || blob_sz < sizeof(struct fdt_header))
		return -2;

	if (DT_TABLE_MAGIC == fdt_magic(dtb_ptr)) {
		const struct dt_table_header *dt_tbl_hdr;
		const struct dt_table_entry *entry;
		uint32_t entries_off;
		uint32_t entry_sz;
		uint32_t entry_cnt;
		uint32_t total_sz;
		uint32_t table_sz;
		uint32_t dt_off;
		uint32_t dt_sz;
		uint32_t end;

		if (blob_sz < sizeof(struct dt_table_header))
			return -2;
		dt_tbl_hdr = (const struct dt_table_header *)dtb_ptr;
		total_sz = fdt32_to_cpu(dt_tbl_hdr->total_size);
		entry_sz = fdt32_to_cpu(dt_tbl_hdr->dt_entry_size);
		entry_cnt = fdt32_to_cpu(dt_tbl_hdr->dt_entry_count);
		entries_off = fdt32_to_cpu(dt_tbl_hdr->dt_entries_offset);

		if (entry_cnt == 0 || entry_sz < sizeof(struct dt_table_entry))
			return -2;
		if (total_sz != 0 && total_sz > blob_sz)
			return -2;
		if (mul_u32_checked(entry_cnt, entry_sz, &table_sz) < 0 ||
		    add_u32_checked(entries_off, table_sz, &end) < 0 ||
		    end > blob_sz)
			return -2;

		entry = (const struct dt_table_entry *)(dtb_ptr + entries_off);
		dt_off = fdt32_to_cpu(entry->dt_offset);
		dt_sz = fdt32_to_cpu(entry->dt_size);
		if (add_u32_checked(dt_off, dt_sz, &end) < 0 || end > blob_sz)
			return -2;
		if (dt_sz < sizeof(struct fdt_header))
			return -2;
		if (FDT_MAGIC != fdt_magic(dtb_ptr + dt_off))
			return -2;
		fdt_sz = fdt_totalsize(dtb_ptr + dt_off);
		if (fdt_sz < sizeof(struct fdt_header) || fdt_sz > dt_sz)
			return -2;
		*out_addr = (uint32_t)(uintptr_t)(dtb_ptr + dt_off);
		*out_sz = fdt_sz;
		return 0;
	}

	if (FDT_MAGIC == fdt_magic(dtb_ptr)) {
		fdt_sz = fdt_totalsize(dtb_ptr);
		if (fdt_sz < sizeof(struct fdt_header) || fdt_sz > blob_sz)
			return -2;
		*out_addr = (uint32_t)(uintptr_t)dtb_ptr;
		*out_sz = fdt_sz;
		return 0;
	}

	pal_log_err("main dtb is not packed with valid fdt format!\n");
	return -2;
}

static int decap_dtb_from_kernel(void *bootimg_addr)
{
	unsigned int zimage_size;
	char *dtb_ptr;
	const uint8_t *dtb_sz;
	int ret = 0;
	uint32_t kernel_load_addr;
	const uint32_t fdt_magic_num = FDT_MAGIC;
	int i;

	(void)bootimg_addr;
	if (!g_boot_info.hdr_loaded)
		return -2;

	if (g_is_64bit_kernel) {
		zimage_size = g_boot_info.kernel_sz;
		pal_log_info("64 bits kernel\n");
		pal_log_err("%s:boot image kernel_sz=0x%08x\n", __func__, zimage_size);
		dtb_ptr = (char *)(uintptr_t)(get_kernel_addr() + zimage_size);
		dtb_ptr -= 4;
		for (i = 0; i < (DTB_MAX_SIZE - 4) && i < (int)zimage_size; i++, dtb_ptr--) {
			if ((uint8_t)dtb_ptr[3] == EXTRACT_UBYTE(fdt_magic_num, 0) &&
			    (uint8_t)dtb_ptr[2] == EXTRACT_UBYTE(fdt_magic_num, 1) &&
			    (uint8_t)dtb_ptr[1] == EXTRACT_UBYTE(fdt_magic_num, 2) &&
			    (uint8_t)dtb_ptr[0] == EXTRACT_UBYTE(fdt_magic_num, 3)) {
				g_boot_info.dtb_load_addr = (uint32_t)(uintptr_t)dtb_ptr;
				break;
			}
		}
		if (g_boot_info.dtb_load_addr == 0) {
			pal_log_err("Can't find main device tree!\n");
			ret = -1;
			goto fail;
		}
		dtb_sz = (const uint8_t *)(dtb_ptr + 4);
		g_boot_info.dtb_img_size = ((uint32_t)dtb_sz[0] << 24) |
					   ((uint32_t)dtb_sz[1] << 16) |
					   ((uint32_t)dtb_sz[2] << 8) |
					   ((uint32_t)dtb_sz[3]);
		if (g_boot_info.dtb_img_size > zimage_size) {
			pal_log_err("Invalid appended dtb size: 0x%x\n", g_boot_info.dtb_img_size);
			ret = -2;
			goto fail;
		}
		zimage_size -= g_boot_info.dtb_img_size;
		g_boot_info.kernel_sz = zimage_size;
		pal_log_err("%s:zimage_size=0x%08x, g_boot_info.dtb_img_size=0x%08x\n",
			    __func__, zimage_size, g_boot_info.dtb_img_size);
	} else {
		kernel_load_addr = get_kernel_addr();
		zimage_size = *(uint32_t *)(uintptr_t)(kernel_load_addr + 0x2c) -
			      *(uint32_t *)(uintptr_t)(kernel_load_addr + 0x28);
		g_boot_info.kernel_sz = zimage_size;
		dtb_ptr = (char *)(uintptr_t)(get_kernel_addr() + zimage_size);
		g_boot_info.dtb_load_addr = (uint32_t)(uintptr_t)dtb_ptr;
		if (!((uint8_t)dtb_ptr[3] == EXTRACT_UBYTE(fdt_magic_num, 0) &&
		      (uint8_t)dtb_ptr[2] == EXTRACT_UBYTE(fdt_magic_num, 1) &&
		      (uint8_t)dtb_ptr[1] == EXTRACT_UBYTE(fdt_magic_num, 2) &&
		      (uint8_t)dtb_ptr[0] == EXTRACT_UBYTE(fdt_magic_num, 3))) {
			pal_log_err("Can't find main device tree!\n");
			ret = -1;
			goto fail;
		}
		dtb_sz = (const uint8_t *)(dtb_ptr + 4);
		g_boot_info.dtb_img_size = ((uint32_t)dtb_sz[0] << 24) |
					   ((uint32_t)dtb_sz[1] << 16) |
					   ((uint32_t)dtb_sz[2] << 8) |
					   ((uint32_t)dtb_sz[3]);
		pal_log_err("%s:zimage_size=0x%08x, g_boot_info.dtb_img_size=0x%08x\n",
			    __func__, zimage_size, g_boot_info.dtb_img_size);
	}
fail:
	return ret;
}

static int decap_dtb_from_bootimg(void *bootimg_addr)
{
	uint32_t off;
	uint32_t sec_sz;
	uint32_t dtb_addr = 0;
	uint32_t dtb_sz = 0;

	if (!g_boot_info.hdr_loaded)
		return -2;
	if (g_boot_info.dtb_img_size == 0) {
		pal_log_err("can't find v2 dtb\n");
		return -1;
	}

	off = g_boot_info.page_sz;
	if (roundup_u32_checked(g_boot_info.kernel_sz, g_boot_info.page_sz, &sec_sz) < 0 ||
	    add_u32_checked(off, sec_sz, &off) < 0 ||
	    roundup_u32_checked(g_boot_info.bootimg_ramdisk_sz, g_boot_info.page_sz, &sec_sz) < 0 ||
	    add_u32_checked(off, sec_sz, &off) < 0 ||
	    roundup_u32_checked(g_boot_info.second_sz, g_boot_info.page_sz, &sec_sz) < 0 ||
	    add_u32_checked(off, sec_sz, &off) < 0 ||
	    roundup_u32_checked(g_boot_info.recovery_dtbo_size, g_boot_info.page_sz, &sec_sz) < 0 ||
	    add_u32_checked(off, sec_sz, &off) < 0)
		return -2;

	if (!range_in_buf(off, g_boot_info.dtb_img_size, g_boot_info.bootimg_buf_sz))
		return -2;

	if (extract_fdt_from_dtb_blob((const uint8_t *)bootimg_addr + off,
				      g_boot_info.dtb_img_size,
				      &dtb_addr, &dtb_sz) < 0)
		return -2;

	g_boot_info.dtb_load_addr = dtb_addr;
	g_boot_info.dtb_img_size = dtb_sz;
	return 0;
}

static int decap_dtbo_from_bootimg(void *bootimg_addr)
{
	struct dt_table_header *dt_tbl_hdr_buffer;
	uint32_t dtbo_idx;
	uint32_t dtbo_offset = 0;
	uint32_t dtbo_size = 0;
	int ret = 0;

	if (!g_boot_info.hdr_loaded)
		return -2;

	if (g_boot_info.recovery_dtbo_offset == 0 || g_boot_info.recovery_dtbo_size == 0)
		return 0;

	if (g_boot_info.recovery_dtbo_offset > UINT32_MAX ||
	    !range_in_buf((uint32_t)g_boot_info.recovery_dtbo_offset,
			  g_boot_info.recovery_dtbo_size,
			  g_boot_info.bootimg_buf_sz) ||
	    g_boot_info.recovery_dtbo_size < sizeof(struct dt_table_header))
		return -1;

	dt_tbl_hdr_buffer = (struct dt_table_header *)(
		(uint8_t *)bootimg_addr + (uint32_t)g_boot_info.recovery_dtbo_offset);
	ret = parse_dtbo_tbl(dt_tbl_hdr_buffer, (uint32_t)get_odm_mdtbo_index(),
			     &dtbo_idx, &dtbo_size, &dtbo_offset);
	if (ret == 0) {
		if (!range_in_buf(dtbo_offset, dtbo_size, g_boot_info.recovery_dtbo_size)) {
			pal_log_err("dtbo entry outside recovery_dtbo range\n");
			return -1;
		}
		pal_log_err("%s dtbo_offset: %d, dtbo_size: %d\n",
			    __func__, dtbo_offset, dtbo_size);
		g_boot_info.dtbo_img_size = dtbo_size;
		g_boot_info.dtbo_load_addr = g_boot_info.bootimg_load_addr +
					     (uint32_t)g_boot_info.recovery_dtbo_offset +
					     dtbo_offset;
	} else {
		pal_log_err("parse_dtbo_tbl fail!\n");
		return -1;
	}
	return 0;
}

static int decap_dtb_from_vendorbootimg(void *vendorbootimg_addr)
{
	uint32_t dtb_addr = 0;
	uint32_t dtb_sz = 0;

	if (!g_boot_info.hdr_loaded)
		return -2;
	if (!vendorbootimg_addr || g_boot_info.dtb_img_size == 0) {
		pal_log_err("can't find vendor_boot dtb\n");
		return -1;
	}

	if (extract_fdt_from_dtb_blob(
		(const uint8_t *)vendorbootimg_addr + g_boot_info.vendorboot_dtb_offset,
		g_boot_info.dtb_img_size, &dtb_addr, &dtb_sz) < 0)
		return -2;

	g_boot_info.dtb_load_addr = dtb_addr;
	g_boot_info.dtb_img_size = dtb_sz;
	return 0;
}

static int vendorbootimg_decap(void *vendorbootimg_addr, uint32_t vendorbootimg_sz)
{
	const struct vendor_boot_img_hdr_v3 *v3;
	const struct vendor_boot_img_hdr_v4 *v4;
	uint32_t min_hdr_sz;
	uint32_t hdr_sz;
	uint32_t hdr_aligned;
	uint32_t rd_aligned;
	uint32_t dtb_off;
	uint32_t vpage;

	if (!vendorbootimg_addr) {
		pal_log_err("vendor_boot image is NULL\n");
		return -1;
	}
	if (vendorbootimg_sz != 0 && vendorbootimg_sz < VENDOR_BOOT_IMAGE_HEADER_V3_SIZE) {
		pal_log_err("vendor_boot image truncated: %u\n", vendorbootimg_sz);
		return -1;
	}
	if (!vendor_bootimg_hdr_valid((const uint8_t *)vendorbootimg_addr)) {
		pal_log_err("invalid vendor_boot magic\n");
		return -1;
	}

	v3 = (const struct vendor_boot_img_hdr_v3 *)vendorbootimg_addr;
	if (v3->header_version != BOOT_HEADER_VERSION_THREE &&
	    v3->header_version != BOOT_HEADER_VERSION_FOUR) {
		pal_log_err("unsupported vendor_boot header version: %u\n", v3->header_version);
		return -2;
	}

	min_hdr_sz = (v3->header_version == BOOT_HEADER_VERSION_FOUR) ?
		     VENDOR_BOOT_IMAGE_HEADER_V4_SIZE : VENDOR_BOOT_IMAGE_HEADER_V3_SIZE;
	if (vendorbootimg_sz != 0 && vendorbootimg_sz < min_hdr_sz) {
		pal_log_err("vendor_boot v%u header truncated\n", v3->header_version);
		return -1;
	}

	vpage = v3->page_size;
	if (!is_valid_page_size(vpage, 0)) {
		pal_log_err("invalid vendor_boot page size: 0x%x\n", vpage);
		return -1;
	}

	hdr_sz = v3->header_size ? v3->header_size : min_hdr_sz;
	if (hdr_sz < min_hdr_sz || hdr_sz > MAX_BOOT_PAGE_SIZE) {
		pal_log_err("invalid vendor_boot header size: %u\n", hdr_sz);
		return -1;
	}
	if (roundup_u32_checked(hdr_sz, vpage, &hdr_aligned) < 0 ||
	    !range_in_buf(0, hdr_aligned, vendorbootimg_sz))
		return -1;

	if (!range_in_buf(hdr_aligned, v3->vendor_ramdisk_size, vendorbootimg_sz) ||
	    roundup_u32_checked(v3->vendor_ramdisk_size, vpage, &rd_aligned) < 0 ||
	    add_u32_checked(hdr_aligned, rd_aligned, &dtb_off) < 0 ||
	    !range_in_buf(dtb_off, v3->dtb_size, vendorbootimg_sz)) {
		pal_log_err("vendor_boot section out of bounds\n");
		return -1;
	}

	g_boot_info.vendorbootimg_load_addr = (uint32_t)(uintptr_t)vendorbootimg_addr;
	g_boot_info.vendorbootimg_buf_sz = vendorbootimg_sz;
	g_boot_info.vendorboot_hdr_version = v3->header_version;
	g_boot_info.vendorboot_hdr_sz = hdr_sz;
	g_boot_info.vendor_page_sz = vpage;
	g_boot_info.vendorboot_ramdisk_offset = hdr_aligned;
	g_boot_info.vendorboot_ramdisk_sz = v3->vendor_ramdisk_size;
	g_boot_info.vendorboot_dtb_offset = dtb_off;
	g_boot_info.dtb_img_size = v3->dtb_size;
	g_boot_info.dtb_hdr_addr = v3->dtb_addr;
	g_boot_info.tags_addr = v3->tags_addr;
	g_boot_info.kernel_addr = v3->kernel_addr;
	g_boot_info.ramdisk_addr = v3->ramdisk_addr;

	if (v3->header_version == BOOT_HEADER_VERSION_FOUR) {
		uint32_t dtb_aligned;
		uint32_t table_off;
		uint32_t table_aligned;
		uint32_t bc_off;
		uint32_t need_table_sz;
		uint32_t i;
		const uint8_t *table_base;

		v4 = (const struct vendor_boot_img_hdr_v4 *)vendorbootimg_addr;
		if (roundup_u32_checked(v4->dtb_size, vpage, &dtb_aligned) < 0 ||
		    add_u32_checked(dtb_off, dtb_aligned, &table_off) < 0 ||
		    !range_in_buf(table_off, v4->vendor_ramdisk_table_size, vendorbootimg_sz)) {
			pal_log_err("vendor_boot v4 ramdisk table out of bounds\n");
			return -1;
		}

		if (v4->vendor_ramdisk_table_size > 0 ||
		    v4->vendor_ramdisk_table_entry_num > 0) {
			if (v4->vendor_ramdisk_table_entry_num == 0 ||
			    v4->vendor_ramdisk_table_entry_size < VENDOR_RAMDISK_TABLE_ENTRY_V4_SIZE ||
			    mul_u32_checked(v4->vendor_ramdisk_table_entry_num,
					    v4->vendor_ramdisk_table_entry_size,
					    &need_table_sz) < 0 ||
			    need_table_sz > v4->vendor_ramdisk_table_size) {
				pal_log_err("invalid vendor_boot v4 ramdisk table metadata\n");
				return -1;
			}

			table_base = (const uint8_t *)vendorbootimg_addr + table_off;
			for (i = 0; i < v4->vendor_ramdisk_table_entry_num; i++) {
				const struct vendor_ramdisk_table_entry_v4 *entry =
					(const struct vendor_ramdisk_table_entry_v4 *)(
						table_base + i * v4->vendor_ramdisk_table_entry_size);
				if (!range_in_buf(entry->ramdisk_offset, entry->ramdisk_size,
						  v4->vendor_ramdisk_size)) {
					pal_log_err("vendor ramdisk table entry %u out of bounds\n", i);
					return -1;
				}
			}
		}

		if (roundup_u32_checked(v4->vendor_ramdisk_table_size, vpage, &table_aligned) < 0 ||
		    add_u32_checked(table_off, table_aligned, &bc_off) < 0 ||
		    !range_in_buf(bc_off, v4->bootconfig_size, vendorbootimg_sz)) {
			pal_log_err("vendor_boot v4 bootconfig out of bounds\n");
			return -1;
		}

		g_boot_info.vendor_ramdisk_table_offset = table_off;
		g_boot_info.vendor_ramdisk_table_sz = v4->vendor_ramdisk_table_size;
		g_boot_info.vendor_ramdisk_table_entry_num = v4->vendor_ramdisk_table_entry_num;
		g_boot_info.vendor_ramdisk_table_entry_sz = v4->vendor_ramdisk_table_entry_size;
		g_boot_info.bootconfig_offset = bc_off;
		g_boot_info.bootconfig_sz = v4->bootconfig_size;

		if (v4->bootconfig_size > 0) {
			const uint8_t *bc_src = (const uint8_t *)vendorbootimg_addr + bc_off;

			if (bootconfig_has_trailer(bc_src, v4->bootconfig_size)) {
				g_boot_info.bootconfig_total_sz = v4->bootconfig_size;
			} else {
				uint32_t need_nl = (bc_src[v4->bootconfig_size - 1] == '\n') ? 0U : 1U;
				uint32_t bc_total;

				if (add_u32_checked(v4->bootconfig_size, need_nl, &bc_total) < 0 ||
				    add_u32_checked(bc_total, BOOTCONFIG_TRAILER_SIZE, &bc_total) < 0)
					return -1;
				g_boot_info.bootconfig_total_sz = bc_total;
			}
		}
	}

	if (compute_vendor_ramdisk_selection(&g_boot_info.selected_vendor_ramdisk_sz) < 0)
		return -1;

	platform_parse_bootopt_len(v3->cmdline, VENDOR_BOOT_ARGS_SIZE);
	append_bounded_cmdline(v3->cmdline, VENDOR_BOOT_ARGS_SIZE);
	return 0;
}

static int initbootimg_decap(void *initbootimg_addr, uint32_t initbootimg_sz)
{
	const struct boot_img_hdr_v4 *hdr;
	uint32_t hdr_sz;
	uint32_t rd_off;
	uint32_t rd_aligned;
	uint32_t sig_off;

	if (!initbootimg_addr)
		return -1;
	if (!init_bootimg_hdr_valid((const uint8_t *)initbootimg_addr, initbootimg_sz)) {
		pal_log_err("invalid init_boot header\n");
		return -1;
	}

	hdr = (const struct boot_img_hdr_v4 *)initbootimg_addr;
	hdr_sz = hdr->header_size ? hdr->header_size : BOOT_IMAGE_HEADER_V4_SIZE;
	rd_off = BOOT_IMAGE_HEADER_V4_PAGESIZE;

	if (!range_in_buf(rd_off, hdr->ramdisk_size, initbootimg_sz) ||
	    roundup_u32_checked(hdr->ramdisk_size, BOOT_IMAGE_HEADER_V4_PAGESIZE, &rd_aligned) < 0 ||
	    add_u32_checked(rd_off, rd_aligned, &sig_off) < 0 ||
	    !range_in_buf(sig_off, hdr->signature_size, initbootimg_sz)) {
		pal_log_err("init_boot section out of bounds\n");
		return -1;
	}

	g_boot_info.initbootimg_load_addr = (uint32_t)(uintptr_t)initbootimg_addr;
	g_boot_info.initbootimg_buf_sz = initbootimg_sz;
	g_boot_info.initboot_hdr_version = hdr->header_version;
	g_boot_info.initboot_hdr_sz = hdr_sz;
	g_boot_info.initboot_ramdisk_offset = rd_off;
	g_boot_info.initboot_ramdisk_sz = hdr->ramdisk_size;
	g_boot_info.initboot_signature_offset = sig_off;
	g_boot_info.initboot_signature_sz = hdr->signature_size;
	return 0;
}

struct boot_info_keep {
	uint32_t type;
	uint32_t kernel_with_mkimg_hdr;
	uint32_t recovery_img_loaded;
	uint32_t recovery_dtbo_loaded;
	uint32_t dtbo_load_addr;
	uint32_t dtbo_img_size;
	uint32_t verified;
	uint32_t vfy_skipped;
};

static void reset_boot_info_keep_state(const struct boot_info_keep *keep)
{
	memset(&g_boot_info, 0, sizeof(g_boot_info));
	g_boot_info.type = keep->type;
	g_boot_info.kernel_with_mkimg_hdr = keep->kernel_with_mkimg_hdr;
	g_boot_info.recovery_img_loaded = keep->recovery_img_loaded;
	g_boot_info.recovery_dtbo_loaded = keep->recovery_dtbo_loaded;
	g_boot_info.dtbo_load_addr = keep->dtbo_load_addr;
	g_boot_info.dtbo_img_size = keep->dtbo_img_size;
	g_boot_info.verified = keep->verified;
	g_boot_info.vfy_skipped = keep->vfy_skipped;
}

static int bootimg_decap(void *bootimg_addr, uint32_t bootimg_sz)
{
	const struct bootimg_hdr *pbootimg = (const struct bootimg_hdr *)bootimg_addr;
	const struct boot_img_hdr_v3 *v3 = (const struct boot_img_hdr_v3 *)bootimg_addr;
	const struct boot_img_hdr_v4 *v4 = (const struct boot_img_hdr_v4 *)bootimg_addr;
	void *vendorboot_ptr;
	uint32_t vendorboot_sz;
	void *initboot_ptr;
	uint32_t initboot_sz;
	struct boot_info_keep keep = {
		.type = g_boot_info.type,
		.kernel_with_mkimg_hdr = g_boot_info.kernel_with_mkimg_hdr,
		.recovery_img_loaded = g_boot_info.recovery_img_loaded,
		.recovery_dtbo_loaded = g_boot_info.recovery_dtbo_loaded,
		.dtbo_load_addr = g_boot_info.dtbo_load_addr,
		.dtbo_img_size = g_boot_info.dtbo_img_size,
		.verified = g_boot_info.verified,
		.vfy_skipped = g_boot_info.vfy_skipped,
	};
	uint32_t hdr_ver;
	uint32_t off;
	uint32_t sec_sz;
	int ret = 0;

	if (!pbootimg) {
		pal_log_err("boot image is NULL\n");
		return -3;
	}
	if (bootimg_sz != 0 && bootimg_sz < BOOT_IMAGE_HEADER_V3_SIZE) {
		pal_log_err("boot image truncated: %u\n", bootimg_sz);
		return -1;
	}
	if (!bootimg_hdr_valid((uint8_t *)bootimg_addr)) {
		pal_log_err("invalid boot image header\n");
		return -1;
	}

	hdr_ver = pbootimg->header_version;
	reset_boot_info_keep_state(&keep);
	g_boot_info.bootimg_hdr_version = hdr_ver;
	g_boot_info.bootimg_load_addr = (uint32_t)(uintptr_t)bootimg_addr;
	g_boot_info.bootimg_buf_sz = bootimg_sz;

	switch (hdr_ver) {
	case BOOT_HEADER_VERSION_FOUR:
	case BOOT_HEADER_VERSION_THREE: {
		uint32_t min_hdr_sz = (hdr_ver == BOOT_HEADER_VERSION_FOUR) ?
				      BOOT_IMAGE_HEADER_V4_SIZE : BOOT_IMAGE_HEADER_V3_SIZE;
		uint32_t hdr_sz;

		if (bootimg_sz != 0 && bootimg_sz < min_hdr_sz) {
			ret = -1;
			goto fail;
		}
		hdr_sz = v3->header_size ? v3->header_size : min_hdr_sz;
		if (hdr_sz < min_hdr_sz || hdr_sz > BOOT_IMAGE_HEADER_V3_PAGESIZE) {
			pal_log_err("invalid boot v%u header size: %u\n", hdr_ver, hdr_sz);
			ret = -1;
			goto fail;
		}

		g_boot_info.page_sz = BOOT_IMAGE_HEADER_V3_PAGESIZE;
		g_boot_info.bootimg_hdr_sz = hdr_sz;
		g_boot_info.kernel_sz = v3->kernel_size;
		g_boot_info.bootimg_ramdisk_sz = v3->ramdisk_size;
		g_boot_info.bootimg_os_version = v3->os_version;
		g_boot_info.second_addr = 0;
		g_boot_info.second_sz = 0;

		off = g_boot_info.page_sz;
		if (!range_in_buf(0, off, bootimg_sz) ||
		    !range_in_buf(off, g_boot_info.kernel_sz, bootimg_sz) ||
		    roundup_u32_checked(g_boot_info.kernel_sz, g_boot_info.page_sz, &sec_sz) < 0 ||
		    add_u32_checked(off, sec_sz, &off) < 0 ||
		    !range_in_buf(off, g_boot_info.bootimg_ramdisk_sz, bootimg_sz) ||
		    roundup_u32_checked(g_boot_info.bootimg_ramdisk_sz, g_boot_info.page_sz, &sec_sz) < 0 ||
		    add_u32_checked(off, sec_sz, &off) < 0) {
			pal_log_err("boot v%u section out of bounds\n", hdr_ver);
			ret = -1;
			goto fail;
		}

		if (hdr_ver == BOOT_HEADER_VERSION_FOUR) {
			uint32_t sig_aligned;

			if (!range_in_buf(off, v4->signature_size, bootimg_sz) ||
			    roundup_u32_checked(v4->signature_size, g_boot_info.page_sz, &sig_aligned) < 0 ||
			    add_u32_checked(off, sig_aligned, &off) < 0) {
				pal_log_err("boot v4 signature out of bounds\n");
				ret = -1;
				goto fail;
			}
			g_boot_info.boot_signature_offset = off - sig_aligned;
			g_boot_info.boot_signature_sz = v4->signature_size;
		}
		g_boot_info.bootimg_sz = off;

		vendorboot_ptr = get_img_work_buf("vendor_boot");
		vendorboot_sz = get_img_work_buf_sz("vendor_boot");
		if (vendorbootimg_decap(vendorboot_ptr, vendorboot_sz) < 0) {
			pal_log_err("invalid vendor_boot image header\n");
			ret = -4;
			goto fail;
		}

		if (v3->cmdline[0] != '\0')
			platform_parse_bootopt_len(v3->cmdline, sizeof(v3->cmdline));
		append_bounded_cmdline(v3->cmdline, sizeof(v3->cmdline));

		if (hdr_ver == BOOT_HEADER_VERSION_FOUR) {
			initboot_ptr = get_img_work_buf("init_boot");
			initboot_sz = get_img_work_buf_sz("init_boot");
			if (initboot_ptr) {
				if (initbootimg_decap(initboot_ptr, initboot_sz) < 0) {
					ret = -5;
					goto fail;
				}
				if (g_boot_info.initboot_ramdisk_sz > 0) {
					if (g_boot_info.bootimg_ramdisk_sz > 0)
						pal_log_err("both boot and init_boot contain ramdisk; using init_boot\n");
					g_boot_info.generic_ramdisk_from_initboot = 1;
				}
			}
			g_boot_info.layout = g_boot_info.generic_ramdisk_from_initboot ?
					     BOOT_LAYOUT_V4_INIT_VENDOR_BOOT :
					     BOOT_LAYOUT_V4_VENDOR_BOOT;
		} else {
			g_boot_info.layout = BOOT_LAYOUT_V3_VENDOR_BOOT;
		}
		break;
	}
	case BOOT_HEADER_VERSION_TWO:
	case BOOT_HEADER_VERSION_ONE:
	case BOOT_HEADER_VERSION_ZERO: {
		uint32_t min_hdr_sz = BOOT_IMAGE_HEADER_V0_SIZE;

		if (hdr_ver == BOOT_HEADER_VERSION_ONE)
			min_hdr_sz = BOOT_IMAGE_HEADER_V1_SIZE;
		else if (hdr_ver == BOOT_HEADER_VERSION_TWO)
			min_hdr_sz = BOOT_IMAGE_HEADER_V2_SIZE;

		if (bootimg_sz != 0 && bootimg_sz < min_hdr_sz) {
			ret = -1;
			goto fail;
		}
		if (!is_valid_page_size(pbootimg->page_sz, min_hdr_sz)) {
			pal_log_err("invalid boot v%u page size: 0x%x\n", hdr_ver, pbootimg->page_sz);
			ret = -1;
			goto fail;
		}
		if (hdr_ver >= BOOT_HEADER_VERSION_ONE) {
			if (pbootimg->header_size != 0 &&
			    (pbootimg->header_size < min_hdr_sz ||
			     pbootimg->header_size > pbootimg->page_sz)) {
				pal_log_err("invalid boot v%u header size: %u\n",
					    hdr_ver, pbootimg->header_size);
				ret = -1;
				goto fail;
			}
			g_boot_info.bootimg_hdr_sz = pbootimg->header_size ?
						     pbootimg->header_size : min_hdr_sz;
			g_boot_info.recovery_dtbo_offset = pbootimg->recovery_dtbo_offset;
			g_boot_info.recovery_dtbo_size = pbootimg->recovery_dtbo_size;
		} else {
			g_boot_info.bootimg_hdr_sz = BOOT_IMAGE_HEADER_V0_SIZE;
		}

		if (hdr_ver == BOOT_HEADER_VERSION_TWO) {
			g_boot_info.dtb_img_size = pbootimg->dtb_size;
			g_boot_info.dtb_hdr_addr = pbootimg->dtb_addr;
			g_boot_info.layout = BOOT_LAYOUT_V2;
		} else if (hdr_ver == BOOT_HEADER_VERSION_ONE) {
			g_boot_info.layout = BOOT_LAYOUT_V1;
		} else {
			g_boot_info.layout = BOOT_LAYOUT_V0;
		}

		g_boot_info.tags_addr = pbootimg->tags_addr;
		g_boot_info.page_sz = pbootimg->page_sz;
		g_boot_info.kernel_sz = pbootimg->kernel_sz;
		g_boot_info.kernel_addr = pbootimg->kernel_addr;
		g_boot_info.second_addr = pbootimg->second_addr;
		g_boot_info.second_sz = pbootimg->second_sz;
		g_boot_info.ramdisk_addr = pbootimg->ramdisk_addr;
		g_boot_info.bootimg_ramdisk_sz = pbootimg->ramdisk_sz;
		g_boot_info.bootimg_os_version = pbootimg->os_version;

		off = g_boot_info.page_sz;
		if (!range_in_buf(0, off, bootimg_sz) ||
		    !range_in_buf(off, g_boot_info.kernel_sz, bootimg_sz) ||
		    roundup_u32_checked(g_boot_info.kernel_sz, g_boot_info.page_sz, &sec_sz) < 0 ||
		    add_u32_checked(off, sec_sz, &off) < 0 ||
		    !range_in_buf(off, g_boot_info.bootimg_ramdisk_sz, bootimg_sz) ||
		    roundup_u32_checked(g_boot_info.bootimg_ramdisk_sz, g_boot_info.page_sz, &sec_sz) < 0 ||
		    add_u32_checked(off, sec_sz, &off) < 0 ||
		    !range_in_buf(off, g_boot_info.second_sz, bootimg_sz) ||
		    roundup_u32_checked(g_boot_info.second_sz, g_boot_info.page_sz, &sec_sz) < 0 ||
		    add_u32_checked(off, sec_sz, &off) < 0) {
			pal_log_err("boot v%u section out of bounds\n", hdr_ver);
			ret = -1;
			goto fail;
		}
		if (hdr_ver >= BOOT_HEADER_VERSION_ONE) {
			if (!range_in_buf(off, g_boot_info.recovery_dtbo_size, bootimg_sz) ||
			    roundup_u32_checked(g_boot_info.recovery_dtbo_size, g_boot_info.page_sz, &sec_sz) < 0 ||
			    add_u32_checked(off, sec_sz, &off) < 0) {
				pal_log_err("boot v%u recovery_dtbo out of bounds\n", hdr_ver);
				ret = -1;
				goto fail;
			}
		}
		if (hdr_ver == BOOT_HEADER_VERSION_TWO) {
			if (!range_in_buf(off, g_boot_info.dtb_img_size, bootimg_sz) ||
			    roundup_u32_checked(g_boot_info.dtb_img_size, g_boot_info.page_sz, &sec_sz) < 0 ||
			    add_u32_checked(off, sec_sz, &off) < 0) {
				pal_log_err("boot v2 dtb out of bounds\n");
				ret = -1;
				goto fail;
			}
		}
		g_boot_info.bootimg_sz = off;

		platform_parse_bootopt_len(pbootimg->cmdline, BOOTIMG_ARGS_SZ);
		if (pbootimg->extra_cmdline[0] != '\0')
			platform_parse_bootopt_len(pbootimg->extra_cmdline, BOOT_EXTRA_ARGS_SIZE);
		append_bounded_cmdline(pbootimg->cmdline, BOOTIMG_ARGS_SZ);
		append_bounded_cmdline(pbootimg->extra_cmdline, BOOT_EXTRA_ARGS_SIZE);
		break;
	}
	default:
		pal_log_err("invalid boot image version: %u\n", hdr_ver);
		ret = -2;
		goto fail;
	}

	g_boot_info.hdr_loaded = 1;
	pal_log_info("boot layout=%s boot_hdr=v%u(sz=%u,pg=%u) vboot_hdr=v%u(pg=%u,tbl=%u,bc=%u) init_boot_rd=%u\n",
		     get_boot_img_layout_name(),
		     g_boot_info.bootimg_hdr_version,
		     g_boot_info.bootimg_hdr_sz,
		     g_boot_info.page_sz,
		     g_boot_info.vendorboot_hdr_version,
		     g_boot_info.vendor_page_sz,
		     g_boot_info.vendor_ramdisk_table_entry_num,
		     g_boot_info.bootconfig_sz,
		     g_boot_info.initboot_ramdisk_sz);
	return 0;

fail:
	reset_boot_info_keep_state(&keep);
	return ret;
}

int load_bootinfo_bootimg_with_size(void *bootimg_addr, uint32_t bootimg_sz)
{
	int ret;
	struct bootimg_hdr boot_hdr;
	void *bootimg_ptr;
	uint32_t total_ramdisk_sz = 0;

	bootimg_ptr = bootimg_addr ? bootimg_addr : get_img_work_buf("boot");
	if (bootimg_sz == 0 && bootimg_ptr == get_img_work_buf("boot"))
		bootimg_sz = get_img_work_buf_sz("boot");

	ret = bootimg_decap(bootimg_ptr, bootimg_sz);
	if (ret != 0) {
		pal_log_err("boot image decapsulate fail: %d\n", ret);
		return ret;
	}

#define BOOTCONFIG_EXTRA_RESERVE 0x2000U

	if (add_u32_checked(g_boot_info.selected_vendor_ramdisk_sz,
			    get_generic_ramdisk_sz(), &total_ramdisk_sz) < 0 ||
	    add_u32_checked(total_ramdisk_sz, g_boot_info.bootconfig_total_sz,
			    &total_ramdisk_sz) < 0)
		return -EINVAL;
	if (bootimg_uses_bootconfig() &&
	    add_u32_checked(total_ramdisk_sz, BOOTCONFIG_EXTRA_RESERVE,
			    &total_ramdisk_sz) < 0)
		return -EINVAL;

#ifdef LK_RAMDISK_MAX_SIZE
	if (total_ramdisk_sz > LK_RAMDISK_MAX_SIZE) {
		pal_log_err("combined ramdisk too large: 0x%x > 0x%x\n",
			    total_ramdisk_sz, (uint32_t)LK_RAMDISK_MAX_SIZE);
		return -ENOSPC;
	}
#endif

	memset(&boot_hdr, 0, sizeof(boot_hdr));
	boot_hdr.kernel_addr = g_boot_info.kernel_addr;
	boot_hdr.kernel_sz = g_boot_info.kernel_sz;
	boot_hdr.ramdisk_addr = g_boot_info.ramdisk_addr;
#ifdef LK_RAMDISK_MAX_SIZE
	boot_hdr.ramdisk_sz = LK_RAMDISK_MAX_SIZE;
#else
	boot_hdr.ramdisk_sz = total_ramdisk_sz;
#endif
	boot_hdr.tags_addr = g_boot_info.tags_addr;

	if (!boot_hdr.kernel_addr)
#ifdef LK_DYNAMIC_KERNEL_64_MAX_SIZE
		boot_hdr.kernel_addr = KERNEL_MBLOCK_LIMIT - LK_DYNAMIC_KERNEL_64_MAX_SIZE;
#else
		boot_hdr.kernel_addr = KERNEL_MBLOCK_LIMIT - LK_KERNEL_64_MAX_SIZE;
#endif
	if (!boot_hdr.ramdisk_addr)
		boot_hdr.ramdisk_addr = KERNEL_MBLOCK_LIMIT - ROUNDUP(boot_hdr.ramdisk_sz, PAGE_SIZE);
	if (!boot_hdr.tags_addr)
		boot_hdr.tags_addr = KERNEL_MBLOCK_LIMIT - DTB_MAX_SIZE;

	mboot_allocate_bootimg_from_mblock(&boot_hdr);

	g_boot_info.kernel_addr = boot_hdr.kernel_addr;
	g_boot_info.ramdisk_addr = boot_hdr.ramdisk_addr;
	g_boot_info.tags_addr = boot_hdr.tags_addr;

	setup_kernel_fdt((void *)(uintptr_t)g_boot_info.tags_addr);
	switch (g_boot_info.bootimg_hdr_version) {
	case BOOT_HEADER_VERSION_FOUR:
	case BOOT_HEADER_VERSION_THREE:
		ret = decap_dtb_from_vendorbootimg(
			(void *)(uintptr_t)g_boot_info.vendorbootimg_load_addr);
		break;
	case BOOT_HEADER_VERSION_TWO:
		ret = decap_dtb_from_bootimg(
			(void *)(uintptr_t)g_boot_info.bootimg_load_addr);
		if (ret == 0)
			ret = decap_dtbo_from_bootimg(
				(void *)(uintptr_t)g_boot_info.bootimg_load_addr);
		break;
	case BOOT_HEADER_VERSION_ONE:
		ret = decap_dtb_from_kernel(
			(void *)(uintptr_t)g_boot_info.bootimg_load_addr);
		if (ret == 0)
			ret = decap_dtbo_from_bootimg(
				(void *)(uintptr_t)g_boot_info.bootimg_load_addr);
		break;
	case BOOT_HEADER_VERSION_ZERO:
		ret = decap_dtb_from_kernel(
			(void *)(uintptr_t)g_boot_info.bootimg_load_addr);
		break;
	default:
		ret = -2;
		break;
	}
	return ret;
}

int load_bootinfo_bootimg(void *bootimg_addr)
{
	return load_bootinfo_bootimg_with_size(bootimg_addr, 0);
}

uint32_t bootimg_hdr_valid(uint8_t *buf)
{
	if (!buf)
		return 0;
	return memcmp(buf, BOOTIMG_MAGIC, BOOTIMG_MAGIC_SZ) == 0 ? 1U : 0U;
}

uint32_t vendor_bootimg_hdr_valid(const uint8_t *buf)
{
	if (!buf)
		return 0;
	return memcmp(buf, VENDOR_BOOT_MAGIC, VENDOR_BOOT_MAGIC_SIZE) == 0 ? 1U : 0U;
}

uint32_t init_bootimg_hdr_valid(const uint8_t *buf, uint32_t buf_sz)
{
	const struct boot_img_hdr_v4 *hdr;

	if (!buf)
		return 0;
	if (buf_sz != 0 && buf_sz < BOOT_IMAGE_HEADER_V4_PAGESIZE)
		return 0;
	if (memcmp(buf, BOOTIMG_MAGIC, BOOTIMG_MAGIC_SZ) != 0)
		return 0;
	hdr = (const struct boot_img_hdr_v4 *)buf;
	if (hdr->header_version != BOOT_HEADER_VERSION_FOUR)
		return 0;
	if (hdr->kernel_size != 0)
		return 0;
	if (hdr->header_size != 0 &&
	    (hdr->header_size < BOOT_IMAGE_HEADER_V4_SIZE ||
	     hdr->header_size > BOOT_IMAGE_HEADER_V4_PAGESIZE))
		return 0;
	return 1;
}

uint32_t bootimg_has_separate_vendor_boot(uint32_t hdr_ver)
{
	return (hdr_ver == BOOT_HEADER_VERSION_THREE ||
		hdr_ver == BOOT_HEADER_VERSION_FOUR) ? 1U : 0U;
}

uint32_t bootimg_is_init_boot_candidate(uint32_t hdr_ver)
{
	return (hdr_ver == BOOT_HEADER_VERSION_FOUR) ? 1U : 0U;
}

uint32_t mkimg_hdr_valid(uint8_t *buf)
{
	union mkimg_hdr *l_mkimg_hdr = (union mkimg_hdr *)buf;

	if (l_mkimg_hdr->info.magic == MKIMG_MAGIC)
		return 1;
	return 0;
}

uint32_t load_bootimg_hdr(uint32_t bootimg_type)
{
	char *part_name = NULL;
	ssize_t len;
	union mkimg_hdr mkimg_hdr_inst;
	struct bootimg_hdr boot_hdr;

	if (g_boot_info.hdr_loaded)
		return 0;

	part_name = get_bootimg_partition_name(bootimg_type);
	if (part_name == NULL) {
		pal_log_err("unknown boot image type: 0x%x\n", bootimg_type);
		return -1;
	}

	len = partition_read(part_name, (off_t)0, (uint8_t *)&boot_hdr, sizeof(boot_hdr));
	if (len != (ssize_t)sizeof(boot_hdr)) {
		pal_log_err("boot image load fail: %ld\n", (long)len);
		return -1;
	}

	if (!bootimg_hdr_valid((uint8_t *)&boot_hdr)) {
		pal_log_err("invalid boot image header\n");
		return -1;
	}

	if (boot_hdr.header_version > BOOT_HEADER_VERSION_FOUR) {
		pal_log_err("unsupported boot image header version: %u\n",
			    boot_hdr.header_version);
		return -1;
	}

	if (boot_hdr.header_version <= BOOT_HEADER_VERSION_TWO) {
		len = partition_read(part_name, (off_t)BOOTIMG_HDR_SZ,
				     (uint8_t *)&mkimg_hdr_inst,
				     sizeof(mkimg_hdr_inst.info));
		if (len != (ssize_t)sizeof(mkimg_hdr_inst.info)) {
			pal_log_err("mkimg header load fail: %ld\n", (long)len);
			return -1;
		}
		if (mkimg_hdr_valid((uint8_t *)&mkimg_hdr_inst))
			g_boot_info.kernel_with_mkimg_hdr = 1;
		platform_parse_bootopt_len(boot_hdr.cmdline, BOOTIMG_ARGS_SZ);
	} else {
		const struct boot_img_hdr_v4 *v4 =
			(const struct boot_img_hdr_v4 *)&boot_hdr;
		platform_parse_bootopt_len(v4->cmdline, sizeof(v4->cmdline));
	}

	g_boot_info.bootimg_hdr_version = boot_hdr.header_version;
	g_boot_info.hdr_loaded = 1;
	g_boot_info.type = bootimg_type;
	return 0;
}

uint32_t get_recovery_dtbo_sz(void)
{
	PAL_ASSERT(g_boot_info.hdr_loaded);
	return g_boot_info.recovery_dtbo_size;
}

uint64_t get_recovery_dtbo_offset(void)
{
	PAL_ASSERT(g_boot_info.hdr_loaded);
	return g_boot_info.recovery_dtbo_offset;
}

uint32_t get_page_sz(void)
{
	PAL_ASSERT(g_boot_info.hdr_loaded);
	return g_boot_info.page_sz;
}

uint32_t get_vendor_page_sz(void)
{
	PAL_ASSERT(g_boot_info.hdr_loaded);
	return g_boot_info.vendor_page_sz;
}

uint32_t get_kernel_target_addr(void)
{
	PAL_ASSERT(g_boot_info.hdr_loaded);
	return g_boot_info.kernel_addr;
}

uint32_t get_kernel_addr(void)
{
	PAL_ASSERT(g_boot_info.hdr_loaded);
	return g_boot_info.bootimg_load_addr + g_boot_info.page_sz;
}

int32_t get_kernel_sz(void)
{
	uint32_t aligned = 0;

	PAL_ASSERT(g_boot_info.hdr_loaded);
	if (g_boot_info.page_sz == 0)
		return 0;
	if (roundup_u32_checked(g_boot_info.kernel_sz, g_boot_info.page_sz, &aligned) < 0)
		return 0;
	return (int32_t)aligned;
}

uint32_t get_kernel_real_sz(void)
{
	PAL_ASSERT(g_boot_info.hdr_loaded);
	return g_boot_info.kernel_sz;
}

uint32_t get_ramdisk_target_addr(void)
{
	PAL_ASSERT(g_boot_info.hdr_loaded);
	return g_boot_info.ramdisk_addr;
}

uint32_t get_bootimg_sz(void)
{
	PAL_ASSERT(g_boot_info.hdr_loaded);
	return g_boot_info.bootimg_sz;
}

uint32_t get_tags_addr(void)
{
	PAL_ASSERT(g_boot_info.hdr_loaded);
	return g_boot_info.tags_addr;
}

uint32_t get_os_version(void)
{
	PAL_ASSERT(g_boot_info.hdr_loaded);
	return g_boot_info.bootimg_os_version;
}

uint32_t get_header_version(void)
{
	PAL_ASSERT(g_boot_info.hdr_loaded);
	return g_boot_info.bootimg_hdr_version;
}

uint32_t get_header_size(void)
{
	PAL_ASSERT(g_boot_info.hdr_loaded);
	return g_boot_info.bootimg_hdr_sz;
}

uint32_t get_boot_img_layout(void)
{
	return g_boot_info.layout;
}

const char *get_boot_img_layout_name(void)
{
	switch (g_boot_info.layout) {
	case BOOT_LAYOUT_V0:
		return "boot-v0";
	case BOOT_LAYOUT_V1:
		return "boot-v1";
	case BOOT_LAYOUT_V2:
		return "boot-v2";
	case BOOT_LAYOUT_V3_VENDOR_BOOT:
		return "boot-v3+vendor_boot";
	case BOOT_LAYOUT_V4_VENDOR_BOOT:
		return "boot-v4+vendor_boot";
	case BOOT_LAYOUT_V4_INIT_VENDOR_BOOT:
		return "boot-v4+init_boot+vendor_boot";
	default:
		return "unknown";
	}
}

uint32_t get_vendor_boot_hdr_version(void)
{
	return g_boot_info.vendorboot_hdr_version;
}

uint32_t get_vendor_boot_hdr_size(void)
{
	return g_boot_info.vendorboot_hdr_sz;
}

uint32_t get_vendor_ramdisk_table_entry_num(void)
{
	return g_boot_info.vendor_ramdisk_table_entry_num;
}

uint32_t get_init_boot_hdr_version(void)
{
	return g_boot_info.initboot_hdr_version;
}

uint32_t get_init_boot_ramdisk_sz(void)
{
	return g_boot_info.initboot_ramdisk_sz;
}

uint32_t get_boot_signature_sz(void)
{
	return g_boot_info.boot_signature_sz;
}

uint32_t get_init_boot_signature_sz(void)
{
	return g_boot_info.initboot_signature_sz;
}

uint32_t get_bootconfig_addr(void)
{
	return g_boot_info.bootconfig_addr;
}

uint32_t get_bootconfig_sz(void)
{
	return g_boot_info.bootconfig_sz;
}

uint32_t get_bootconfig_total_sz(void)
{
	return g_boot_info.bootconfig_total_sz;
}

int bootimg_is_gki_boot(void)
{
	return (g_boot_info.hdr_loaded &&
		g_boot_info.bootimg_hdr_version >= BOOT_HEADER_VERSION_THREE);
}

int bootimg_uses_bootconfig(void)
{
	return (g_boot_info.hdr_loaded &&
		(g_boot_info.bootimg_hdr_version >= BOOT_HEADER_VERSION_FOUR ||
		 g_boot_info.bootconfig_sz > 0));
}

static int bc_append_bytes(char *buf, uint32_t cap, uint32_t *len,
			   const char *src, uint32_t n)
{
	uint32_t next;

	if (add_u32_checked(*len, n, &next) < 0 || next >= cap)
		return -1;
	memcpy(buf + *len, src, n);
	*len = next;
	buf[*len] = '\0';
	return 0;
}

static int bc_val_needs_quotes(const char *val, uint32_t vlen)
{
	uint32_t i;

	if (vlen == 0)
		return 1;
	for (i = 0; i < vlen; i++) {
		unsigned char c = (unsigned char)val[i];
		int ok = ((c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') ||
			  (c >= '0' && c <= '9') || c == '_' || c == '.' || c == '-');
		if (!ok)
			return 1;
	}
	return 0;
}

static int bc_append_androidboot_tok(char *bc_buf, uint32_t bc_cap, uint32_t *bc_len,
				    const char *tok, uint32_t tok_len)
{
	const char *eq = NULL;
	uint32_t i;

	for (i = 0; i < tok_len; i++) {
		if (tok[i] == '=') {
			eq = tok + i;
			break;
		}
	}
	if (!eq) {
		if (bc_append_bytes(bc_buf, bc_cap, bc_len, tok, tok_len) < 0 ||
		    bc_append_bytes(bc_buf, bc_cap, bc_len, "\n", 1) < 0)
			return -1;
		return 0;
	}

	{
		uint32_t klen = (uint32_t)(eq - tok);
		const char *val = eq + 1;
		uint32_t vlen = tok_len - klen - 1;
		int quoted = (vlen >= 2 && val[0] == '"' && val[vlen - 1] == '"');

		if (bc_append_bytes(bc_buf, bc_cap, bc_len, tok, klen) < 0 ||
		    bc_append_bytes(bc_buf, bc_cap, bc_len, " = ", 3) < 0)
			return -1;
		if (!quoted && bc_val_needs_quotes(val, vlen)) {
			if (bc_append_bytes(bc_buf, bc_cap, bc_len, "\"", 1) < 0)
				return -1;
			for (i = 0; i < vlen; i++) {
				if (val[i] == '"' || val[i] == '\\') {
					if (bc_append_bytes(bc_buf, bc_cap, bc_len, "\\", 1) < 0)
						return -1;
				}
				if (bc_append_bytes(bc_buf, bc_cap, bc_len, &val[i], 1) < 0)
					return -1;
			}
			if (bc_append_bytes(bc_buf, bc_cap, bc_len, "\"", 1) < 0)
				return -1;
		} else {
			if (bc_append_bytes(bc_buf, bc_cap, bc_len, val, vlen) < 0)
				return -1;
		}
		if (bc_append_bytes(bc_buf, bc_cap, bc_len, "\n", 1) < 0)
			return -1;
	}
	return 0;
}

int bootconfig_finalize(uint32_t ramdisk_addr, uint32_t ramdisk_sz,
			uint32_t ramdisk_max_sz, const char *cmdline,
			char *out_cmdline, uint32_t out_cmdline_sz,
			uint32_t *out_ramdisk_sz)
{
	char *bc_buf = NULL;
	uint32_t bc_cap;
	uint32_t bc_len = 0;
	uint32_t out_len = 0;
	uint32_t base_rd_sz = ramdisk_sz;
	uint32_t existing_bc_sz = 0;
	uint32_t existing_data_sz = 0;
	const uint8_t *existing_data = NULL;
	uint8_t *existing_copy = NULL;
	int has_bc_tok = 0;
	const char *p;
	int ret = 0;

	if (out_ramdisk_sz)
		*out_ramdisk_sz = ramdisk_sz;
	if (!bootimg_uses_bootconfig())
		return 0;
	if (!ramdisk_addr || !cmdline || !out_cmdline || out_cmdline_sz < 16U || !out_ramdisk_sz)
		return -1;

	existing_bc_sz = g_boot_info.bootconfig_total_sz;
	if (existing_bc_sz > 0) {
		if (existing_bc_sz > ramdisk_sz)
			return -1;
		base_rd_sz = ramdisk_sz - existing_bc_sz;
		existing_data = (const uint8_t *)(uintptr_t)(ramdisk_addr + base_rd_sz);
		if (bootconfig_has_trailer(existing_data, existing_bc_sz)) {
			uint32_t stored_sz = read_le32(existing_data + existing_bc_sz - BOOTCONFIG_TRAILER_SIZE);
			if (stored_sz > existing_bc_sz - BOOTCONFIG_TRAILER_SIZE)
				return -1;
			existing_data = existing_data + (existing_bc_sz - BOOTCONFIG_TRAILER_SIZE - stored_sz);
			existing_data_sz = stored_sz;
			while (existing_data_sz > 0 && existing_data[existing_data_sz - 1] == '\0')
				existing_data_sz--;
		} else {
			existing_data_sz = existing_bc_sz;
		}
	}

	bc_cap = out_cmdline_sz + existing_data_sz + 256U;
	bc_buf = (char *)malloc(bc_cap);
	if (!bc_buf)
		return -1;
	bc_buf[0] = '\0';
	out_cmdline[0] = '\0';

	if (existing_data_sz > 0) {
		existing_copy = (uint8_t *)malloc(existing_data_sz);
		if (!existing_copy) {
			ret = -1;
			goto out;
		}
		memcpy(existing_copy, existing_data, existing_data_sz);
	}

	p = cmdline;
	while (*p != '\0') {
		const char *start;
		uint32_t tok_len;
		int in_quote = 0;

		while (*p == ' ' || *p == '\t' || *p == '\n')
			p++;
		if (*p == '\0')
			break;
		start = p;
		while (*p != '\0' && (in_quote || (*p != ' ' && *p != '\t' && *p != '\n'))) {
			if (*p == '"')
				in_quote = !in_quote;
			p++;
		}
		tok_len = (uint32_t)(p - start);
		if (tok_len >= 12U && memcmp(start, "androidboot.", 12) == 0) {
			if (bc_append_androidboot_tok(bc_buf, bc_cap, &bc_len, start, tok_len) < 0) {
				ret = -1;
				goto out;
			}
		} else {
			if (tok_len == 10U && memcmp(start, "bootconfig", 10) == 0)
				has_bc_tok = 1;
			if (out_len > 0 && bc_append_bytes(out_cmdline, out_cmdline_sz, &out_len, " ", 1) < 0) {
				ret = -1;
				goto out;
			}
			if (bc_append_bytes(out_cmdline, out_cmdline_sz, &out_len, start, tok_len) < 0) {
				ret = -1;
				goto out;
			}
		}
	}

	if (existing_copy && existing_data_sz > 0) {
		if (bc_len > 0 && bc_buf[bc_len - 1] != '\n') {
			if (bc_append_bytes(bc_buf, bc_cap, &bc_len, "\n", 1) < 0) {
				ret = -1;
				goto out;
			}
		}
		if (bc_append_bytes(bc_buf, bc_cap, &bc_len, (const char *)existing_copy, existing_data_sz) < 0) {
			ret = -1;
			goto out;
		}
		if (bc_buf[bc_len - 1] != '\n') {
			if (bc_append_bytes(bc_buf, bc_cap, &bc_len, "\n", 1) < 0) {
				ret = -1;
				goto out;
			}
		}
	}

	if (bc_len == 0) {
		ret = 0;
		goto out;
	}

	if (!has_bc_tok) {
		if (out_len > 0 && bc_append_bytes(out_cmdline, out_cmdline_sz, &out_len, " ", 1) < 0) {
			ret = -1;
			goto out;
		}
		if (bc_append_bytes(out_cmdline, out_cmdline_sz, &out_len, "bootconfig", 10) < 0) {
			ret = -1;
			goto out;
		}
	}

	{
		uint32_t pad = (4U - (bc_len & 3U)) & 3U;
		uint32_t aligned_sz;
		uint32_t total_bc;
		uint32_t final_rd;
		uint32_t sum;
		uint8_t *dst = (uint8_t *)(uintptr_t)(ramdisk_addr + base_rd_sz);

		if (add_u32_checked(bc_len, pad, &aligned_sz) < 0 ||
		    add_u32_checked(aligned_sz, BOOTCONFIG_TRAILER_SIZE, &total_bc) < 0 ||
		    add_u32_checked(base_rd_sz, total_bc, &final_rd) < 0) {
			ret = -1;
			goto out;
		}
		if (ramdisk_max_sz != 0 && final_rd > ramdisk_max_sz) {
			pal_log_err("bootconfig overflow: %u > %u\n", final_rd, ramdisk_max_sz);
			ret = -1;
			goto out;
		}
		memcpy(dst, bc_buf, bc_len);
		if (pad > 0)
			memset(dst + bc_len, 0, pad);
		sum = bootconfig_checksum(dst, aligned_sz);
		write_le32(dst + aligned_sz, aligned_sz);
		write_le32(dst + aligned_sz + 4, sum);
		memcpy(dst + aligned_sz + 8, BOOTCONFIG_MAGIC, BOOTCONFIG_MAGIC_SIZE);

		g_boot_info.bootconfig_addr = (uint32_t)(uintptr_t)dst;
		g_boot_info.bootconfig_total_sz = total_bc;
		*out_ramdisk_sz = final_rd;
		ret = 1;
	}

out:
	if (existing_copy)
		free(existing_copy);
	free(bc_buf);
	return ret;
}

uint32_t get_main_dtb_size(void)
{
	if (!g_boot_info.hdr_loaded)
		pal_log_err("%s: g_boot_info.hdr_loaded is 0\n", __func__);
	return g_boot_info.dtb_img_size;
}

uint32_t get_main_dtb_load_addr(void)
{
	if (!g_boot_info.hdr_loaded)
		pal_log_err("%s: g_boot_info.hdr_loaded is 0\n", __func__);
	return g_boot_info.dtb_load_addr;
}

uint32_t get_dtbo_load_addr(void)
{
	return g_boot_info.dtbo_load_addr;
}

uint32_t get_dtbo_img_size(void)
{
	return g_boot_info.dtbo_img_size;
}

void set_bootimg_loaded(uint32_t addr)
{
	(void)addr;
	PAL_ASSERT(g_boot_info.hdr_loaded);
	g_boot_info.img_loaded = 1;
}

void set_recovery_dtbo_loaded(void)
{
	g_boot_info.recovery_dtbo_loaded = 1;
}

uint32_t get_recovery_dtbo_loaded(void)
{
	return g_boot_info.recovery_dtbo_loaded;
}

void set_bootimg_verified(void)
{
	g_boot_info.verified = 1;
}

void set_bootimg_verify_skipped(void)
{
	g_boot_info.vfy_skipped = 1;
}

uint32_t get_bootimg_load_addr(void)
{
	return g_boot_info.bootimg_load_addr;
}

void set_dtbo_load_addr(uint32_t dtbo_load_addr)
{
	assert(dtbo_load_addr != 0);
	g_boot_info.dtbo_load_addr = dtbo_load_addr;
}

void set_dtbo_img_size(uint32_t dtbo_img_size)
{
	assert(dtbo_img_size != 0);
	g_boot_info.dtbo_img_size = dtbo_img_size;
}

void set_recovery_img_loaded(void)
{
	g_boot_info.recovery_img_loaded = 1;
}

uint32_t get_recovery_img_loaded(void)
{
	return g_boot_info.recovery_img_loaded;
}
