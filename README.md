# GPMon v2 — scratch firmware (BL602)

UTL Gamma Plus data monitoring, scratch se likha hua. Purana repo use nahi hua.

**Status: mock/syntax-checked only. Hardware-tested NAHI hai. Pehle spare board par test karo.**

**FreeRTOS hata nahi hai — BL602 SDK ka WiFi / BLE / lwIP FreeRTOS pe hi chalta hai. Koi setup()/loop() sketch nahi hai; FreeRTOS tasks hain with proper priorities (capture 12 > spill 10 > TCP 8 > WiFi/BLE 7 > Web 6 > background 5, OTA on-demand low). "Arduino jaisa" ka matlab sirf SIMPLE, copy-paste reusable code hai. Details: PROJECT.md.**

## Kya karta hai
- Dual-UART capture: main UART1 (GPIO11/12) + daughter UART0 (GPIO7/16), 115200 8-N-1.
- 100 ms silence se packet framing, max 80 bytes. UART error ke baad ke bytes discard, packet flag hota hai.
- Ek sequence-numbered FIFO, RAM queue, >=350 par LittleFS flash spill. Flash backlog pehle, RAM baad me.
- TCP delivery port 9100: auto = Wi-Fi gateway, manual = configured IP/port. Protocol v2 (docs/PROTOCOL_V2.md).
- Web setup: Wi-Fi scan/connect, server config, live decoded dashboard, OTA, BLE toggle, reboot. AP `GPMon_Config`.
- BLE alternative transport: latest packet + decoded JSON notify karta hai, TCP ko replace nahi karta.
- OTA dual-slot, SHA256 ke bina nahi. Reboot button setup page par.

## Wiring
| Input | UART | RX | TX | Format |
|---|---|---|---|---|
| Main board | UART1 | GPIO11 | GPIO12 | 115200 8-N-1 |
| Daughter board | UART0 | GPIO7 | GPIO16 | 115200 8-N-1 |

> UART0 se hi BL602 boot/flash hota hai. Flash karte time daughter board disconnect karo.

## Pehli boot
1. Board ko power do, AP `GPMon_Config` join karo, `http://192.168.169.1/` kholo.
2. Landing page par setup token dikhega (sirf Wi-Fi configure hone tak). Use note karo — console par bhi ek baar print hota hai. Token kho gaya to LittleFS KV reset karna padega (docs/RELIABILITY.md).
3. Wi-Fi scan karke connect karo. AP 10 s baad band ho jayega.
4. Server config: Auto (gateway, port 9100) ya Manual IP/port. Save POST se hota hai, token chahiye.
5. Live dashboard `/gpmonlive` har 1 s poll karta hai, sirf latest packet + decoded values dikhata hai.

## Build (real SDK chahiye)
```sh
# BL_SDK_BASE env me Bouffalo SDK ka path do
export BL_SDK_BASE=/path/to/bouffalo_sdk
make CHIP=bl602 BOARD=bl602dk
# output: build/build_out/*.bin (slot A/B alag se OTA se likhe jate hain)
```
Yahan (is VM me) SDK nahi hai, isliye full build nahi hua — sirf `decode.c` ka
syntax check aur Python receiver ka py_compile hua hai. Details: docs/RELIABILITY.md.

## Files
- `src/` — main, capture, framing, queue, flash_spool, tcp_sender, wifi_prov, web, decode, ota, ble, reboot
- `include/` — headers
- `docs/` — PROTOCOL_V2, OTA, BLE, RELIABILITY
- `tools/gpmon_receiver_v2.py` — v2 receiver, v1 frames bhi accept karta hai migration ke liye
- `web/index.html` — setup + dashboard page (firmware me embed hoti hai)

## Safety
- Koi secret hardcode nahi. Token/password/IP code me nahi.
- OTA bina SHA256 ke nahi. State-changing web calls GET se nahi, POST + token se.
- `make` me local paths hardcode nahi — `BL_SDK_BASE` env se lo.
