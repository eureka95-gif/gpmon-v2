/* reboot.c — POST /reboot ke baad flush + ~800 ms baad reset.
   Kya karta hai: spool flush, counters persist, TCP close (caller), phir hal_system_reset().
   Chahiye: flash_spool.h + counters.h + hal.h. Koi web/TCP internal state nahi.
   Dusre project me copy karo: flush list badlo. */
#include "reboot.h"
#include "flash_spool.h"
#include "counters.h"
#include "hal.h"
#include "FreeRTOS.h"
#include "task.h"
#include <stdio.h>
void gpmon_reboot_request(void) {
  /* Web handler se bulaya jata hai — JSON reply jaane ke liye delay yahan nahi, main me timer se. */
  printf("Reboot requested\r\n");
}
void gpmon_reboot_now(void) {
  gpmon_spool_flush();
  gpmon_counters_persist();
  hal_delay_ms(800);
  hal_system_reset();
  for(;;) hal_delay_ms(1000);
}
