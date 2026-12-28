#include <debug.h>
#include <reg.h>
#include <string.h>
#include <platform/mt_reg_base.h>
#include <platform/mt_typedefs.h>
#include <platform/sec_devinfo.h>
#include <platform/sec_devinfo_segment_table.h>

#define DEVINFO_DATA_SIZE 220
#define DEVINFO_INIT_COUNT 212
#define DEVINFO_WRITABLE_BIT (1U << 1)

struct devinfo_entry {
	u32 addr;
	u32 flags;
};

static const struct devinfo_entry g_devinfo_addr_settings[DEVINFO_DATA_SIZE] = {
	{ 0x11cb0020U, 0x1U },
	{ 0x11cb0030U, 0x1U },
	{ 0x11cb0038U, 0x1U },
	{ 0x11cb0040U, 0x1U },
	{ 0x11cb0044U, 0x1U },
	{ 0x11cb0048U, 0x1U },
	{ 0x11cb004cU, 0x1U },
	{ 0x11cb0050U, 0x1U },
	{ 0x08000000U, 0x1U },
	{ 0x08000000U, 0x1U },
	{ 0x0000000aU, 0x1U },
	{ 0x11cb0130U, 0x1U },
	{ 0x11cb0140U, 0x1U },
	{ 0x11cb0144U, 0x1U },
	{ 0x11cb0148U, 0x1U },
	{ 0x11cb014cU, 0x1U },
	{ 0x11cb0498U, 0x1U },
	{ 0x08000008U, 0x1U },
	{ 0x08000000U, 0x1U },
	{ 0x08000000U, 0x1U },
	{ 0x08000000U, 0x1U },
	{ 0x11cb0830U, 0x1U },
	{ 0x11cb0068U, 0x1U },
	{ 0x11cb0028U, 0x1U },
	{ 0x11cb040cU, 0x1U },
	{ 0x11cb04a0U, 0x1U },
	{ 0x11cb04e0U, 0x1U },
	{ 0x11cb0060U, 0x1U },
	{ 0x11cb04a8U, 0x1U },
	{ 0x0000001dU, 0x1U },
	{ 0x0000001eU, 0x1U },
	{ 0x11cb0008U, 0x1U },
	{ 0x11cb0808U, 0x1U },
	{ 0x11cb080cU, 0x1U },
	{ 0x11cb0810U, 0x1U },
	{ 0x11cb0814U, 0x1U },
	{ 0x11cb0818U, 0x1U },
	{ 0x11cb081cU, 0x1U },
	{ 0x11cb0820U, 0x1U },
	{ 0x11cb0824U, 0x1U },
	{ 0x11cb0828U, 0x1U },
	{ 0x11cb082cU, 0x1U },
	{ 0x08000000U, 0x1U },
	{ 0x11cb0850U, 0x1U },
	{ 0x11cb0854U, 0x1U },
	{ 0x11cb0858U, 0x1U },
	{ 0x11cb085cU, 0x1U },
	{ 0x08000000U, 0x1U },
	{ 0x08000000U, 0x1U },
	{ 0x08000000U, 0x3U },
	{ 0x11cb0580U, 0x3U },
	{ 0x11cb0584U, 0x3U },
	{ 0x11cb0588U, 0x3U },
	{ 0x11cb058cU, 0x3U },
	{ 0x11cb0590U, 0x3U },
	{ 0x11cb0594U, 0x3U },
	{ 0x11cb0598U, 0x3U },
	{ 0x11cb059cU, 0x3U },
	{ 0x11cb05a0U, 0x3U },
	{ 0x11cb05a4U, 0x3U },
	{ 0x11cb05a8U, 0x3U },
	{ 0x11cb05acU, 0x3U },
	{ 0x11cb05b0U, 0x3U },
	{ 0x11cb05b4U, 0x3U },
	{ 0x11cb05b8U, 0x3U },
	{ 0x11cb05bcU, 0x3U },
	{ 0x11cb05c0U, 0x3U },
	{ 0x11cb05c4U, 0x3U },
	{ 0x11cb05c8U, 0x3U },
	{ 0x11cb05ccU, 0x3U },
	{ 0x08000000U, 0x3U },
	{ 0x08000000U, 0x3U },
	{ 0x08000000U, 0x3U },
	{ 0x08000000U, 0x3U },
	{ 0x08000000U, 0x3U },
	{ 0x08000000U, 0x1U },
	{ 0x11cb0070U, 0x1U },
	{ 0x11cb0074U, 0x1U },
	{ 0x11cb0078U, 0x1U },
	{ 0x11cb007cU, 0x1U },
	{ 0x11cb0090U, 0x1U },
	{ 0x11cb0094U, 0x1U },
	{ 0x11cb0098U, 0x1U },
	{ 0x11cb009cU, 0x1U },
	{ 0x11cb00a0U, 0x1U },
	{ 0x11cb00a4U, 0x1U },
	{ 0x11cb00a8U, 0x1U },
	{ 0x11cb00acU, 0x1U },
	{ 0x11cb04c0U, 0x1U },
	{ 0x11cb04c4U, 0x1U },
	{ 0x11cb04c8U, 0x1U },
	{ 0x11cb04ccU, 0x1U },
	{ 0x11cb0510U, 0x1U },
	{ 0x11cb0514U, 0x1U },
	{ 0x11cb0518U, 0x1U },
	{ 0x11cb051cU, 0x1U },
	{ 0x11cb0520U, 0x1U },
	{ 0x11cb0524U, 0x1U },
	{ 0x08000000U, 0x1U },
	{ 0x08000000U, 0x1U },
	{ 0x11cb0180U, 0x1U },
	{ 0x11cb0184U, 0x1U },
	{ 0x11cb0188U, 0x1U },
	{ 0x11cb018cU, 0x1U },
	{ 0x11cb0190U, 0x1U },
	{ 0x11cb0194U, 0x1U },
	{ 0x11cb0198U, 0x1U },
	{ 0x11cb019cU, 0x1U },
	{ 0x11cb01a0U, 0x1U },
	{ 0x11cb01a4U, 0x1U },
	{ 0x11cb01a8U, 0x1U },
	{ 0x11cb01acU, 0x1U },
	{ 0x11cb01b0U, 0x1U },
	{ 0x11cb01b4U, 0x1U },
	{ 0x11cb01b8U, 0x1U },
	{ 0x11cb01bcU, 0x1U },
	{ 0x11cb01c0U, 0x1U },
	{ 0x11cb01c4U, 0x1U },
	{ 0x11cb01c8U, 0x1U },
	{ 0x11cb01ccU, 0x1U },
	{ 0x11cb0920U, 0x1U },
	{ 0x11cb0924U, 0x1U },
	{ 0x11cb0928U, 0x1U },
	{ 0x11cb092cU, 0x1U },
	{ 0x11cb0930U, 0x1U },
	{ 0x11cb0934U, 0x1U },
	{ 0x11cb0938U, 0x1U },
	{ 0x08000000U, 0x1U },
	{ 0x08000000U, 0x1U },
	{ 0x08000000U, 0x1U },
	{ 0x11cb07a0U, 0x1U },
	{ 0x11cb07a4U, 0x1U },
	{ 0x11cb07a8U, 0x1U },
	{ 0x11cb07acU, 0x1U },
	{ 0x11cb07b0U, 0x1U },
	{ 0x11cb07b4U, 0x1U },
	{ 0x11cb07b8U, 0x1U },
	{ 0x11cb07bcU, 0x1U },
	{ 0x11cb07c0U, 0x1U },
	{ 0x11cb07c4U, 0x1U },
	{ 0x11cb07c8U, 0x1U },
	{ 0x11cb07ccU, 0x1U },
	{ 0x08000000U, 0x1U },
	{ 0x08000000U, 0x1U },
	{ 0x08000000U, 0x1U },
	{ 0x11cb0260U, 0x1U },
	{ 0x08000000U, 0x1U },
	{ 0x08000000U, 0x1U },
	{ 0x08000000U, 0x1U },
	{ 0x08000000U, 0x1U },
	{ 0x11cb0c5cU, 0x1U },
	{ 0x11cb0c60U, 0x1U },
	{ 0x11cb0c64U, 0x1U },
	{ 0x08000000U, 0x1U },
	{ 0x08000000U, 0x1U },
	{ 0x08000000U, 0x1U },
	{ 0x08000000U, 0x1U },
	{ 0x08000000U, 0x1U },
	{ 0x08000000U, 0x1U },
	{ 0x08000000U, 0x1U },
	{ 0x11cb093cU, 0x1U },
	{ 0x11cb0940U, 0x1U },
	{ 0x11cb0944U, 0x1U },
	{ 0x11cb0948U, 0x1U },
	{ 0x11cb094cU, 0x1U },
	{ 0x11cb0950U, 0x1U },
	{ 0x08000000U, 0x1U },
	{ 0x08000000U, 0x1U },
	{ 0x08000000U, 0x1U },
	{ 0x08000000U, 0x1U },
	{ 0x08000000U, 0x1U },
	{ 0x08000000U, 0x1U },
	{ 0x08000000U, 0x1U },
	{ 0x08000000U, 0x1U },
	{ 0x08000000U, 0x1U },
	{ 0x08000000U, 0x1U },
	{ 0x08000000U, 0x1U },
	{ 0x08000000U, 0x1U },
	{ 0x08000000U, 0x1U },
	{ 0x08000000U, 0x1U },
	{ 0x08000000U, 0x1U },
	{ 0x08000000U, 0x1U },
	{ 0x08000000U, 0x1U },
	{ 0x08000000U, 0x1U },
	{ 0x08000000U, 0x1U },
	{ 0x08000000U, 0x1U },
	{ 0x08000000U, 0x1U },
	{ 0x08000000U, 0x1U },
	{ 0x08000000U, 0x1U },
	{ 0x08000000U, 0x1U },
	{ 0x11cb01d0U, 0x1U },
	{ 0x11cb01d4U, 0x1U },
	{ 0x11cb01d8U, 0x1U },
	{ 0x11cb01dcU, 0x1U },
	{ 0x11cb01e0U, 0x1U },
	{ 0x11cb01e4U, 0x1U },
	{ 0x11cb01e8U, 0x1U },
	{ 0x11cb01ecU, 0x1U },
	{ 0x11cb01f0U, 0x1U },
	{ 0x11cb01f4U, 0x1U },
	{ 0x11cb01f8U, 0x1U },
	{ 0x11cb01fcU, 0x1U },
	{ 0x11cb0200U, 0x1U },
	{ 0x11cb0204U, 0x1U },
	{ 0x08000000U, 0x1U },
	{ 0x08000000U, 0x1U },
	{ 0x08000000U, 0x1U },
	{ 0x08000000U, 0x1U },
	{ 0x08000000U, 0x1U },
	{ 0x08000000U, 0x1U },
	{ 0x08000000U, 0x1U },
	{ 0x08000000U, 0x1U },
	{ 0x08000000U, 0x1U },
	{ 0x08000000U, 0x1U },
	{ 0x08000000U, 0x1U },
	{ 0x08000000U, 0x1U },
	{ 0x08000000U, 0x1U },
	{ 0x08000000U, 0x1U },
	{ 0x08000000U, 0x1U },
	{ 0x08000000U, 0x1U },
};

