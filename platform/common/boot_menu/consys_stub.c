#include <printf.h>
#include <boot_menu.h>

static int consys_unsupported(char (*lines)[46], int max, int *count)
{
	if (lines && max > 0) {
		snprintf(lines[0], 46, "CONNSYS probe not supported on %s", NOVALK_SOC_NAME);
		if (count)
			*count = 1;
	} else if (count) {
		*count = 0;
	}
	return 0;
}

int novalk_consys_probe(char (*lines)[46], int max, int *count)
{
	return consys_unsupported(lines, max, count);
}

int novalk_consys_stage2(char (*lines)[46], int max, int *count)
{
	return consys_unsupported(lines, max, count);
}

int novalk_consys_stage3(char (*lines)[46], int max, int *count)
{
	return consys_unsupported(lines, max, count);
}

int novalk_consys_stage4(char (*lines)[46], int max, int *count)
{
	return consys_unsupported(lines, max, count);
}
