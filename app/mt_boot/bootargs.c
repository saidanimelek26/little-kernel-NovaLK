/* Copyright Statement:
*
* This software/firmware and related documentation ("MediaTek Software") are
* protected under relevant copyright laws. The information contained herein
* is confidential and proprietary to MediaTek Inc. and/or its licensors.
* Without the prior written permission of MediaTek inc. and/or its licensors,
* any reproduction, modification, use or disclosure of MediaTek Software,
* and information contained herein, in whole or in part, shall be strictly prohibited.
*/
/* MediaTek Inc. (C) 2018. All rights reserved.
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
#include <stdio.h>
#include <stdlib.h>
#include <stddef.h>
#include <assert.h>
#include <bootargs.h>
#include <errno.h>
#include <string.h>
#include <pal_log.h>
#include <kernel/thread.h>
#include <video.h>
#include <libfdt.h>

#define CMDLINE_OVERFLOW_STR	"[ERROR] CMDLINE overflow"

static char g_cmdline[CMDLINE_LEN];
static uint8_t bootargs_inited;
static char *cmdline_tail = g_cmdline;
static char *cmdline_end = g_cmdline + CMDLINE_LEN;

/* define sensitive parameters to be cleared */
static const char *cmdline_clear_list[] = {
	"androidboot.serialno=",
	NULL
};

static inline void validate_cmdline_boundary(const char *tail, const char *end)
{
	if (tail >= end) {
		pal_log_err(CMDLINE_OVERFLOW_STR"\n");
		video_printf(CMDLINE_OVERFLOW_STR" \n");
		panic(CMDLINE_OVERFLOW_STR);
	}
}
void bootargs_init(void *fdt)
{
#ifdef DEVICE_TREE_SUPPORT
	int offset;
	int len, n;
	const void *fdt_bootargs = NULL;
	const void *fdt_bootargs_ext = NULL;
	char *temp_ptr = NULL;
	uint32_t g_cmdline_strlen;

	assert(fdt);
	enter_critical_section();
	if (bootargs_inited == 1) {
		pal_log_err("bootargs has been initialized\n");
		goto exit;
	}
	if (fdt == 0) {
		pal_log_err("Device Tree is not inited!\n");
		panic("fdt is NULL");
	}
	/* g_cmdline is filled with parameters before bootargs_init is called */
	if (g_cmdline[0] != 0x0) {
		g_cmdline_strlen = strlen(g_cmdline);
		temp_ptr = (char *)malloc(g_cmdline_strlen + 1);
		assert(temp_ptr);
		n = snprintf(temp_ptr, (g_cmdline_strlen + 1), "%s", g_cmdline);
		if (n < 0)
			dprintf(INFO, "snprintf error in %s:%d\n", __FILE__, __LINE__);
	}
	/* Reset cmdline_tail */
	cmdline_tail = g_cmdline;
	offset = fdt_path_offset(fdt, "/chosen");
	fdt_bootargs = fdt_getprop(fdt, offset,
			"bootargs", &len);
	assert(fdt_bootargs);
	n = snprintf(cmdline_tail, CMDLINE_LEN, "%s", (char *)fdt_bootargs);
	if (n < 0)
		dprintf(INFO, "snprintf error in %s:%d\n", __FILE__, __LINE__);
	else
		cmdline_tail += n;
	/*
	 * According to DeviceTreeOverlayGuide.pdf, bootloader should
	 * concatenate bootargs in main dtb with bootargs_ext in dtbo.
	 */
	fdt_bootargs_ext = fdt_getprop(fdt, offset,
			"bootargs_ext", &len);
	if (fdt_bootargs_ext != NULL) {
		if (*(char *)fdt_bootargs_ext != 0) {
			n = snprintf(cmdline_tail, cmdline_end - cmdline_tail, " %s", (char *)fdt_bootargs_ext);
			if (n < 0)
				dprintf(INFO, "snprintf error in %s:%d\n", __FILE__, __LINE__);
			else
				cmdline_tail += n;
		}
	}
	if (temp_ptr != 0) {
		if (temp_ptr[0] != ' ' && cmdline_tail > g_cmdline && cmdline_tail[-1] != ' ' &&
		    cmdline_tail + 1 < cmdline_end)
			*cmdline_tail++ = ' ';
		n = snprintf(cmdline_tail, cmdline_end - cmdline_tail, "%s", temp_ptr);
		if (n < 0)
			dprintf(INFO, "snprintf error in %s:%d\n", __FILE__, __LINE__);
		else if (cmdline_tail + n < cmdline_end)
			cmdline_tail += n;
		else
			cmdline_tail = cmdline_end - 1;
	}

	bootargs_inited = 1;
exit:
	if (temp_ptr)
		free(temp_ptr);
	exit_critical_section();
#else
	UNUSED(fdt);
#endif /* DEVICE_TREE_SUPPORT */
}

