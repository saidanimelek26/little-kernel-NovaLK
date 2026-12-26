#include <string.h>
#include <platform/mt_typedefs.h>
#include <platform/mt_gpio.h>
#include <platform/mt_gpt.h>
#include <target/fleur_board.h>

#define DS28E16_GPIO		(GPIO14 | 0x80000000)

#define DS_CMD_READ_ROM		0x33
#define DS_CMD_SKIP_ROM		0xCC
#define DS_CMD_START		0x66
#define DS_CMD_RELEASE		0xAA
#define DS_CMD_READ_STATUS	0xAA
#define DS_CMD_READ_MEMORY	0x44
#define DS_RESULT_SUCCESS	0xAA

#define DS_FAMILY_CODE		0x9F
#define DS_CUSTOM_ID_LSB	0xF0
#define DS_CUSTOM_ID_MSB	0x04

static unsigned short ds_crc16;
static const short ds_oddparity[16] = {
	0, 1, 1, 0, 1, 0, 0, 1, 1, 0, 0, 1, 0, 1, 1, 0
};

static void ow_set_out(void)
{
	mt_set_gpio_mode(DS28E16_GPIO, GPIO_MODE_00);
	mt_set_gpio_pull_enable(DS28E16_GPIO, GPIO_PULL_ENABLE);
	mt_set_gpio_dir(DS28E16_GPIO, GPIO_DIR_OUT);
}

static void ow_set_in(void)
{
	mt_set_gpio_mode(DS28E16_GPIO, GPIO_MODE_00);
	mt_set_gpio_pull_enable(DS28E16_GPIO, GPIO_PULL_ENABLE);
	mt_set_gpio_dir(DS28E16_GPIO, GPIO_DIR_IN);
}

static void ow_delay_500ns(void)
{
	volatile int i;

	for (i = 0; i < 15; i++)
		;
}

static unsigned char ow_reset(void)
{
	unsigned char presence;

	ow_set_out();
	mt_set_gpio_out(DS28E16_GPIO, GPIO_OUT_ZERO);
	udelay(50);
	mt_set_gpio_out(DS28E16_GPIO, GPIO_OUT_ONE);
	ow_set_in();
	udelay(7);
	presence = (unsigned char)(mt_get_gpio_in(DS28E16_GPIO) & 1);
	udelay(50);

	return presence;
}

static unsigned char ow_read_bit(void)
{
	unsigned char val;

	ow_set_out();
	mt_set_gpio_out(DS28E16_GPIO, GPIO_OUT_ZERO);
	udelay(1);
	ow_set_in();
	ow_delay_500ns();
	val = (unsigned char)(mt_get_gpio_in(DS28E16_GPIO) & 1);
	udelay(5);
	mt_set_gpio_out(DS28E16_GPIO, GPIO_OUT_ONE);
	ow_set_out();
	udelay(6);

	return val;
}

static void ow_write_bit(unsigned char bitval)
{
	mt_set_gpio_out(DS28E16_GPIO, GPIO_OUT_ZERO);
	udelay(1);
	if (bitval)
		mt_set_gpio_out(DS28E16_GPIO, GPIO_OUT_ONE);
	udelay(10);
	mt_set_gpio_out(DS28E16_GPIO, GPIO_OUT_ONE);
	udelay(6);
}

static unsigned char ow_read_byte(void)
{
	unsigned char i, val = 0;

	for (i = 0; i < 8; i++) {
		if (ow_read_bit())
			val |= (unsigned char)(1U << i);
	}
	return val;
}

static void ow_write_byte(unsigned char val)
{
	unsigned char i;

	ow_set_out();
	for (i = 0; i < 8; i++)
		ow_write_bit((val >> i) & 1);
}

static unsigned char ds_crc8(const unsigned char *ptr, unsigned char len)
{
	unsigned char i, crc = 0;

	while (len--) {
		crc ^= *ptr++;
		for (i = 0; i < 8; i++) {
			if (crc & 0x01)
				crc = (crc >> 1) ^ 0x8C;
			else
				crc >>= 1;
		}
	}
	return crc;
}

static unsigned short ds_docrc16(unsigned short data)
{
	data = (data ^ (ds_crc16 & 0xFF)) & 0xFF;
	ds_crc16 >>= 8;

	if (ds_oddparity[data & 0x0F] ^ ds_oddparity[data >> 4])
		ds_crc16 ^= 0xC001;

	data <<= 6;
	ds_crc16 ^= data;
	data <<= 1;
	ds_crc16 ^= data;

	return ds_crc16;
}

