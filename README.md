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

| Category | Supported Configuration |
|:---|:---|
| **Device** | Realme C21 (RMX3201 / `rmx2180`) |
| **SoC / PMIC** | MediaTek MT6765 / MT6357 |
| **LCM** | All stock 720x1600 panels (NT36525B, HX83102D, ILI9882N/ILI9881H, auto-detected by ID register) |
| **Touchscreen** | Himax HX83102D (SPI2 or SPI3, detected from the merged DTB) |
