#ifndef __BOARD_H
#define __BOARD_H

#define CONFIG_CFB_CONSOLE
#define CFB_CONSOLE_ON

#define CONFIG_SYS_PROMPT               "LK> "
#define CONFIG_SYS_CBSIZE               256  		 /* Console I/O Buffer Size */

/* Print Buffer Size */
#define CONFIG_SYS_PBSIZE               (CONFIG_SYS_CBSIZE + sizeof(CONFIG_SYS_PROMPT) + 16)

//Project specific header file
#define CFG_DISPLAY_WIDTH       (DISP_GetScreenWidth())
#define CFG_DISPLAY_HEIGHT      (DISP_GetScreenHeight())
#define CFG_DISPLAY_BPP         (DISP_GetScreenBpp())

#define NOVALK_DEVICE_SHORT     "REDMI NOTE 11S"
#define NOVALK_DEVICE_BANNER    "REDMI NOTE 11S  -  FLEUR"
#define NOVALK_DEVICE_MODEL     "Redmi Note 11S (fleur)"
#define NOVALK_SOC_NAME         "MT6781"
#define NOVALK_ODIN_MODEL_STR   "FLEUR"

#endif