static u32 g_devinfo_data[DEVINFO_DATA_SIZE];
static u8 g_is_devinfo_data_ready;
static u32 g_segment_id;

static const u32 devinfo_sha256_k[64] = {
	0x428a2f98U, 0x71374491U, 0xb5c0fbcfU, 0xe9b5dba5U,
	0x3956c25bU, 0x59f111f1U, 0x923f82a4U, 0xab1c5ed5U,
	0xd807aa98U, 0x12835b01U, 0x243185beU, 0x550c7dc3U,
	0x72be5d74U, 0x80deb1feU, 0x9bdc06a7U, 0xc19bf174U,
	0xe49b69c1U, 0xefbe4786U, 0x0fc19dc6U, 0x240ca1ccU,
	0x2de92c6fU, 0x4a7484aaU, 0x5cb0a9dcU, 0x76f988daU,
	0x983e5152U, 0xa831c66dU, 0xb00327c8U, 0xbf597fc7U,
	0xc6e00bf3U, 0xd5a79147U, 0x06ca6351U, 0x14292967U,
	0x27b70a85U, 0x2e1b2138U, 0x4d2c6dfcU, 0x53380d13U,
	0x650a7354U, 0x766a0abbU, 0x81c2c92eU, 0x92722c85U,
	0xa2bfe8a1U, 0xa81a664bU, 0xc24b8b70U, 0xc76c51a3U,
	0xd192e819U, 0xd6990624U, 0xf40e3585U, 0x106aa070U,
	0x19a4c116U, 0x1e376c08U, 0x2748774cU, 0x34b0bcb5U,
	0x391c0cb3U, 0x4ed8aa4aU, 0x5b9cca4fU, 0x682e6ff3U,
	0x748f82eeU, 0x78a5636fU, 0x84c87814U, 0x8cc70208U,
	0x90befffaU, 0xa4506cebU, 0xbef9a3f7U, 0xc67178f2U,
};

