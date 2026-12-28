/*
 * Himax HX83102D firmware images.
 *
 * hx83102d_206a1.bin: vendor.img /firmware/tp/206A1/Himax_firmware.bin
 * hx83102d_206a1_hlt_b8.bin: vendor.img /firmware/tp/206A1/Himax_firmware_hlt_b8.bin
 * hx83102d_truly.bin: legacy image, used only as a fallback
 *
 * .incbin resolves relative to the build root.
 */

	.section .rodata

	.global hx83102d_206a1_fw_img
	.global hx83102d_206a1_fw_img_end
	.align 4
hx83102d_206a1_fw_img:
	.incbin "platform/common/touch/fw/hx83102d_206a1.bin"
hx83102d_206a1_fw_img_end:
	.align 4

	.global hx83102d_206a1_hlt_fw_img
	.global hx83102d_206a1_hlt_fw_img_end
	.align 4
hx83102d_206a1_hlt_fw_img:
	.incbin "platform/common/touch/fw/hx83102d_206a1_hlt_b8.bin"
hx83102d_206a1_hlt_fw_img_end:
	.align 4

	.global hx83102d_fw_img
	.global hx83102d_fw_img_end
	.align 4
hx83102d_fw_img:
	.incbin "platform/common/touch/fw/hx83102d_truly.bin"
hx83102d_fw_img_end:
	.align 4
