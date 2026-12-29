#ifndef __MT6357_PULSE_CHARGER_H
#define __MT6357_PULSE_CHARGER_H

#ifdef MTK_MT6357_PULSE_CHARGER_SUPPORT
int mt6357_chg_probe(void);
#else
static inline int mt6357_chg_probe(void)
{
	return 0;
}
#endif

#endif /* __MT6357_PULSE_CHARGER_H */