struct devinfo_sha256_ctx {
	u64 bits;
	u32 state[8];
	u32 curlen;
	u8 buf[64];
};

static inline u32 devinfo_rotr32(u32 x, u32 n)
{
	return (x >> n) | (x << (32U - n));
}

static void devinfo_sha256_compress(struct devinfo_sha256_ctx *ctx, const u8 *block)
{
	u32 w[64];
	u32 a, b, c, d, e, f, g, h;
	u32 i;

	for (i = 0; i < 16; i++) {
		w[i] = ((u32)block[i * 4] << 24) |
		       ((u32)block[i * 4 + 1] << 16) |
		       ((u32)block[i * 4 + 2] << 8) |
		       (u32)block[i * 4 + 3];
	}
	for (i = 16; i < 64; i++) {
		u32 s0 = devinfo_rotr32(w[i - 15], 7) ^ devinfo_rotr32(w[i - 15], 18) ^ (w[i - 15] >> 3);
		u32 s1 = devinfo_rotr32(w[i - 2], 17) ^ devinfo_rotr32(w[i - 2], 19) ^ (w[i - 2] >> 10);
		w[i] = w[i - 16] + s0 + w[i - 7] + s1;
	}

	a = ctx->state[0];
	b = ctx->state[1];
	c = ctx->state[2];
	d = ctx->state[3];
	e = ctx->state[4];
	f = ctx->state[5];
	g = ctx->state[6];
	h = ctx->state[7];

	for (i = 0; i < 64; i++) {
		u32 s1 = devinfo_rotr32(e, 6) ^ devinfo_rotr32(e, 11) ^ devinfo_rotr32(e, 25);
		u32 ch = (e & f) ^ ((~e) & g);
		u32 t1 = h + s1 + ch + devinfo_sha256_k[i] + w[i];
		u32 s0 = devinfo_rotr32(a, 2) ^ devinfo_rotr32(a, 13) ^ devinfo_rotr32(a, 22);
		u32 maj = (a & b) ^ (a & c) ^ (b & c);
		u32 t2 = s0 + maj;

		h = g;
		g = f;
		f = e;
		e = d + t1;
		d = c;
		c = b;
		b = a;
		a = t1 + t2;
	}

	ctx->state[0] += a;
	ctx->state[1] += b;
	ctx->state[2] += c;
	ctx->state[3] += d;
	ctx->state[4] += e;
	ctx->state[5] += f;
	ctx->state[6] += g;
	ctx->state[7] += h;
}

