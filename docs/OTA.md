# OTA — GPMon v2

Status: spec + code skeleton, hardware-tested NAHI.

## Partition
FW A 0x10000 size 0x140000, FW B 0x150000 size 0x140000. Ek slot active, dusra inactive.
OTA hamesha inactive slot me likhta hai. Active slot ko OTA overwrite nahi karta.

## Flow
1. Client `POST /ota` multipart/form-data karta hai, auth token header `X-GPMon-Token`
   me (URL me nahi). Fields: `firmware` (binary file), `sha256` (64 hex chars, required).
2. Server pehle sha256 field validate karta hai (hex, length 64). Bina sha256 ke 400.
3. Binary ko inactive slot me stream karke likhta hai, saath me SHA256 compute karta hai.
   Size > slot size ho to abort, slot ko invalid mark karo.
4. Upload khatam hone par computed hash vs bheja hua hash compare karo. Mismatch ho to
   slot invalid mark karo, error JSON do, reboot mat karo.
5. Match ho to slot ko valid + boot-count=0 mark karo (PSM/LittleFS me `gpmon/ota_slot`),
   JSON ok do, phir reboot (POST /reboot jaisa 800 ms delay, ya OTA handler khud reboot kare).
6. Boot par bootloader/SDK active slot select karta hai. Nayi firmware pehli boot par
   `gpmon/ota_boot_ok` likhne se pehle 30 s tak healthy rehni chahiye (capture task + Wi-Fi up).
   Healthy hui to boot-count clear, slot confirmed.
7. Agar nayi slot do baar boot hokar healthy nahi hui (boot-count >=2), to firmware
   khud purani slot ko active mark karke reboot kare (rollback). TODO: exact Bouffalo
   slot-switch API SDK version par depend karta hai — `src/ota.c` me TODO mark hai,
   fake API invent nahi ki hai. Port karte time SDK ka `bl602` OTA / boot2 API check karo.

## Safety
- Bina hash ke no OTA. Hash URL query me bhi bhej sakte ho, lekin header preferred hai.
- OTA ke dauraan TCP sender pause karo, flash spool flush karo, phir likho.
- Power loss upload ke beech me ho to inactive slot invalid rehta hai, active slot chalta rahega.
- Web UI me file select + sha256 field + confirm dialog hai. Progress dikhao, double-submit block karo.
- Rollback ke baad bhi purana firmware + purana spool data milna chahiye — spool partition OTA se touch nahi hota.

## Test checklist (hardware par)
- [ ] Galat hash -> reject, no reboot, purana firmware chalta hai.
- [ ] Sahi hash, chhota image -> boot, version badla, data aata hai.
- [ ] Jaan-bujh kar kharab image (valid hash, bad boot) -> 2 boot ke baad rollback.
- [ ] Power cut upload ke beech me -> active slot chalta hai.
