# BLE — GPMon v2

Status: spec + code skeleton, hardware-tested NAHI. BLE TCP ko replace nahi karta.

## Role
BL602 BLE peripheral (advertise + GATT server). Phone / laptop central ban kar
connect karta hai. BLE sirf latest packet deta hai — backlog / flash spool BLE se nahi bheja jata.
TCP hi reliable delivery ka rasta hai; BLE live dekhne / Wi-Fi down hone par backup hai.

## Advertising
- Name: `GPMon_<MAC last 4 hex>` — jaise MAC `...:A1:B2` ho to `GPMon_A1B2`.
- Interval: 100 ms (fast, setup ke liye), connected hone par 1 s par slow kar sakte ho.
- Advertising data: flags, complete local name, service UUID (neeche).
- BLE default ON hai. Web se POST /ble + token se ON/OFF hota hai, setting LittleFS me persist hoti hai.

## GATT — custom 128-bit service
Service UUID (fresh, is project ke liye banaya gaya — kisi standard service se clash nahi):
`6E400001-B5A3-F393-E0A9-E50E24DCCA9E` base se derived, lekin GPMon ke liye alag:
- Service: `A1B2C001-5A3F-4E21-9C00-47504D4F4E32` ("GPMON2" ASCII tail me)
- Characteristic 1 — Latest raw packet: `A1B2C002-5A3F-4E21-9C00-47504D4F4E32`
  Properties: Notify + Read. Value: v2 data frame ka payload hissa (max 80 bytes) +
  pehle 6 bytes header summary? Nahi — simple rakho: value = raw payload (80 max),
  aur pehle 4 bytes sequence BE. Format: seq BE u32 + payload. Notify naye packet par.
- Characteristic 2 — Decoded values JSON: `A1B2C003-5A3F-4E21-9C00-47504D4F4E32`
  Properties: Notify + Read. Value: UTF-8 JSON, wahi fields jo /gpmonlive deta hai
  (grid, ac, load, spv_v, spv_i, spv_w, batt_v, charge_i, charge_w, status,
  charging_state, seq, source_id). Notify 1 s par ya naye packet par, jo pehle ho.
  JSON 512 bytes se zyada na ho — lamba ho to fields null karke chhota karo.

MTU: default 23 rakho, badi JSON ke liye MTU negotiate karne ki koshish karo, fail ho to
JSON ko chhota karo, packet ko tukdon me mat baanto.

## Security
- BLE pairing: Just Works, no passkey v2 me. Iska matlab BLE data LAN me koi bhi
  sun sakta hai — isliye BLE par koi config change, token, Wi-Fi password, OTA nahi.
  Sirf read-only live data. Config sirf web POST + token se.
- TODO: Bouffalo BLE stack ka exact API (bl602 ble / `ble` component) SDK version par
  depend karta hai. `src/ble.c` me har SDK call par TODO mark hai jahan API 100% sure nahi.
  Port karte time SDK example `ble` / `ble_peripheral` check karo, fake function invent mat karo.

## Test checklist (hardware par)
- [ ] Phone BLE scanner me GPMon_XXXX dikhta hai, connect hota hai.
- [ ] Notify on karne par latest packet 1 s me aata hai.
- [ ] Wi-Fi down hone par bhi BLE chalta hai, TCP wapas aane par dono chalte hain.
- [ ] /ble POST se OFF karne par advertising band, ON par wapas.
