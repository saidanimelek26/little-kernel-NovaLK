/* Copyright Statement:
*
* This software/firmware and related documentation ("MediaTek Software") are
* protected under relevant copyright laws. The information contained herein
* is confidential and proprietary to MediaTek Inc. and/or its licensors.
* Without the prior written permission of MediaTek inc. and/or its licensors,
* any reproduction, modification, use or disclosure of MediaTek Software,
* and information contained herein, in whole or in part, shall be strictly prohibited.
*/
/* MediaTek Inc. (C) 2019. All rights reserved. */
#if !defined (__BOOT_MENU_H__)
#define __BOOT_MENU_H__

#include <target/board.h>

#define NOVALK_CREDIT_PREFIX	"Developed by "
#define NOVALK_CREDIT_NAME	"Melek Saidani"

#ifndef NOVALK_DEVICE_SHORT
#define NOVALK_DEVICE_SHORT	"REALME C21"
#endif
#ifndef NOVALK_DEVICE_BANNER
#define NOVALK_DEVICE_BANNER	"REALME C21  -  RMX3201"
#endif
#ifndef NOVALK_DEVICE_MODEL
#define NOVALK_DEVICE_MODEL	"Realme C21 (RMX3201)"
#endif
#ifndef NOVALK_SOC_NAME
#define NOVALK_SOC_NAME		"MT6765"
#endif
#ifndef NOVALK_ODIN_MODEL_STR
#define NOVALK_ODIN_MODEL_STR	"RMX3201"
#endif

void boot_menu_select(void);

void novalk_snake_play(int touch_ok);
void novalk_pacman_play(int touch_ok);

void novalk_lock_gate(int touch_ok);
void novalk_lock_settings(int touch_ok);

void novalk_os_run(int touch_ok);
int  novalk_os_run_ex(int touch_ok);

int novalk_consys_probe(char (*lines)[46], int max, int *count);
int novalk_consys_stage2(char (*lines)[46], int max, int *count);
int novalk_consys_stage3(char (*lines)[46], int max, int *count);
int novalk_consys_stage4(char (*lines)[46], int max, int *count);

void novalk_fastboot_ui_show(void);
void novalk_fastboot_ui_usb(int online);
void novalk_fastboot_ui_cmd(const char *cmd);

#ifdef SAMSUNG_ODIN_SUPPORT
void novalk_odin_ui_show(void);
void novalk_odin_ui_usb(int online);
void novalk_odin_ui_status(const char *status, const char *part, int pct, int is_err);
void novalk_odin_ui_log(const char *msg);
void novalk_odin_ui_set_busy(int busy);
#endif

#endif /* __BOOT_MENU_H__ */