static int ds28e16_read_romid(unsigned char *romid)
{
	int i;

	if (ow_reset() != 0)
		return -1;

	ow_write_byte(DS_CMD_READ_ROM);
	udelay(10);
	for (i = 0; i < 8; i++)
		romid[i] = ow_read_byte();

	if (ds_crc8(romid, 7) != romid[7])
		return 0;

	return 1;
}

static int ds28e16_cmd_flow(const unsigned char *write_buf, int delay_ms,
			    unsigned char *read_buf, int *read_len, int write_len)
{
	unsigned char buf[128];
	int i, expected_len = *read_len;

	if (ow_reset() != 0)
		return -1;

	ow_write_byte(DS_CMD_SKIP_ROM);

	buf[0] = DS_CMD_START;
	memcpy(&buf[1], write_buf, write_len);
	for (i = 0; i < write_len + 1; i++)
		ow_write_byte(buf[i]);

	buf[write_len + 1] = ow_read_byte();
	buf[write_len + 2] = ow_read_byte();

	ds_crc16 = 0;
	for (i = 0; i < write_len + 3; i++)
		ds_docrc16(buf[i]);
	if (ds_crc16 != 0xB001)
		return 0;

	if (delay_ms > 0) {
		ow_write_byte(DS_CMD_RELEASE);
		udelay((unsigned int)delay_ms * 1000U);
	}

	(void)ow_read_byte();
	*read_len = ow_read_byte();
	if (*read_len != expected_len || *read_len > (int)(sizeof(buf) - 2))
		return 0;

	for (i = 0; i < *read_len + 2; i++)
		buf[i] = ow_read_byte();

	ds_crc16 = 0;
	ds_docrc16((unsigned short)(*read_len));
	for (i = 0; i < *read_len + 2; i++)
		ds_docrc16(buf[i]);
	if (ds_crc16 != 0xB001)
		return 0;

	memcpy(read_buf, buf, *read_len);
	return 1;
}

static int ds28e16_read_status(unsigned char *status)
{
	unsigned char write_buf[2] = {0x01, DS_CMD_READ_STATUS};
	unsigned char read_buf[64];
	int read_len = 7;

	if (ds28e16_cmd_flow(write_buf, 50, read_buf, &read_len, 2) != 1)
		return 0;
	if (read_buf[0] != DS_RESULT_SUCCESS)
		return 0;

	memcpy(status, &read_buf[1], 8);
	return 1;
}

static int ds28e16_read_memory(int page, unsigned char *data)
{
	unsigned char write_buf[3];
	unsigned char read_buf[64];
	int read_len = 33;

	write_buf[0] = 0x02;
	write_buf[1] = DS_CMD_READ_MEMORY;
	write_buf[2] = (unsigned char)(page & 0x03);

	if (ds28e16_cmd_flow(write_buf, 50, read_buf, &read_len, 3) != 1)
		return 0;
	if (read_len != 33)
		return 0;
	if (read_buf[0] != DS_RESULT_SUCCESS &&
	    !((page & 0x03) == 2 && read_buf[0] == 0x55))
		return 0;

	memcpy(data, &read_buf[1], 16);
	return 1;
}

int fleur_get_battery_id(void)
{
	static int cached_id = -1;
	unsigned char buf[16];
	int retry, ok = 0;

	if (cached_id >= 0)
		return cached_id;

	memset(buf, 0, sizeof(buf));

	for (retry = 0; retry < 5; retry++) {
		if (ds28e16_read_status(buf) == 1) {
			ok = 1;
			break;
		}
	}

	if (ok) {
		for (retry = 0; retry < 5; retry++) {
			if (ds28e16_read_romid(buf) == 1)
				break;
		}
	}

	if (buf[0] != DS_FAMILY_CODE ||
	    (buf[5] & 0xF0) != DS_CUSTOM_ID_LSB ||
	    buf[6] != DS_CUSTOM_ID_MSB) {
		cached_id = 3;
		return cached_id;
	}

	for (retry = 0; retry < 5; retry++) {
		if (ds28e16_read_memory(0, buf) == 1)
			break;
	}

	if (buf[0] == 'N')
		cached_id = 0;
	else if (buf[0] == 'V' || buf[0] == 'C')
		cached_id = 1;
	else if (buf[0] == 'S')
		cached_id = 2;
	else
		cached_id = 3;

	return cached_id;
}
