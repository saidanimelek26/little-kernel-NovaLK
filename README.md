# NovaLK V3 for Redmi Note 11S

**NovaLK V3** is a custom MediaTek **Little Kernel (LK)** bootloader environment for the **Redmi Note 11S 4G (fleur, MT6781)**. It provides an anti-aliased 32-bit true-color graphics compositor, unified touch and haptics input, persistent flash settings, a smartphone-style **NovaOS 3.0** launcher, Samsung ODIN Download Mode, and an AT command engine.

## Custom AVB

Set `CUSTOM_AVB_SUPPORT := yes` in `project/<name>.mk` to use the NovaLK custom RSA2048 key instead of the stock AVB public key, or `no` for the stock behaviour. With Custom AVB enabled and the bootloader locked, images signed with the custom key boot in the green state, images signed with any other valid key boot in the yellow state, and an unlocked bootloader boots in the orange state.

Generate a key pair first (the private key in `certs/` is gitignored; back it up outside the repo):

```sh
python3 scripts/gen_custom_avb_key.py
```

Sign `vbmeta` with the custom key:

```sh
avbtool make_vbmeta_image --output vbmeta.img \
  --algorithm SHA256_RSA2048 \
  --key certs/custom_avb_rsa2048.pem \
  --include_descriptors_from_image boot.img
```

`fastboot getvar custom-avb` reports whether Custom AVB is compiled in.

## Supported Hardware

| Component | Configuration |
|:---|:---|
| **Device** | Redmi Note 11S 4G (`fleur`) |
| **SoC** | MediaTek Helio G96 (MT6781) |
| **PMIC** | MT6358 (main), MT6360 (sub-PMIC) |
| **Charger** | TI BQ2589X |
| **Storage** | UFS / eMMC combo |
| **Display** | 1080x2400 AMOLED, DSI video mode |
| **LCM** | `dsi_panel_k7s_38_0c_0a_video`, `dsi_panel_k7s_38_0c_0b_video` |
| **Touchscreen** | FocalTech FT3518 (SPI) |
| **Modem** | MT6781 MD1 image loading, CCCI shared memory/MPU, modem power control |
| **Security** | AVB 2.0, cert2 wrap packaging |

## Platform Features

- **Display and Graphics**: Dirty-region shadow compositing with scanline cache flushing (`video_flush_region`) for tear-free DSI video-mode updates, smooth transitions, and 1080x2400 output.
- **NovaOS 3.0 Launcher**: Procedural aurora wallpapers, frosted-glass panels, floating dock, live RTC and telemetry widget, brightness and theme controls, and gradient app icons.
- **Input and Haptics**: Debounced touch tap/release and directional swipe detection, hardware key fallback (`VOL+`, `VOL-`, `POWER`), and non-blocking PMIC vibrator feedback.
- **Persistent Settings**: Dual-slot CRC32-protected flash storage for SHA-256 PIN/Pattern boot lock, theme, backlight brightness, haptics, auto-boot timer, diagnostics toggle, and game scores.
- **Diagnostics and Applications**: System information, GPT storage explorer with partition header hex dump, Preloader/LK RAM log viewer, touch canvas, display RGB/pattern tests, live key and haptics tests, RTC clock and stopwatch, calculator, paint studio, Pac-Man, Snake, and 2048.
- **Fastboot Interface**: USB telemetry, command activity console, touch reboot/power actions, and OEM commands:
  - `fastboot oem novalk-info`
  - `fastboot oem battery`
  - `fastboot oem backlight <10-100>`
  - `fastboot oem reboot-menu`
  - `fastboot oem download`
- **Modem and Charging**: MD1 firmware loading with CCCI shared-memory layout, EMI MPU configuration, modem power-on/off control, and battery percentage sourced from the RTC spare fuel-gauge SOC register.
- **Samsung ODIN Download Mode**: USB CDC-ACM (`0x04e8:0x685d`) implementation supporting `ODIN`/`LOKE` handshake, `DVIF` device info, GPT-to-PIT synthesis, raw and sparse image flashing, Download Mode UI, and AT commands over the same interface.

## Building

Build with the ARM EABI 4.9 toolchain and Python 2:

```bash
export TOOLCHAIN_PREFIX=/opt/toolchains/arm-linux-androideabi-4.9/bin/arm-linux-androideabi-
export python=python2
make fleur
```

Build outputs:

- `build-fleur/lk-wrap.img` - flashable cert2-wrapped LK image for the `lk` partition.
- `build-fleur/lk-sign.img` - copy of the wrapped image.
- `build-fleur/lk-dtb.img` - intermediate LK plus main DTB image used by the wrap step.

## Cert2 Wrap Packaging (fleur)

`make fleur` builds the LK image and wraps it into the stock container layout automatically:

```text
build-fleur/lk-wrap.img    (also copied to build-fleur/lk-sign.img)
```

The donor is the official stock Redmi Note 11S image in `certs/stock_lk_a.img` (SHA-256 `c62f6b776e9b006e4f999df87b1a3f5f233dd18fc2aa64ca06db21d972b2150a`). Its `cert1` and `cert2` certificates and container layout are kept, the built `lk` and `lk_main_dtb` payloads replace the stock payloads, and every changed partition gets a wrapped cert2 (`--mode wrap`, the layout accepted by the Redmi Note 11S Preloader). The script rejects builds if the stock cert2 digests do not match the donor image and re-verifies the finished image before writing it.

Packaging settings are defined in `project/fleur.mk`: `CERT_WRAP`, `CERT_WRAP_STOCK`, and `CERT_WRAP_MODE`. Set `CERT_WRAP := no` to disable wrapping.

Verify a finished image with:

```bash
python3 scripts/cert_wrap.py --check build-fleur/lk-wrap.img
```

## ODIN Download Mode

### Entry Methods

- **Boot Menu**: Select **Download Mode** in the NovaLK boot menu.
- **NovaOS Power Menu**: Open **Power** in NovaOS and select **Download Mode**.
- **Hardware Key Combo**: Hold `VOL+` and `VOL-` together at power-on.
- **Fastboot**: Run `fastboot oem download`.

### Supported AT Commands

- `AT`, `ATI`, `ATE0`, `ATE1`, `ATZ`, `AT+HELP`
- `AT+DEVCONINFO`, `AT+DVIF`, `AT+VERSNAME`, `AT+PRECONFG`, `AT+CSC`
- `AT+CGMI`, `AT+CGMM`, `AT+CGMR`, `AT+CGSN`
- `AT+BATTERY`, `AT+NOVALK`, `AT+FUS?`, `AT+PARTLIST`
- `AT+ERASE=USERDATA`
- `AT+REBOOT`, `AT+REBOOT=RECOVERY`, `AT+REBOOT=FASTBOOT`, `AT+REBOOT=DOWNLOAD`, `AT+REBOOT=MENU`, `AT+POWEROFF`

### Build Configuration

Enable or disable ODIN Download Mode in `project/<name>.mk`:

```makefile
SAMSUNG_ODIN_SUPPORT := yes
SAMSUNG_ODIN_MODEL := FLEUR
```

Set `SAMSUNG_ODIN_SUPPORT := no` to compile out the ODIN protocol, AT engine, and Download Mode UI code.

## Cert2 Wrap Packaging (fleur)

`make fleur` builds the normal LK image (`build-fleur/lk-dtb.img`) and then
wraps it into the official stock container automatically:

```text
build-fleur/lk-wrap.img    (also copied to build-fleur/lk-sign.img)
```

The donor is the official stock image in `certs/stock_lk_a.img`
(SHA-256 `c62f6b776e9b006e4f999df87b1a3f5f233dd18fc2aa64ca06db21d972b2150a`).
Its `cert1`/`cert2` certificates and container layout are kept, the built
`lk` and `lk_main_dtb` payloads replace the stock payloads, and every changed
partition gets a wrapped cert2 (`--mode wrap`, the layout the fleur Preloader
accepts). The script refuses to build if the stock cert2 digests do not match
the stock image, and it re-verifies the finished image before writing it.

Settings live in `project/fleur.mk`: `CERT_WRAP`, `CERT_WRAP_STOCK`,
`CERT_WRAP_MODE`. Set `CERT_WRAP := no` to go back to the old SignTool path.

Check a finished image any time with:

```bash
python3 scripts/cert_wrap.py --check build-fleur/lk-wrap.img
```
