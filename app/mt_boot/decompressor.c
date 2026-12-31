/* Copyright Statement:
*
* This software/firmware and related documentation ("MediaTek Software") are
* protected under relevant copyright laws. The information contained herein
* is confidential and proprietary to MediaTek Inc. and/or its licensors.
* Without the prior written permission of MediaTek inc. and/or its licensors,
* any reproduction, modification, use or disclosure of MediaTek Software,
* and information contained herein, in whole or in part, shall be strictly prohibited.
*/
/* MediaTek Inc. (C) 2017. All rights reserved.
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

#include <lib/zlib.h>
#include <stdint.h>
#include <string.h>
#include <debug.h>
#include <malloc.h>
#include <platform/mt_gpt.h>	// for get_timer()
#include <iothread.h>
#include <profiling.h>

#define RESERVED		0xe0
#define COMMENT			0x10
#define ORIG_NAME		8
#define EXTRA_FIELD		4
#define HEAD_CRC		2
#define ZALLOC_ALIGNMENT	16

static void *zlib_alloc(void *x, unsigned items, unsigned size)
{
	void *p;

	size *= items;
	size = (size + ZALLOC_ALIGNMENT - 1) & ~(ZALLOC_ALIGNMENT - 1);

	p = malloc (size);
	if (p == NULL)
		dprintf(CRITICAL, "malloc(0x%x) fails in %s\n", size, __func__);
 	return (p);
}

static void zlib_free(void *x, void *addr)
{
	free (addr);
}


int zunzip(unsigned char *src, unsigned long *lenp, void *dst, int dstlen, int offset)
{
	z_stream s;
	int r;

	memset(&s, 0, sizeof(z_stream));

	r = inflateInit2(&s, -MAX_WBITS);
	if (r != Z_OK) {
		dprintf (CRITICAL, "inflateInit2() error, returned %d\n", r);
		return -1;
	}
	s.zalloc = zlib_alloc;
	s.zfree = zlib_free;
	s.next_in = src + offset;
	s.next_out = dst;
	s.avail_in = *lenp - offset;
	s.avail_out = dstlen;
	r = inflate(&s, Z_FINISH);
	if ((r != Z_STREAM_END)) {
		dprintf(CRITICAL, "inflate() error! return %d\n", r);
		inflateEnd(&s);
		return -1;
	}
	*lenp = s.next_out - (unsigned char *) dst;
	inflateEnd(&s);

	return 0;
}

int gunzip(unsigned char *src, unsigned long *lenp, void *dst, int dstlen)
{
	unsigned long i, flags;
	int ret;

	i = 10;
	flags = src[3];

	/* Skip the header of gzip */
	if (src[2] != Z_DEFLATED || (flags & RESERVED) != 0) {
		dprintf (CRITICAL, "gzip header is not correct. Error!\n");
		return -1;
	}
	if ((flags & EXTRA_FIELD) != 0)
		i = 12 + src[10] + (src[11] << 8);
	if ((flags & ORIG_NAME) != 0)
		while (src[i++] != 0)
			;
	if ((flags & COMMENT) != 0)
		while (src[i++] != 0)
			;
	if ((flags & HEAD_CRC) != 0)
		i += 2;

	if (i >= *lenp) {
		dprintf(CRITICAL, "gunzip header is bigger than expectation! Error!\n");
		return -1;
	}

	ret = zunzip(src, lenp, dst, dstlen, i);

	return ret;
}


#define LZ4_LEGACY_MAGIC	0x184c2102U
#define LZ4_FRAME_MAGIC		0x184d2204U
#define ARM64_IMAGE_MAGIC	0x644d5241U

static uint32_t read_le32(const unsigned char *p)
{
	return ((uint32_t)p[0]) |
	       ((uint32_t)p[1] << 8) |
	       ((uint32_t)p[2] << 16) |
	       ((uint32_t)p[3] << 24);
}

static uint16_t read_le16(const unsigned char *p)
{
	return (uint16_t)((uint16_t)p[0] | ((uint16_t)p[1] << 8));
}

static int lz4_decompress_block(const unsigned char *src, uint32_t src_len,
				unsigned char *dst_base, uint32_t dst_off,
				uint32_t dst_cap, uint32_t *out_written)
{
	uint32_t ip = 0;
	uint32_t op = dst_off;

	while (ip < src_len) {
		unsigned char token = src[ip++];
		uint32_t lit_len = (uint32_t)(token >> 4);
		uint32_t match_len;
		uint32_t offset;
		uint32_t i;

		if (lit_len == 15U) {
			unsigned char s;
			do {
				if (ip >= src_len)
					return -1;
				s = src[ip++];
				if (lit_len > 0xffffffffU - s)
					return -1;
				lit_len += s;
			} while (s == 255U);
		}

		if (lit_len > src_len - ip || lit_len > dst_cap - op)
			return -1;
		if (lit_len > 0) {
			memcpy(dst_base + op, src + ip, lit_len);
			ip += lit_len;
			op += lit_len;
		}

		if (ip >= src_len)
			break;
		if (src_len - ip < 2U)
			return -1;
		offset = read_le16(src + ip);
		ip += 2U;
		if (offset == 0U || offset > op)
			return -1;

		match_len = (uint32_t)(token & 0x0fU);
		if (match_len == 15U) {
			unsigned char s;
			do {
				if (ip >= src_len)
					return -1;
				s = src[ip++];
				if (match_len > 0xffffffffU - s)
					return -1;
				match_len += s;
			} while (s == 255U);
		}
		if (match_len > 0xffffffffU - 4U)
			return -1;
		match_len += 4U;

		if (match_len > dst_cap - op)
			return -1;
		for (i = 0; i < match_len; i++)
			dst_base[op + i] = dst_base[op + i - offset];
		op += match_len;
	}

	*out_written = op - dst_off;
	return 0;
}

