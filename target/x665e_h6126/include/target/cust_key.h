#ifndef __CUST_KEY_H__
#define __CUST_KEY_H__

#ifndef USE_DTB_NO_DWS
#include <cust_kpd.h>
#else
extern struct keypad_dts_data kpd_dts_data;
#define MT65XX_FACTORY_KEY     (kpd_dts_data.kpd_hw_factory_key)
#define MT65XX_RECOVERY_KEY    (kpd_dts_data.kpd_hw_recovery_key)
#define MTK_PMIC_PWR_KEY       (kpd_dts_data.kpd_hw_pwrkey)
#define MTK_PMIC_RST_KEY       (kpd_dts_data.kpd_hw_rstkey)
#endif

#define MT65XX_META_KEY         42
#define MT_CAMERA_KEY           9

/*
 * Infinix Hot 12i X665E keypad (DTBO fragment 69):
 *   hw key 0 -> KEY_VOLUMEUP
 *   hw key 1 -> KEY_VOLUMEDOWN
 *   hw key 8 -> PMIC power key
 *   hw recovery key = 0 (VOLUMEUP)
 *   hw factory key  = 1 (VOLUMEDOWN)
 */
#define MT65XX_MENU_SELECT_KEY  0
#define MT65XX_MENU_OK_KEY      1
#define MT65XX_BOOT_MENU_KEY    MT65XX_MENU_SELECT_KEY

#endif /* __CUST_KEY_H__ */