static void devinfo_sha256_update(struct devinfo_sha256_ctx *ctx, const u8 *in, u32 len)
{
	while (len > 0) {
		u32 n = 64U - ctx->curlen;
		if (n > len)
			n = len;
		memcpy(ctx->buf + ctx->curlen, in, n);
		ctx->curlen += n;
		in += n;
		len -= n;
		if (ctx->curlen == 64U) {
			devinfo_sha256_compress(ctx, ctx->buf);
			ctx->bits += 512ULL;
			ctx->curlen = 0;
		}
	}
}

static void recap_devinfo_data(void)
{
	struct devinfo_sha256_ctx ctx;
	u32 hw = DRV_Reg32(0x08000000U);
	u32 swapped = ((hw & 0x00FFU) << 8) | ((hw >> 8) & 0x00FFU);
	u32 tmp = swapped;
	u32 cnt = 0;
	u32 salt = 0xC1569B3EU;
	u8 *out = (u8 *)&g_devinfo_data[DEVINFO_INIT_COUNT];
	u32 i;

	while (tmp) {
		tmp &= (tmp - 1U);
		cnt++;
	}
	salt ^= (cnt ^ ((32U - cnt) << 24));

	memset(&ctx, 0, sizeof(ctx));
	ctx.state[0] = 0x6a09e667U;
	ctx.state[1] = 0xbb67ae85U;
	ctx.state[2] = 0x3c6ef372U;
	ctx.state[3] = 0xa54ff53aU;
	ctx.state[4] = 0x510e527fU;
	ctx.state[5] = 0x9b05688cU;
	ctx.state[6] = 0x1f83d9abU;
	ctx.state[7] = 0x5be0cd19U;

	devinfo_sha256_update(&ctx, (const u8 *)g_devinfo_data,
			      DEVINFO_INIT_COUNT * sizeof(u32));
	salt ^= (swapped << 8);
	devinfo_sha256_update(&ctx, (const u8 *)&salt, sizeof(salt));

	ctx.bits += (u64)ctx.curlen * 8ULL;
	ctx.buf[ctx.curlen++] = 0x80U;
	if (ctx.curlen > 56U) {
		while (ctx.curlen < 64U)
			ctx.buf[ctx.curlen++] = 0;
		devinfo_sha256_compress(&ctx, ctx.buf);
		ctx.curlen = 0;
	}
	while (ctx.curlen < 56U)
		ctx.buf[ctx.curlen++] = 0;
	for (i = 0; i < 8; i++)
		ctx.buf[56U + i] = (u8)(ctx.bits >> (56U - i * 8U));
	devinfo_sha256_compress(&ctx, ctx.buf);

	for (i = 0; i < 8; i++) {
		out[i * 4] = (u8)(ctx.state[i] >> 24);
		out[i * 4 + 1] = (u8)(ctx.state[i] >> 16);
		out[i * 4 + 2] = (u8)(ctx.state[i] >> 8);
		out[i * 4 + 3] = (u8)ctx.state[i];
	}
}

