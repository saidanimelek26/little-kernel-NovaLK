#ifndef __FLEUR_BOARD_H__
#define __FLEUR_BOARD_H__

void fleur_board_id_init(void);
void fleur_append_cmdline(void);
const char *fleur_get_board_str(void);
const char *fleur_get_hwc(void);
const char *fleur_get_sku(void);
const char *fleur_get_hwversion(void);
const char *fleur_get_hwlevel_str(void);
int fleur_get_hwlevel(void);
int fleur_get_battery_id(void);

#endif
