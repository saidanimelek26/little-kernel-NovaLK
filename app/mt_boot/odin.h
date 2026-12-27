#ifndef __APP_MT_BOOT_ODIN_H__
#define __APP_MT_BOOT_ODIN_H__

#define ODIN_USB_VENDOR_ID      0x04e8
#define ODIN_USB_PRODUCT_ID     0x685d
#define ODIN_USB_VERSION_ID     0x0100
#define ODIN_USB_MANUFACTURER   "SAMSUNG"
#define ODIN_USB_PRODUCT        "SAMSUNG USB"

int odin_init(void *base, unsigned size);

#endif
