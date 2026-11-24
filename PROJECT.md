# GPMon v2 — Project Spec (scratch rewrite)

Status: DRAFT, mock/syntax-checked only. NOT hardware-tested, NOT phone-tested.
Date: 2026-11-24. Source: user spec only. Old GitHub repo NOT used, NOT read, NOT copied.

## FINAL ARCHITECTURE — FreeRTOS tasks, SIMPLE code, NO setup()/loop() sketch (2026-11-24)
User ne clarify kiya, ye final hai:
- **FreeRTOS tasks hi use karo, with proper priorities. `setup()`/`loop()` wala Arduino sketch format MAT banao.**
  Koi `.ino` file nahi hai, `main()` FreeRTOS tasks banata hai.
- **"Arduino jaisa" ka matlab sirf SIMPLE code hai:** chhota, readable, ek module ek kaam,
  copy-paste reusable. Har module self-contained hai: `.h` + `.c`, clear init/start API,
  minimal dependencies. Har file ke top pe 3–4 line comment hai: ye module kya karta hai,
  use karne ke liye kya chahiye, dusre project me copy karne ke liye kya change karna padega.
- **Module dependencies (sirf public API se baat, koi global spaghetti nahi):**
  | Module | Sirf in pe depend karta hai | Dusre project me |
  |---|---|---|
  | decode.c/h | kuch nahi (sirf stdint) | jaisa hai waisa copy karo |
  | common.c/h (CRC32) | kuch nahi | jaisa hai waisa copy karo |
  | queue.c/h | FreeRTOS critical section only | capacity badlo, bas |
  | framing.c/h | queue + tcp_sender (seq only) | seq source badlo |
  | capture.c/h | UART + framing + queue + hal (watchdog) | pin/baud badlo |
  | flash_spool.c/h | queue + LittleFS | partition naam badlo |
  | tcp_sender.c/h | queue + web (server config) + hal | IP/port badlo |
  | wifi_prov.c/h | wifi_mgmr + hal | SSID/AP naam badlo |
  | web.c/h | lwIP httpd + auth + decode | endpoints badlo |
  | ota.c/h | flash + hal | slot address badlo |
  | ble.c/h | decode + hal | UUID badlo |
  | reboot.c/h | flash_spool + hal | — |
  | auth.c/h | hal (random) + LittleFS KV | KV key badlo |
  | counters.c/h | kuch nahi | — |
  | hal.c/h | bflb_mtimer + bflb_sec_trng | SDK calls badlo |
  Koi module dusre module ke internal state ko directly touch nahi karta.
- **FreeRTOS HATAO MAT. BL602 Bouffalo SDK ka WiFi / BLE / lwIP sab FreeRTOS pe hi chalta hai.**
  User sahi tha: bina FreeRTOS ke chalega nahi, aur extra burden se capture fail ho sakta hai —
  isliye capture ko sabse high priority di hai, aur baaki sab neeche hai.
- Capture ko fail hone se bachane ke liye:
  * UART ISR sirf byte ko ring me dalta hai, ISR me koi blocking / printf / flash / TCP kaam nahi.
  * Ring 1024 bytes per UART.
  * Capture task kabhi block nahi hota: queue full ho to packet drop count karo, flash/TCP ka wait mat karo.
  * Spill aur TCP alag tasks hain, wo head record ko chhoti critical section me copy karke nikalte hain,
    slow kaam local copy par karte hain — capture ke head ko block nahi karte.
  * Har task me koi long delay ya blocking wait nahi — sab `hal_millis()` based non-blocking state machine.
  * OTA sirf idle me / user command pe, capture chalu rehte hue flash write 4 KiB chunks me.
  * Watchdog + task heartbeat: capture har poll par feed karta hai, monitor har 1 s check karta hai,
    koi task >10 s stall kare to log + reset.
- **Simplicity over cleverness:**
  LittleFS spool simple append-only circular log + head offset + checkpoint har 16 ACK.
  TCP sender simple: ek record, ACK ya timeout, retry limit, phir next. WiFi simple backoff.
  OTA simple inactive slot + SHA256 + reboot. Zyada abstraction / mutex NAHI.

## Priority table (code me bhi: include/task_priorities.h)
| Task | Prio | Stack | Kyun itni hai — late hua to kya hoga |
|---|---|---|---|
| Capture | 12 | 2048 | Sabse high. Ring ~90 ms me bhar jata hai. Late hua to ring overflow -> packet loss, wapas nahi milta. |
| Spill (RAM->flash) | 10 | 1024 | Queue full hone se pehle oldest nikalna hai. Late hua to RAM queue bhar kar drop hoga. |
| TCP sender | 8 | 2048 | Network slow ho sakta hai. Late hua to delivery late hogi, data loss nahi (flash/RAM me pada rahega). |
| WiFi/BLE | 7 | 2048 | Background. Late hua to reconnect late hoga, capture par asar nahi. |
| Web (httpd CGI) | 6 | 2048 | User request hai, 100 ms late bhi chalega. Late hua to page slow lagega. |
| Background/monitor | 5 | 1024 | Counters + heartbeat check. Late hua to counters thode late persist honge. |
| OTA | — (on-demand, web task me, prio 6) | — | Sabse low urgency, capture se upar kabhi nahi. Late hua to OTA slow hogi. |
lwIP / WiFi / BLE ke SDK-internal tasks alag hain, unko chhedo mat.

