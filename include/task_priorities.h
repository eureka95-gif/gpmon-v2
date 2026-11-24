/* task_priorities.h — FreeRTOS task priorities, ek jagah, reason ke saath.
   Kya karta hai: saare app task priorities + stack sizes ek jagah define karta hai.
   Chahiye: kuch nahi, sirf FreeRTOSConfig.h me configMAX_PRIORITIES >= 16.
   Dusre project me copy karo: numbers apne tasks ke hisab se badlo, reason waisa hi rakho.
   Rule: capture kabhi kisi ka wait nahi karta; jo task late ho sakta hai wo neeche hai. */
#ifndef GPMON_TASK_PRIORITIES_H
#define GPMON_TASK_PRIORITIES_H
/* Capture 12 — sabse high. Reason: UART ring 1024 B, 115200 baud par ~90 ms me bhar jata hai.
   Late hua to ring overflow -> packet loss, jo wapas nahi milta. */
#define TASK_PRIO_CAPTURE 12
#define TASK_STACK_CAPTURE 2048
/* Spill 10 — RAM queue se flash. Reason: queue full hone se pehle oldest nikalna hai,
   warna capture drop karega. Late hua to RAM queue bhar kar drop hoga, flash me jagah rehte hue. */
#define TASK_PRIO_SPILL 10
#define TASK_STACK_SPILL 1024
/* TCP sender 8 — flash/RAM se receiver ko. Reason: network slow ho sakta hai, retry lag sakta hai;
   late hua to delivery late hogi, data loss nahi (flash/RAM me pada rahega). */
#define TASK_PRIO_TCP 8
#define TASK_STACK_TCP 2048
/* WiFi/BLE 7 — connect/scan/notify. Reason: ye background hai, disconnect par reconnect
   backoff se hota hai. Late hua to WiFi reconnect late hoga, capture par asar nahi. */
#define TASK_PRIO_WIFI_BLE 7
#define TASK_STACK_WIFI_BLE 2048
/* Web 6 — httpd CGI. Reason: user ka request hai, 100 ms late bhi chalega.
   Late hua to page slow lagega, data par asar nahi. */
#define TASK_PRIO_WEB 6
#define TASK_STACK_WEB 2048
/* Background/monitor 5 — counters persist, heartbeat check, BLE notify tick.
   Reason: sabse kam urgent. Late hua to counters thode late persist honge. */
#define TASK_PRIO_BACKGROUND 5
#define TASK_STACK_BACKGROUND 1024
/* OTA — koi dedicated task nahi, on-demand: web task me 4 KiB chunks me likho, prio 6.
   Reason: OTA sabse low urgency hai, aur capture se upar kabhi nahi hona chahiye.
   Late hua to OTA slow hogi, capture chalta rahega. */
#endif