char *cmdline_get(void)
{
	return g_cmdline;
}

void cmdline_print(void)
{
	int i;
	int temp_cmd_len = CMDLINE_LEN / 16;
	int cmd_len = 0;
	char *temp_cmdline = NULL;
#ifdef USER_LOAD
	bool ret;

	ret = cmdline_clear_string();
	if (!ret)
		pal_log_err("cmdline clear not ok\n");
#endif

	cmd_len = strlen(g_cmdline);
	pal_log_err("g_cmdline size: %d\n", cmd_len);

	temp_cmdline = (char *)malloc(temp_cmd_len);
	if (!temp_cmdline) {
		pal_log_err("temp_cmdline malloc fail\n");
		goto exit;
	}

	enter_critical_section();

	for (i = 0; i < (cmd_len / (temp_cmd_len - 1)) + 1; i++) {
		strncpy(temp_cmdline, &g_cmdline[(temp_cmd_len - 1) * i], (temp_cmd_len - 1));
		temp_cmdline[temp_cmd_len - 1] = '\0';
		if (i == 0)
			pal_log_err("cmdline: %s\n", temp_cmdline);
		else
			pal_log_err("       : %s\n", temp_cmdline);
	}

	exit_critical_section();

exit:
	if (temp_cmdline)
		free(temp_cmdline);
}

bool cmdline_append(const char *append_string)
{
	unsigned int append_string_len;

	enter_critical_section();
	append_string_len = strlen(append_string);
	validate_cmdline_boundary((cmdline_tail + append_string_len + 1), cmdline_end);
	*cmdline_tail++ = ' ';
	*cmdline_tail = '\0';
	strncat(cmdline_tail, append_string, cmdline_end - cmdline_tail);
	cmdline_tail += append_string_len;
	exit_critical_section();
	return true;
}

bool cmdline_overwrite(const char *overwrite_string)
{
	size_t cmd_len;

	if (!overwrite_string)
		return false;
	cmd_len = strlen(overwrite_string);
	if (cmd_len > CMDLINE_LEN - 1) {
		pal_log_err(CMDLINE_OVERFLOW_STR"\n");
		panic(CMDLINE_OVERFLOW_STR);
		return false;
	}
	enter_critical_section();
	memcpy(g_cmdline, overwrite_string, cmd_len);
	g_cmdline[cmd_len] = '\0';
	cmdline_tail = g_cmdline + cmd_len;
	exit_critical_section();
	return true;
}

static int find_cmdline_token(const char *buf, const char *key, size_t *out_len)
{
	const char *p = buf;
	size_t klen;
	int match_prefix;

	if (!buf || !key || key[0] == '\0')
		return -1;
	klen = strlen(key);
	match_prefix = (key[klen - 1] == '=');

	while (*p != '\0') {
		const char *start;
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
		if (match_prefix) {
			if ((size_t)(p - start) >= klen && strncmp(start, key, klen) == 0) {
				if (out_len)
					*out_len = (size_t)(p - start);
				return (int)(start - buf);
			}
		} else {
			if ((size_t)(p - start) == klen && strncmp(start, key, klen) == 0) {
				if (out_len)
					*out_len = (size_t)(p - start);
				return (int)(start - buf);
			}
		}
	}
	return -1;
}