## Goal
BL602 par scratch se likha hua GPMon v2 firmware: dual-UART solar data capture,
RAM + LittleFS flash spool, TCP delivery, web setup, BLE alternative transport,
OTA, aur decoded live dashboard — purane v1 ke silent data-loss bugs ke bina,
lekin simple code se.

## Platform
- Chip: BL602, board bl602dk, Bouffalo SDK, FreeRTOS (rahega — WiFi/BLE/lwIP usi pe chalta hai), lwIP, LittleFS.
- UART1 (main): RX GPIO11, TX GPIO12. UART0 (daughter): RX GPIO7, TX GPIO16.
  Dono 115200 8-N-1, no flow control.
- WARNING: UART0 wahi UART hai jisse BL602 boot/flash hota hai.
  Flash karte time daughter board disconnect karo, ya board ko boot mode me rakho.
- Flash 4 MB, dual slot (OTA ke liye) — MEDIA MAXIMISED (2026-11-24 redesign):
  FW A 0x10000 size 0xC0000 (768 KiB), FW B 0xD0000 size 0xC0000 (768 KiB).
  Firmware estimate ~500–700 KiB (simple Arduino-style), isliye 768 KiB slot me
  ~70–270 KiB margin hai — blindly 1.25 MB mat do.
  mfg 0x190000 32 KiB, factory 0x198000 32 KiB, DATA 0x1A0000 16 KiB,
  KEY 0x1A4000 8 KiB, PSM 0x1A6000 32 KiB (kam mat karo — KV: WiFi, token, sequence, config),
  media 0x1AE000 size 0x252000 = 2,376 KiB (2.32 MiB). Total 4 MiB, sab 4 KiB aligned.
  TODO: mfg/factory/DATA/KEY ke exact SDK minimums SDK partition doc se ek baar verify karo.
- Offline retention (spool record 112 bytes: struct 104 + magic/CRC 8; assumption: 1 packet / 5 s,
  ye measured nahi hai, assumption likhi hai):
  | Packet rate | Per day | Nayi media 2.32 MiB | Purani media 1 MiB |
  |---|---|---|---|
  | 1 pkt / 1 s | 86,400, 9.23 MB/day | 0.25 din (~6 ghante) | 0.11 din (~2.6 ghante) |
  | 1 pkt / 5 s | 17,280, 1.85 MB/day | 1.26 din (~30 ghante) | 0.54 din (~13 ghante) |
  | 1 pkt / 10 s | 8,640, 0.92 MB/day | 2.51 din (~60 ghante) | 1.08 din (~26 ghante) |
  Matlab nayi media purani se 2.33x zyada offline data bachati hai. Spool code me media size
  partition (`bflb_mtd_info`) se aati hai, hardcode nahi. Full hone par oldest drop karne se
  pehle `spool_oldest_dropped` counter + log — kabhi silently overwrite nahi.
- Receiver side (phone/PC) is firmware ka hissa nahi hai; tools/ me sirf reference receiver hai.

## Behaviour to preserve (v1 se)
- Dono UART ek hi sequence-numbered FIFO me jaate hain, UART1 pehle service hota hai.
  source_id: 1 = main UART1, 0 = daughter UART0.
- Packet framing: 100 ms UART silence se packet close hota hai. Max payload 80 bytes.
- RAM queue, phir >=350 records par oldest LittleFS flash me spill.
  Flash backlog pehle bhejo, RAM baad me. Receiver dedup kare device_id + sequence se.
- TCP receiver port 9100. Auto mode = current Wi-Fi gateway, manual = configured IPv4 + port.
- Web setup: Wi-Fi scan/connect, server config, live dashboard. Setup AP: GPMon_Config.
- AP successful connect ke 10 s baad band hota hai.

## Reliability fixes (must-have)
1. Wire pe flags: truncated, UART-error, loss-before, dropped_before u16,
   total_length u16, header CRC32 + payload CRC32. Protocol v2, version=2.
2. ACK pe CRC32, seq+device validate, server epoch sanity (0 reject,
   last known epoch se >1 din ka jump reject, purana epoch rakho).
3. Per-record retry budget: max 5 attempts / 30 s, phir flash dead-letter me park
   karo, agle record pe jao. Kabhi head-of-line block nahi.
