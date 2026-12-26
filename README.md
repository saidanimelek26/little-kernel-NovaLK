## What is NovaLK V3?

**NovaLK V3** is a custom MediaTek **Little Kernel (LK)** bootloader environment built around an anti-aliased 32-bit true-color graphics compositor, unified touch/haptics input stack, persistent flash settings, Samsung ODIN Download Mode with AT command support, and a smartphone-style **NovaOS 3.0** launcher running directly in bootloader space.

### Key Highlights

- **High-Speed Dirty-Region Graphics Engine (`nova_gfx`)**: Temporary offscreen shadow compositing with scanline-level cache flushing (`video_flush_region`) on DSI video-mode panels for tear-free, low-latency UI updates and smooth slide transitions.
- **Realistic Smartphone Launcher UI (`NovaOS 3.0`)**: Multi-stop procedural aurora wallpapers, frosted-glass panels and floating dock, live RTC/telemetry hero widget, quick brightness and theme bar, and vibrant true-color gradient squircle app icons.
- **Unified Input & Non-Blocking Haptics (`nova_input`)**: Debounced touch tap/release and directional swipe detection across all screens, hardware key fallback (`VOL+`/`VOL-`/`POWER`), and non-blocking MT6357 PMIC vibration feedback.
- **Persistent Settings & Boot Security (`lock_store`, `lock_ui`)**: Dual-slot CRC32-protected storage in flash supporting SHA-256 PIN/Pattern boot lock alongside persistent theme, backlight brightness, haptics, auto-boot timer, diagnostics toggle, and game high scores.
- **Built-in NovaOS Suite**:
  - **System & Diagnostics**: System Info, GPT Storage Explorer with live Partition Header Hex Dump, Preloader/LK RAM Boot Log Viewer, Hardware Diagnostics (Touch Canvas, Display RGB/Pattern Test, Live Keys & Haptics), Settings, and 4-stage CONSYS Wi-Fi bring-up console.
  - **Utilities & Games**: Hardware RTC Analog/Digital Clock & Stopwatch with laps, Calculator, Paint Studio (8 colors, eraser, 3 brush sizes), **Pac-Man**, **Snake** (with wall-wrap mode), and **2048**.
- **Upgraded Fastboot Interface & OEM Commands**: Live USB connection telemetry, real-time Fastboot Command Activity Console, touch reboot/power actions, and custom OEM commands (`fastboot oem novalk-info`, `fastboot oem battery`, `fastboot oem backlight <10-100>`, `fastboot oem reboot-menu`, `fastboot oem download`).
- **Samsung ODIN Download Mode & AT Engine**: Portable USB CDC-ACM (`0x04e8:0x685d`) ODIN v2.0 protocol implementation supporting `ODIN`/`LOKE` handshake, `DVIF` device info, dynamic GPT-to-PIT synthesis, raw and multi-sequence Android sparse image flashing, live NovaLK Download Mode UI (telemetry, progress bar, activity console, and busy-locked touch controls), and interactive AT commands over the same COM interface.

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

Enable or disable ODIN Download Mode per project in `project/<name>.mk`:

```makefile
SAMSUNG_ODIN_SUPPORT := yes
SAMSUNG_ODIN_MODEL := RMX3201
```

Set `SAMSUNG_ODIN_SUPPORT := no` to compile out all ODIN protocol, AT engine, and Download Mode UI code.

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

## Supported Hardware

| Category | Supported Configuration |
|:---|:---|
| **Device** | Realme C21 (RMX3201 / `rmx2180`) |
| **SoC / PMIC** | MediaTek MT6765 / MT6357 |
| **LCM** | `hx83102d_hdp_dsi_vdo_truly_truly_zal3251` (720x1600) |
| **Touchscreen** | Himax HX83102D (SPI2) |
