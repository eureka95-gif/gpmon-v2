# GPMon Protocol v2

Status: spec only, mock-checked. v1 receiver v2 ko reject karega — migration ke liye
tools/gpmon_receiver_v2.py use karo, jo v1 bhi accept karta hai.

## Design goals
- Flags jo pehle wire par kho jate the, ab wire par jayen.
- Header corruption detect ho (header CRC).
- ACK spoof / bit-flip se data loss na ho (ACK CRC + epoch sanity).
- Device ID collision kam ho (MAC-based, 4 bytes).

## Data frame (device -> receiver, TCP)
All multi-byte integers big-endian. Total header 46 bytes + payload (<=80).

| Off | Size | Field | Notes |
|---|---|---|---|
| 0 | 4 | magic | ASCII "GPM1" |
| 4 | 1 | version | 2 |
| 5 | 1 | type | 1 = data |
| 6 | 1 | flags | bit0 truncated, bit1 uart_error, bit2 loss_before, baaki reserved 0 |
| 7 | 1 | source_id | 0 daughter UART0, 1 main UART1 |
| 8 | 4 | device_id | BL602 MAC ke last 4 bytes |
| 12 | 4 | sequence | BE u32, 0 se start, har packet +1 |
| 16 | 2 | length | BE u16, payload length (0..80) |
| 18 | 2 | dropped_before | BE u16, is packet se pehle drop hue packets (saturate 0xFFFF) |
| 20 | 2 | total_length | BE u16, truncation se pehle received bytes (saturate 0xFFFF) |
| 22 | 8 | epoch | BE u64, server epoch seconds, 0 = abhi sync nahi hua |
| 30 | 8 | first_byte_us | BE u64, monotonic us, pehle byte ka time |
| 38 | 4 | header_crc | BE u32, CRC32 (IEEE, poly 0xEDB88320, init 0xFFFFFFFF) over bytes 0..37 |
| 42 | 4 | payload_crc | BE u32, CRC32 over payload only |
| 46 | len | payload | raw UART bytes |

Receiver checks, in order: magic, version==2, type==1, length<=80, header_crc,
payload_crc. Koi bhi fail ho to frame drop karo, ACK mat do, connection band karke
dobara connect ka wait karo. Dropped frame ka sequence receiver ko nahi milega —
device retry karega, isliye dedup device_id+sequence se karo.

## ACK frame (receiver -> device)
26 bytes.

| Off | Size | Field |
|---|---|---|
| 0 | 4 | magic "GPM1" |
| 4 | 1 | version 2 |
| 5 | 1 | type 2 |
| 6 | 4 | device_id (echo) |
| 10 | 4 | sequence (echo, BE u32) |
| 14 | 8 | server_epoch (BE u64, seconds) |
| 22 | 4 | ack_crc BE u32, CRC32 over bytes 0..21 |

Device checks: magic, version, type, device_id match, sequence match, ack_crc.
Phir epoch sanity: server_epoch==0 reject; last known epoch se >86400 s ka jump
reject (purana epoch rakho, log karo). Valid epoch hi wall-clock base banta hai.

## v1 compatibility (migration only)
v1 data: 35-byte header (magic, v1, type 1, seq u32, device 2 bytes, source 1,
len u16, epoch u64, first_us u64, payload CRC32, payload). v1 ACK: 20 bytes,
magic, v1, type 2, device 2 bytes, seq, epoch u64 — CRC nahi.
tools/gpmon_receiver_v2.py v1 frame pehchan kar v1 ACK (20 bytes, bina CRC) bhejta hai,
v2 frame par v2 ACK (26 bytes, CRC ke saath). Device v2 me v1 ACK accept nahi karta —
device sirf v2 receiver se baat kare. Migration me pehle receiver upgrade karo, phir device.

## Delivery semantics
- At-most-once nahi, effectively-once receiver dedup se: ACK kho gaya to device
  dobara bhejega. Receiver (device_id, sequence) pe dedup kare, restart par bhi.
- Retry budget: max 5 attempts / 30 s per record, phir dead-letter (flash spool me
  alag mark, aage badho). Head-of-line block nahi.
- Flash ACK cursor har 16 records par persist hota hai — reset par max 15 ACKed
  records replay ho sakte hain, dedup se handle karo.
- Epoch 0 wale packets ka epoch receiver side received time se bharna, device epoch par bharosa mat karo.

## Decode (live / receiver side)
Payload bytes 1-indexed hain. Chhote packet me missing field = null, kabhi out-of-bounds nahi.
- grid byte(2) V; ac byte(9) V; load byte(10)*256+byte(11) %
- spv_v (byte(16)*256+byte(15))*byte(26)/10 V; spv_i byte(17)/10 A; spv_w spv_v*spv_i W
- batt_v (byte(21)*256+byte(20))*byte(26)/100 V; charge_i byte(22)/10 A; charge_w batt_v*charge_i W
- status byte(12): 8 mains, 9 batt, 13 low; charging_state byte(19)
