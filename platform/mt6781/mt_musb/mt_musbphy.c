#include <sys/types.h>
#include <string.h>
#include <stdlib.h>
#include <debug.h>
#include <reg.h>
#include <platform/bitops.h>
#include <platform/mt_reg_base.h>
#include <platform/mt_typedefs.h>
#include <dev/udc.h>
#include <mt_musb.h>

#define USBPHY_READ8(offset)          readb(USB20_PHY_BASE + offset)
#define USBPHY_WRITE8(offset, value)  writeb(value, USB20_PHY_BASE + offset)
#define USBPHY_SET8(offset, mask)     USBPHY_WRITE8(offset, (USBPHY_READ8(offset)) | (mask))
#define USBPHY_CLR8(offset, mask)     USBPHY_WRITE8(offset, (USBPHY_READ8(offset)) & (~mask))
#define DRV_USB_Reg32(addr)           (*(volatile u32 *)(addr))
#define DRV_USB_WriteReg32(addr,data) ((*(volatile u32 *)(addr)) = (u32)(data))
#define USBPHYREAD32(offset)          DRV_USB_Reg32(USB20_PHY_BASE + offset)
#define USBPHYWRITE32(offset, value)  DRV_USB_WriteReg32(USB20_PHY_BASE + offset, value)
#define USBPHY_SET32(offset, mask)    USBPHYWRITE32(offset, USBPHYREAD32(offset) | (mask))
#define USBPHY_CLR32(offset, mask)    USBPHYWRITE32(offset, USBPHYREAD32(offset) & ~(mask))

void mt_usb_phy_poweron(void)
{
	USBPHY_CLR32(0x68, (0x1 << 26));
	USBPHY_CLR32(0x6c, (0x1 << 16));
	USBPHY_CLR32(0x20, ((0x1 << 9) | (0x1 << 8)));
	USBPHY_CLR32(0x18, (0x1 << 23));
	USBPHY_SET32(0x20, (0x1 << 18));
	USBPHY_CLR32(0x20, ((0x1 << 16) | (0x1 << 17)));
	USBPHY_SET32(0x18, (0x1 << 20));
	USBPHY_CLR32(0x68, (0x1 << 18));
	udelay(800);
}

void mt_usb_phy_savecurrent(void)
{
	USBPHY_CLR32(0x68, (0x1 << 26));
	USBPHY_CLR32(0x6c, (0x1 << 16));
	USBPHY_CLR32(0x20, (0x1 << 9));
	USBPHY_CLR32(0x20, (0x1 << 8));
	USBPHY_CLR32(0x18, (0x1 << 23));
	USBPHY_CLR32(0x18, (0x1 << 20));
	USBPHY_SET32(0x68, (0x1 << 3));
	USBPHY_SET32(0x68, (0x1 << 18));
	USBPHY_SET32(0x68, ((0x1 << 6) | (0x1 << 7)));
	USBPHY_CLR32(0x68, (0x3 << 4));
	USBPHY_SET32(0x68, (0x1 << 4));
	USBPHY_SET32(0x68, (0x1 << 2));
	USBPHY_CLR32(0x68, (0xF << 10));
	USBPHY_SET32(0x68, ((0x1 << 20) | (0x1 << 21) | (0x1 << 19) | (0x1 << 17) | (0x1 << 23)));
	udelay(800);
	USBPHY_CLR32(0x68, (0x1 << 3));
	udelay(1);
}

void mt_usb_phy_recover(void)
{
	USBPHY_CLR32(0x1c, (0x1 << 12));
	USBPHY_CLR32(0x68, (0x1 << 26));
	USBPHY_CLR32(0x6C, (0x1 << 16));
	USBPHY_CLR32(0x20, (0x1 << 9));
	USBPHY_CLR32(0x20, (0x1 << 8));
	USBPHY_CLR32(0x68, (0x1 << 18));
	USBPHY_CLR32(0x68, ((0x1 << 6) | (0x1 << 7)));
	USBPHY_CLR32(0x68, (0x3 << 4));
	USBPHY_CLR32(0x68, (0x1 << 2));
	USBPHY_CLR32(0x68, (0xF << 10));
	USBPHY_CLR32(0x68, ((0x1 << 20) | (0x1 << 21) | (0x1 << 19) | (0x1 << 17) | (0x1 << 23)));
	USBPHY_CLR32(0x18, (0x1 << 23));
	USBPHY_SET32(0x18, (0x1 << 20));
	udelay(800);
	USBPHY_CLR32(0x6C, (0x10 << 0));
	USBPHY_SET32(0x6C, (0x2F << 0));
	USBPHY_SET32(0x6C, (0x3F << 8));
}

void mt_usb11_phy_savecurrent(void)
{
}

void Charger_Detect_Init(void)
{
	USBPHY_SET8(0x1a, 0x80);
}

void Charger_Detect_Release(void)
{
	USBPHY_CLR8(0x1a, 0x80);
}

void mt_usb_phy_calibraion(int case_set, int input_reg)
{
}
