#include <sys/types.h>
#include <debug.h>
#include <err.h>
#include <reg.h>
#include <platform/timer.h>
#include <platform/mt_typedefs.h>
#include <platform/mt_reg_base.h>
#include <platform/mt_gpt.h>
#include <platform/mt_irq.h>
#include <platform/boot_mode.h>
#include <kernel/thread.h>
#include <mt_gic.h>

#define SYST_CNTCV_L        ((volatile U32 *)(SYSTIMER_BASE + 0x0008))
#define SYST7_CON           (SYSTIMER_BASE + 0x0078)
#define SYST7_VAL           (SYSTIMER_BASE + 0x007C)

#define SYST_CON_EN         (1U << 0)
#define SYST_CON_IRQ_EN     (1U << 1)
#define SYST_CON_IRQ_CLR    (1U << 4)

#define SYST_MAX_TICK_CNT   ((U32)0xFFFFFFFF)
#define SYST_MAX_US_TIMEOUT ((U32)330382100)
#define SYST_MAX_MS_TIMEOUT ((U32)330382)

#define SYST_1US_TICK       ((U32)13)
#define SYST_1MS_TICK       ((U32)13000)

#define TIME_TO_TICK_US(us) ((us) * SYST_1US_TICK)
#define TIME_TO_TICK_MS(ms) ((ms) * SYST_1MS_TICK + ((ms) * 520 + (1000 - 1)) / 1000)

#define CFG_HZ              100
#define MAX_REG_MS          SYST_MAX_MS_TIMEOUT
#define MAX_TIMESTAMP_MS    0xFFFFFFFF

static volatile time_t ticks = 0;
static time_t tick_interval;
static platform_timer_callback time_callback;
static void *callback_arg;

static volatile U32 timestamp;
static volatile U32 lastinc;

extern BOOT_ARGUMENT *g_boot_arg;

static void systimer_ack_and_stop(void)
{
	DRV_WriteReg32(SYST7_CON, SYST_CON_IRQ_CLR | SYST_CON_EN);
	DRV_WriteReg32(SYST7_CON, 0);
}

static void systimer_clear_pending(void)
{
	int retry;

	if (!(DRV_Reg32(SYST7_CON) & SYST_CON_IRQ_CLR))
		return;

	systimer_ack_and_stop();
	udelay(1);

	for (retry = 4; retry > 0; retry--) {
		if (!(DRV_Reg32(SYST7_CON) & SYST_CON_IRQ_CLR))
			break;
		systimer_ack_and_stop();
		udelay(1);
	}
}

static enum handler_return timer_irq(void *arg)
{
	ticks += tick_interval;
	return time_callback(callback_arg, ticks);
}

U32 gpt4_get_current_tick(void)
{
	U32 cnt1, cnt2, cnt3, value1;

	cnt1 = *SYST_CNTCV_L;
	cnt2 = *SYST_CNTCV_L;
	cnt3 = *SYST_CNTCV_L;
	if (cnt2 < cnt1) {
		if (cnt1 < cnt3)
			value1 = cnt1;
		else
			value1 = ((cnt2 > cnt3) ? cnt2 : cnt3);
	} else {
		if (cnt2 < cnt3)
			value1 = cnt2;
		else
			value1 = ((cnt1 > cnt3) ? cnt1 : cnt3);
	}
	return value1;
}

bool gpt4_timeout_tick(U32 start_tick, U32 timeout_tick)
{
	register U32 cur_tick;
	register U32 elapse_tick;

	cur_tick = gpt4_get_current_tick();

	if (start_tick <= cur_tick)
		elapse_tick = cur_tick - start_tick;
	else
		elapse_tick = (SYST_MAX_TICK_CNT - start_tick) + cur_tick;

	if (timeout_tick <= elapse_tick)
		return TRUE;

	return FALSE;
}

U32 gpt4_tick2time_us(U32 tick)
{
	return ((tick + (SYST_1US_TICK - 1)) / SYST_1US_TICK);
}

U32 gpt4_time2tick_us(U32 time_us)
{
	if (SYST_MAX_US_TIMEOUT < time_us)
		return SYST_MAX_TICK_CNT;
	else
		return TIME_TO_TICK_US(time_us);
}

U32 gpt4_tick2time_ms(U32 tick)
{
	return ((tick + (SYST_1MS_TICK - 1)) / SYST_1MS_TICK);
}

U32 gpt4_time2tick_ms(U32 time_ms)
{
	if (SYST_MAX_MS_TIMEOUT < time_ms)
		return SYST_MAX_TICK_CNT;
	else
		return TIME_TO_TICK_MS(time_ms);
}

