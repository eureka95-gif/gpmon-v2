# Reliability — GPMon v2

Ye file batati hai v1 ke kaun se bugs v2 me kaise fix hue, aur kya abhi bhi verify karna baaki hai.

## Fixes (v1 audit -> v2)
1. **Flags wire par kho jate the** -> v2 frame me flags byte + dropped_before + total_length + header CRC. Receiver ko pata chalta hai packet truncated tha ya UART error tha.
2. **ACK bina CRC, epoch blind trust** -> v2 ACK me CRC32, seq+device check, epoch 0 ya >1 din jump reject.
3. **Head-of-line block** -> per-record retry 5 attempts / 30 s, phir dead-letter (flash, alag mark), agla record. TCP task kabhi ek record par atak kar poori queue block nahi karta.
4. **Wi-Fi disconnect ka koi handle nahi** -> disconnect event, backoff 2/4/8...60 s, 5 min offline par setup AP wapas.
5. **Web bina auth, GET se state change, password log** -> POST + setup token, token/password/IP kabhi URL/log me nahi, SSID textContent se.
6. **16-bit TRNG device ID** -> MAC last 4 bytes. Sequence block 100, ACK checkpoint har 16 records.
7. **512-byte ring, overflow chhup jata tha** -> 1024-byte ring per UART, full drain, overflow = loss count. Watchdog + heartbeat >10 s stall par reset, stack-overflow check on.
8. **Corrupt flash = hamesha brick** -> web POST + auth + confirm se sirf media partition factory reset. Spool data usme jayega — confirm dialog me saaf likha hai.

## Counters (persisted, LittleFS KV `gpmon/counters`)
rx_bytes, ring_overflows, uart_errors, packets_completed, packets_dropped,
packets_truncated, bytes_truncated, tcp_retries, tcp_dead_letter, wifi_disconnects,
wifi_reconnects, flash_write_failures, flash_corrupt, ota_attempts, ota_failures,
ble_notifies, spool_oldest_dropped. Console par har 60 s print, web /gpmonlive me bhi.

## FreeRTOS + capture — user sahi hai, FreeRTOS hatao mat
- FreeRTOS rahega: BL602 SDK WiFi / BLE / lwIP sab FreeRTOS pe chalta hai.
  Koi setup()/loop() sketch nahi hai — FreeRTOS tasks with proper priorities hain (PROJECT.md table).
- UART ISR sirf byte ko ring me dalta hai. ISR me koi blocking / printf / flash / TCP kaam nahi.
- Ring 1024 bytes per UART, poll me poora drain.
- Priorities: capture 12 (sabse high), sender (TCP+spill) 8, background/monitor 6.
  BLE / WiFi / Web / OTA sab capture se neeche. Extra burden se capture fail nahi hoga,
  kyunki capture task preempt karta hai aur kabhi block nahi hota.
- Capture kabhi block nahi: queue full ho to packet drop + count, flash/TCP ka wait nahi.
  Sender task head record ko chhoti critical section me copy karta hai, slow kaam local
  copy par karta hai, success par hi tail badhata hai.
- Har task me koi long delay ya blocking wait nahi — sab `hal_millis()` based non-blocking
  state machine. OTA flash write 4 KiB chunks me, capture chalu rehte hue.
- Sirf 3 app tasks hain, jungle nahi. SDK-internal lwIP/WiFi/BLE tasks ko chhedo mat.

## Partition + offline retention (media maximised)
- FW slot 768 KiB each (estimate ~500–700 KiB firmware), media 2,376 KiB (2.32 MiB),
  PSM 32 KiB. Layout: `config/partition_cfg_4M.toml`, total 4 MiB verify kiya.
- Spool record 112 bytes (struct 104 + magic/CRC 8). Assumption (measured nahi): 1 packet / 5 s.
- Retention: 1 pkt/5s par nayi media 1.26 din (~30 ghante), purani 1 MiB par 0.54 din (~13 ghante).
  1 pkt/10s par 2.51 din vs 1.08 din. 1 pkt/1s par 0.25 din vs 0.11 din. Nayi media 2.33x.
- Spool size partition se aati hai (`bflb_mtd_info`), hardcode nahi. Full hone par oldest drop
  karne se pehle `spool_oldest_dropped` counter badhao + log karo — kabhi silently overwrite nahi.

## Watchdog / heartbeat
- Hardware watchdog: har poll par capture task feed karta hai, sirf tab jab usne poll kiya ho.
- Task heartbeat: capture, sender, background har loop me timestamp update karte hain.
  Monitor task har 1 s check karta hai, koi task >10 s purana ho to log + system reset.
- FreeRTOS `configCHECK_FOR_STACK_OVERFLOW=2`, hook par log + reset.
- TODO: BL602 WDT ka exact API (`bflb_wdg` / `GLB` ?) SDK version par depend karta hai —
  `src/hal.c` me TODO mark hai, fake API invent nahi ki.

## What was checked here (is VM me)
- `gcc -fsyntax-only` on `src/decode.c` (pure logic, no SDK headers) — PASS, neeche dekho.
- `python3 -m py_compile tools/gpmon_receiver_v2.py` — PASS.
- Baaki C files SDK headers par depend karte hain, isliye is VM me syntax check nahi hua.
  Unhe `make CHIP=bl602 BOARD=bl602dk` se real SDK toolchain par build karna hoga.

## What still needs hardware (NOT done)
Boot, UART capture dono port, TCP ACK + retry + dead-letter, Wi-Fi drop/reconnect,
OTA hash-fail/success/rollback, BLE advertise/notify, reboot flush, flash reset.
Jab tak ye hardware par pass nahi, firmware ko "tested" mat bolo.