static int unlz4_legacy(const unsigned char *src, uint32_t inlen,
			unsigned char *dst, uint32_t outlen)
{
	uint32_t ip = 0;
	uint32_t op = 0;

	if (!dst || inlen < 4U)
		return -1;

	while (ip < inlen) {
		uint32_t chunk_sz;
		uint32_t written = 0;

		if (inlen - ip < 4U)
			return -1;
		chunk_sz = read_le32(src + ip);
		ip += 4U;
		if (chunk_sz == LZ4_LEGACY_MAGIC)
			continue;
		if (chunk_sz == 0U || chunk_sz > inlen - ip)
			return -1;
		if (lz4_decompress_block(src + ip, chunk_sz, dst, op, outlen, &written) != 0)
			return -1;
		ip += chunk_sz;
		op += written;
	}

	return (op > 0U) ? 0 : -1;
}

static int unlz4_frame(const unsigned char *src, uint32_t inlen,
		       unsigned char *dst, uint32_t outlen)
{
	uint32_t ip = 4U;
	uint32_t op = 0;
	unsigned char flg;
	int b_csum;
	int has_content_sz;
	int has_dict_id;

	if (!dst || inlen < 7U)
		return -1;

	flg = src[ip++];
	if ((flg >> 6) != 1U)
		return -1;
	b_csum = (flg >> 4) & 1;
	has_content_sz = (flg >> 3) & 1;
	has_dict_id = flg & 1;

	/* skip BD byte */
	if (ip >= inlen)
		return -1;
	ip++;
	if (has_content_sz) {
		if (inlen - ip < 8U)
			return -1;
		ip += 8U;
	}
	if (has_dict_id) {
		if (inlen - ip < 4U)
			return -1;
		ip += 4U;
	}
	/* skip HC byte */
	if (ip >= inlen)
		return -1;
	ip++;

	while (ip < inlen) {
		uint32_t blk_hdr;
		uint32_t blk_len;
		uint32_t written = 0;

		if (inlen - ip < 4U)
			return -1;
		blk_hdr = read_le32(src + ip);
		ip += 4U;
		if (blk_hdr == 0U)
			return 0;

		blk_len = blk_hdr & 0x7fffffffU;
		if (blk_len > inlen - ip)
			return -1;
		if (blk_hdr & 0x80000000U) {
			if (blk_len > outlen - op)
				return -1;
			if (blk_len > 0U)
				memcpy(dst + op, src + ip, blk_len);
			written = blk_len;
		} else {
			if (lz4_decompress_block(src + ip, blk_len, dst, op, outlen, &written) != 0)
				return -1;
		}
		ip += blk_len;
		op += written;

		if (b_csum) {
			if (inlen - ip < 4U)
				return -1;
			ip += 4U;
		}
	}

	return -1;
}

bool decompress_kernel(unsigned char *in, void *out, int inlen, int outlen)
{
	unsigned long lenp;
	uint32_t magic;
	int ret;

	if (!in || !out || inlen <= 0 || outlen <= 0) {
		dprintf(CRITICAL, "decompress_kernel: invalid parameters\n");
		return true;
	}

	lenp = (unsigned long)inlen;
	wake_up_iothread();

	PROFILING_START("decompress_kernel");
	if (inlen >= 4) {
		magic = read_le32(in);
		if (magic == LZ4_LEGACY_MAGIC) {
			ret = unlz4_legacy(in, (uint32_t)inlen, (unsigned char *)out, (uint32_t)outlen);
			if (ret != 0)
				dprintf(CRITICAL, "lz4 legacy decompress failure\n");
			goto done;
		}
		if (magic == LZ4_FRAME_MAGIC) {
			ret = unlz4_frame(in, (uint32_t)inlen, (unsigned char *)out, (uint32_t)outlen);
			if (ret != 0)
				dprintf(CRITICAL, "lz4 frame decompress failure\n");
			goto done;
		}
	}

	if (inlen >= 10 && in[0] == 0x1f && in[1] == 0x8b) {
		ret = gunzip(in, &lenp, out, outlen);
		if (ret != 0)
			dprintf(CRITICAL, "gzip decompress failure\n");
		goto done;
	}

	if (inlen > outlen) {
		dprintf(CRITICAL, "kernel image too large: %d > %d\n", inlen, outlen);
		ret = -1;
		goto done;
	}

	if (inlen >= 0x40 && read_le32(in + 0x38) == ARM64_IMAGE_MAGIC)
		dprintf(INFO, "raw arm64 Image kernel (%d bytes)\n", inlen);
	else
		dprintf(INFO, "raw kernel image (%d bytes)\n", inlen);

	if ((unsigned char *)out != in)
		memmove(out, in, (size_t)inlen);
	ret = 0;

done:
	PROFILING_END();

	wait_for_iothread();

	return (ret != 0);
}