u32 init_devinfo_data(void)
{
	u32 i;
	u32 val;

	if (g_is_devinfo_data_ready == 1)
		return 0;

	if (g_segment_id == 0)
		g_segment_id = DRV_Reg32(EFUSEC_BASE + 0x50) & 0xFFU;

	for (i = 0; i < DEVINFO_INIT_COUNT; i++) {
		if (i == 49) {
			g_devinfo_data[i] = 0xEEEEEEEEU;
		} else if (i == 30) {
			g_devinfo_data[i] = g_segment_id & 0xFFU;
		} else if (i == 7) {
			val = (DRV_Reg32(EFUSEC_BASE + 0x50) & ~0xFFU) | (g_segment_id & 0xFFU);
			g_devinfo_data[i] = val;
		} else if (i == 29) {
			val = DRV_Reg32(EFUSEC_BASE + 0x7A0);
			if (val & 0xC0000000U)
				g_devinfo_data[i] = DRV_Reg32(EFUSEC_BASE + 0x7CC);
			else
				g_devinfo_data[i] = val;
		} else if (i == 10) {
			g_devinfo_data[i] = 0x56AB0004U;
		} else {
			g_devinfo_data[i] = DRV_Reg32(g_devinfo_addr_settings[i].addr);
		}
	}

	if ((g_devinfo_data[141] & 0xFFU) == 4U) {
		unsigned int hi12 = g_devinfo_data[12] >> 16;
		unsigned int lo12 = g_devinfo_data[12] & 0xFFFFU;
		unsigned int hi13 = g_devinfo_data[13] >> 16;
		unsigned int lo13 = g_devinfo_data[13] & 0xFFFFU;

		for (i = 0; i < 398U; i++) {
			if (g_devinfo_segment_table[i][0] == hi12 &&
			    g_devinfo_segment_table[i][1] == lo12 &&
			    g_devinfo_segment_table[i][2] == hi13 &&
			    g_devinfo_segment_table[i][3] == lo13) {
				g_devinfo_data[69] =
					(g_devinfo_data[69] & 0x3FFFFFFFU) |
					((unsigned int)g_devinfo_segment_table[i][4] << 30);
				break;
			}
		}
	}

	recap_devinfo_data();
	g_is_devinfo_data_ready = 1;
	return 0;
}

unsigned int internal_get_devinfo_with_index(unsigned int index)
{
	if (!g_is_devinfo_data_ready)
		init_devinfo_data();

	if (index >= DEVINFO_DATA_SIZE) {
		dprintf(CRITICAL, "[DEVINFO] index %u out of range (max %u)\n", index, DEVINFO_DATA_SIZE);
		return 0xFFFFFFFFU;
	}

	return g_devinfo_data[index];
}

u32 set_devinfo_data(u32 index, u32 value)
{
	if (!g_is_devinfo_data_ready)
		init_devinfo_data();

	if (index >= DEVINFO_DATA_SIZE)
		return 0xFFFFFFFFU;

	if (!(g_devinfo_addr_settings[index].flags & DEVINFO_WRITABLE_BIT))
		return 1;

	g_devinfo_data[index] = value;
	recap_devinfo_data();
	return 0;
}