static U32 global_tick2time_ms(void)
{
	volatile U32 now;

	if (g_boot_arg && g_boot_arg->boot_mode == DOWNLOAD_BOOT) {
		register U32 cur_tick = gpt4_get_current_tick();
		now = gpt4_tick2time_ms(cur_tick);
	} else {
		register U64 cur_tick = arch_counter_get_cntpct();
		now = ((cur_tick & CNTPCT_BIT_MASK_L) + (CNTPCT_1MS_TICK - 1)) / CNTPCT_1MS_TICK;
	}
	return now;
}

void gpt_busy_wait_us(U32 timeout_us)
{
	U32 start_tick, timeout_tick;

	timeout_tick = gpt4_time2tick_us(timeout_us);
	start_tick = gpt4_get_current_tick();

	while (!gpt4_timeout_tick(start_tick, timeout_tick))
		;
}

void gpt_busy_wait_ms(U32 timeout_ms)
{
	U32 start_tick, timeout_tick;

	timeout_tick = gpt4_time2tick_ms(timeout_ms);
	start_tick = gpt4_get_current_tick();

	while (!gpt4_timeout_tick(start_tick, timeout_tick))
		;
}

void reset_timer_masked(void)
{
	lastinc = global_tick2time_ms();
	timestamp = 0;
}

ulong get_timer_masked(void)
{
	volatile U32 now;

	now = global_tick2time_ms();

	if (now >= lastinc)
		timestamp = timestamp + now - lastinc;
	else
		timestamp = timestamp + MAX_REG_MS - lastinc + now;
	lastinc = now;

	return timestamp;
}

void reset_timer(void)
{
	reset_timer_masked();
}

ulong get_timer(ulong base)
{
	ulong current_timestamp;
	ulong temp;

	current_timestamp = get_timer_masked();

	if (current_timestamp >= base)
		return (current_timestamp - base);

	temp = base - current_timestamp;
	return (MAX_TIMESTAMP_MS - temp);
}

void set_timer(ulong t)
{
	timestamp = t;
}

void mdelay(unsigned long msec)
{
	gpt_busy_wait_ms(msec);
}

void udelay(unsigned long usec)
{
	gpt_busy_wait_us(usec);
}

unsigned long long get_ticks(void)
{
	return (unsigned long long)get_timer(0);
}

ulong get_tbclk(void)
{
	return CFG_HZ;
}

void mtk_timer_init(void)
{
	reset_timer();
}

void mtk_timer_deinit(void)
{
	mt_irq_mask(MT_GPT_IRQ_ID);
	mt_irq_ack(MT_GPT_IRQ_ID);
	DRV_WriteReg32(SYST7_CON, SYST_CON_EN);
	systimer_ack_and_stop();
}

void gpt_one_shot_irq(unsigned int ms)
{
	systimer_clear_pending();
	DRV_WriteReg32(SYST7_CON, SYST_CON_EN);
	DRV_WriteReg32(SYST7_VAL, SYST_1MS_TICK * ms);
	DRV_WriteReg32(SYST7_CON, SYST_CON_EN | SYST_CON_IRQ_EN);
}

int gpt_irq_init(void)
{
	systimer_clear_pending();
	mt_irq_set_sens(MT_GPT_IRQ_ID, MT65xx_LEVEL_SENSITIVE);
	mt_irq_set_polarity(MT_GPT_IRQ_ID, MT65xx_POLARITY_LOW);
	return 0;
}

void gpt_irq_ack(void)
{
	systimer_ack_and_stop();
}

void lk_scheduler(void)
{
	systimer_clear_pending();
	timer_irq(0);
	mt_irq_ack(MT_GPT_IRQ_ID);

	DRV_WriteReg32(SYST7_CON, SYST_CON_EN);
	DRV_WriteReg32(SYST7_VAL, SYST_1MS_TICK * tick_interval);
	DRV_WriteReg32(SYST7_CON, SYST_CON_EN | SYST_CON_IRQ_EN);
	mt_irq_unmask(MT_GPT_IRQ_ID);
}

status_t platform_set_periodic_timer(platform_timer_callback callback, void *arg, time_t interval)
{
	time_callback = callback;
	callback_arg = arg;
	tick_interval = interval;

	systimer_clear_pending();

	mt_irq_set_sens(MT_GPT_IRQ_ID, MT65xx_LEVEL_SENSITIVE);
	mt_irq_set_polarity(MT_GPT_IRQ_ID, MT65xx_POLARITY_LOW);

	DRV_WriteReg32(SYST7_CON, SYST_CON_EN);
	DRV_WriteReg32(SYST7_VAL, SYST_1MS_TICK * tick_interval);
	DRV_WriteReg32(SYST7_CON, SYST_CON_EN | SYST_CON_IRQ_EN);
	mt_irq_unmask(MT_GPT_IRQ_ID);

	return NO_ERROR;
}

time_t current_time(void)
{
	return ticks;
}

void platform_early_init_timer(void)
{
}
