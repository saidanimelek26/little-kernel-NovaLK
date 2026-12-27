#ifndef NOVALK_INPUT_H
#define NOVALK_INPUT_H

#include <platform/mt_typedefs.h>

#define NEV_TAP		0x0001
#define NEV_RELEASE	0x0002
#define NEV_VOLUP	0x0004
#define NEV_VOLDN	0x0008
#define NEV_PWR		0x0010
#define NEV_SWIPE_LEFT	0x0020
#define NEV_SWIPE_RIGHT	0x0040
#define NEV_SWIPE_UP	0x0080
#define NEV_SWIPE_DOWN	0x0100

struct nova_input {
	int touch_ok;
	int down;
	int miss;
	int sx, sy;
	int lx, ly;
	int swiped;
	int up, dn, pwr;
};

void nova_input_init(struct nova_input *in, int touch_ok);
void nova_input_wait_release(int touch_ok, int max_ms);
int  nova_input_poll(struct nova_input *in, int *x, int *y, int *touching);

void nova_haptic_set_enabled(int enabled);
int  nova_haptic_get_enabled(void);
void nova_haptic_pulse(int ms);
void nova_haptic_tick(void);
void nova_haptic_confirm(void);
void nova_haptic_error(void);
void nova_haptic_service(void);
void nova_haptic_stop(void);

#endif
