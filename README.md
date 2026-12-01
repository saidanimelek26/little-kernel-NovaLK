## What is NovaLK?

**NovaLK** is a custom MediaTek **Little Kernel (LK)** bootloader environment built around an anti-aliased 32-bit true-color graphics compositor, unified touch/haptics input stack, persistent flash settings, and a smartphone-style **NovaOS** launcher running directly in bootloader space.

### Key Highlights

- **High-Speed Dirty-Region Graphics Engine (`nova_gfx`)**: Temporary offscreen shadow compositing with scanline-level cache flushing (`video_flush_region`) on DSI video-mode panels for tear-free, low-latency UI updates and smooth slide transitions.
- **Realistic Smartphone Launcher UI (`NovaOS 2.0`)**: Multi-stop procedural aurora wallpapers, frosted-glass panels and floating dock, live RTC/telemetry hero widget, quick brightness and theme bar, and vibrant true-color gradient squircle app icons.
- **Unified Input & Non-Blocking Haptics (`nova_input`)**: Debounced touch tap/release and directional swipe detection across all screens, hardware key fallback (`VOL+`/`VOL-`/`POWER`), and non-blocking MT6357 PMIC vibration feedback.
- **Persistent Settings & Boot Security (`lock_store`, `lock_ui`)**: Dual-slot CRC32-protected storage in flash supporting SHA-256 PIN/Pattern boot lock alongside persistent theme, backlight brightness, haptics, auto-boot timer, diagnostics toggle, and game high scores.
- **Built-in NovaOS Suite**:
  - **System & Diagnostics**: System Info, GPT Storage Explorer with live Partition Header Hex Dump, Preloader/LK RAM Boot Log Viewer, Hardware Diagnostics (Touch Canvas, Display RGB/Pattern Test, Live Keys & Haptics), Settings, and 4-stage CONSYS Wi-Fi bring-up console.
  - **Utilities & Games**: Hardware RTC Analog/Digital Clock & Stopwatch with laps, Calculator, Paint Studio (8 colors, eraser, 3 brush sizes), **Pac-Man**, **Snake** (with wall-wrap mode), and **2048**.
- **Upgraded Fastboot Interface & OEM Commands**: Live USB connection telemetry, real-time Fastboot Command Activity Console, touch reboot/power actions, and custom OEM commands (`fastboot oem novalk-info`, `fastboot oem battery`, `fastboot oem backlight <10-100>`, `fastboot oem reboot-menu`).

## Supported Hardware

| Category | Supported Configuration |
|:---|:---|
| **Device** | Realme C21 (RMX3201 / `rmx2180`) |
| **SoC / PMIC** | MediaTek MT6765 / MT6357 |
| **LCM** | `hx83102d_hdp_dsi_vdo_truly_truly_zal3251` (720x1600) |
| **Touchscreen** | Himax HX83102D (SPI2) |