4. Wi-Fi disconnect handle, exponential backoff reconnect 2s,4s,8s... max 60s,
   5 min offline ke baad setup AP wapas kholo.
5. Auth: state-changing endpoints sirf POST, setup token required.
   Token first boot par random banta hai, LittleFS KV me store, console par
   sirf ek baar print, AP landing page par sirf Wi-Fi configure hone tak dikhe.
   Token/password/IP kabhi URL me nahi, kabhi log me nahi. XSS fix: textContent only.
6. Device ID: BL602 MAC / chip unique ID, 6 bytes, frame me last 4 bytes.
   16-bit TRNG ID nahi. Sequence blocks of 100 reserve, LittleFS persist.
   Flash ACK cursor har 16 records par checkpoint (32 nahi).
7. Ring buffer 1024 bytes per UART, poll me poora drain, overflow ko loss count karo.
   Hardware watchdog + loop heartbeat: loop >10 s stall kare to reset.
   FreeRTOS stack-overflow check on. Counters persist karo.
8. Flash spool: corrupt/non-blank media partition par hamesha ke liye brick nahi —
   web se POST + auth + confirmation se sirf media partition ka factory reset.
   Spool simple hai: append-only, head offset, pending==0 par truncate to 0. No compaction.

## New features
- OTA: POST /ota multipart, inactive slot me likho, SHA256 verify (bina hash ke no OTA),
  slot valid mark karo, reboot, nayi slot do baar boot fail kare to purani slot pe rollback.
  Boot-count PSM/LittleFS me. Docs: docs/OTA.md.
- BLE: BL602 BLE peripheral, custom 128-bit service UUID, ek characteristic
  latest raw packet (notify), ek decoded values JSON (notify, 1 s ya naye packet par).
  Advertising name GPMon_<MAC last 4>. BLE default ON, web se POST /ble se toggle.
  BLE TCP ko replace nahi karta, wahi latest packet bhejta hai. Docs: docs/BLE.md.
- gpmonlive latest-only: LIVE_HISTORY_DEPTH=1. GET /gpmonlive sirf latest packet
  deta hai, hex/ascii + decoded fields. 5-6 packets nahi. Dashboard 1 s par poll karta hai.
  Decode config.json formulas se (neeche). Packet chhota ho to us field ko null rakho,
  kabhi out-of-bounds read nahi.
- Reboot: POST /reboot + auth token, UI me confirm dialog, server flash spool +
  ACK cursor + sequence flush kare, TCP band kare, JSON ok de, ~800 ms baad SDK reset.
  Button index setup page aur /serverconfig dono par.

## Decode (config.json, 1-indexed payload bytes)
- grid = byte(2) V
- ac = byte(9) V
- load = byte(10)*256+byte(11) %
- spv_v = (byte(16)*256+byte(15))*byte(26)/10 V
- spv_i = byte(17)/10 A
- spv_w = spv_v * spv_i W
- batt_v = (byte(21)*256+byte(20))*byte(26)/100 V
- charge_i = byte(22)/10 A
- charge_w = batt_v * charge_i W
- status = byte(12) (8 mains, 9 batt, 13 low)
- charging_state = byte(19)
Decoder C me src/decode.c me pure functions hain, JS dashboard me wahi formulas mirror hain.

## Defaults
- Wi-Fi AP: GPMon_Config, open sirf setup ke liye (token page ke saath), channel 1.
- TCP port default 9100, server mode default auto (gateway).
- BLE default ON. OTA default OFF until hash diya jaye.
- Max payload 80, frame gap 100000 us, spill threshold 350, queue target 50 KiB.
- Retry: 5 attempts / 30 s. Reconnect backoff max 60 s. AP reopen 5 min offline.
- Token: 32 hex chars, LittleFS KV `gpmon/setup_token`, first boot random.

## Definition of done
- [ ] `gcc -fsyntax-only` decode.c pure logic pass; `python -m py_compile` receiver pass.
- [ ] Bouffalo SDK toolchain se `make CHIP=bl602 BOARD=bl602dk` build pass (needs real SDK, yahan nahi hua).
- [ ] Mock test: v2 frame encode/decode + CRC, ACK reject cases, decode short-packet nulls.
- [ ] Real BL602 par boot, UART capture, TCP ACK, Wi-Fi disconnect/reconnect,
      OTA hash-fail + success, BLE advertise, reboot — sab phone/hardware par verify.
      Jab tak hardware test nahi, "tested" mat bolo.

## Non-goals
- Old repo ka code reuse, old v1 frame ko default banana, receiver ko firmware me daalna.
- TLS (v2 me nahi; LAN-only assumption document karo, future work).
- Koi secret hardcode nahi: Wi-Fi password, token, IP code me nahi.
- Complex FreeRTOS task jungle, complex LittleFS compaction, complex queue claim logic.
- FreeRTOS hatana, ya capture task ko low priority dena, ya ISR me blocking kaam karna.