bool cmdline_has_token(const char *token)
{
	int off;

	enter_critical_section();
	off = find_cmdline_token(g_cmdline, token, NULL);
	exit_critical_section();
	return (off >= 0);
}

bool cmdline_set_kv(const char *key, const char *value)
{
	char *tmp;
	size_t klen;
	size_t vlen;
	size_t old_len = 0;
	int off;
	int n;
	size_t prefix_len;
	size_t suffix_off;
	size_t suffix_len;

	if (!key || !value || key[0] == '\0')
		return false;
	klen = strlen(key);
	vlen = strlen(value);
	if (key[klen - 1] != '=')
		return false;

	tmp = (char *)malloc(CMDLINE_LEN);
	if (!tmp)
		return false;

	enter_critical_section();
	off = find_cmdline_token(g_cmdline, key, &old_len);
	if (off < 0) {
		size_t cur_len = strlen(g_cmdline);
		size_t need = (cur_len > 0 ? 1U : 0U) + klen + vlen;
		if (cur_len + need >= CMDLINE_LEN) {
			exit_critical_section();
			free(tmp);
			pal_log_err(CMDLINE_OVERFLOW_STR"\n");
			return false;
		}
		if (cur_len > 0)
			g_cmdline[cur_len++] = ' ';
		memcpy(g_cmdline + cur_len, key, klen);
		memcpy(g_cmdline + cur_len + klen, value, vlen);
		cur_len += klen + vlen;
		g_cmdline[cur_len] = '\0';
		cmdline_tail = g_cmdline + cur_len;
		exit_critical_section();
		free(tmp);
		return true;
	}

	prefix_len = (size_t)off;
	suffix_off = prefix_len + old_len;
	suffix_len = strlen(g_cmdline + suffix_off);
	if (prefix_len + klen + vlen + suffix_len >= CMDLINE_LEN) {
		exit_critical_section();
		free(tmp);
		pal_log_err(CMDLINE_OVERFLOW_STR"\n");
		return false;
	}
	memcpy(tmp, g_cmdline, prefix_len);
	n = snprintf(tmp + prefix_len, CMDLINE_LEN - prefix_len, "%s%s%s",
		     key, value, g_cmdline + suffix_off);
	if (n >= 0 && prefix_len + (size_t)n < CMDLINE_LEN) {
		size_t total = prefix_len + (size_t)n;
		memcpy(g_cmdline, tmp, total + 1);
		cmdline_tail = g_cmdline + total;
	}
	exit_critical_section();
	free(tmp);
	return (n >= 0);
}

bool cmdline_clear_string(void)
{
	unsigned int i = 0;
	char *ptr = NULL;

	/* search parameters from cmdline */
	for (i = 0; cmdline_clear_list[i] != NULL ; i++) {
		size_t str_len = 0;

		ptr = strstr(g_cmdline, cmdline_clear_list[i]);
		if (ptr == NULL || ptr > cmdline_end) {
			pal_log_err("[cmdline clear] extract %s fails\n", cmdline_clear_list[i]);
			return false;
		}

		/* search 1st "space" character after key match ptr */
		while (*(char *)(ptr+str_len) != ' ' && (ptr + str_len) < cmdline_end) str_len++;

		pal_log_err("[cmdline clear] clear str size=%d\n", str_len);
		memset(ptr, 0x78, str_len); //clear as xxxx
		memcpy(ptr, cmdline_clear_list[i], strlen(cmdline_clear_list[i]));
	}

	return true;
}
