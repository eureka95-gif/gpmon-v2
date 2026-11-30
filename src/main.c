/* main.c — entry. FreeRTOS tasks banata hai, koi setup()/loop() sketch NAHI hai.
   Kya karta hai: board_init, counters/auth/spool/seq init, phir tasks start, scheduler.
   Chahiye: saare modules ke public init/start API — kisi ka internal state nahi.
   Dusre project me copy karo: task list aur priorities badlo (include/task_priorities.h).
   Priorities: capture 12 > spill 10 > TCP 8 > WiFi/BLE 7 > Web 6 > background 5. */
#include "board.h"
#include "common.h"
#include "gpmon_queue.h"
#include "capture.h"
#include "flash_spool.h"
#include "tcp_sender.h"
#include "wifi_prov.h"
#include "web.h"
#include "ble.h"
#include "auth.h"
#include "counters.h"
#include "hal.h"
#include "task_priorities.h"
#include "FreeRTOS.h"
#include "task.h"
#include "bflb_mtimer.h"
#include <stdio.h>
static gpmon_queue_t s_queue;
static void capture_task(void *arg) {
  (void)arg;
  for (;;) { gpmon_capture_poll(); vTaskDelay(pdMS_TO_TICKS(1)); }
}
static void spill_task(void *arg) {
  gpmon_queue_t *q = (gpmon_queue_t *)arg;
  for (;;) {
    if (gpmon_queue_count(q) >= GPMON_SPILL_THRESHOLD) {
      gpmon_record_t r;
      if (gpmon_queue_claim_head(q, &r)) {
        if (gpmon_spool_push(&r) == 0) gpmon_queue_finish_claim(q);
        else { gpmon_queue_cancel_claim(q); vTaskDelay(pdMS_TO_TICKS(250)); }
      } else vTaskDelay(pdMS_TO_TICKS(2));
    } else vTaskDelay(pdMS_TO_TICKS(10));
  }
}
static void background_task(void *arg) {
  (void)arg; uint32_t last_ms = 0;
  for (;;) {
    gpmon_wifi_tick();
    if (hal_millis() - last_ms > 60000u) { last_ms = hal_millis(); gpmon_counters_persist(); }
    /* Heartbeat: capture >10 s stall ho to reset. TODO: last poll time check karo. */
    vTaskDelay(pdMS_TO_TICKS(1000));
  }
}
/* vApplicationStackOverflowHook SDK ke wifi4 adapter (rtos_al.c) me hai —
   yahan dobara define karne par link error aata hai, isliye yahan nahi. */
void vApplicationMallocFailedHook(void) { printf("MALLOC FAILED\r\n"); hal_system_reset(); }
int bl_rand(void) { /* SDK TRNG wrapper — TODO: bflb_trng_readlen check karo */ return (int)(hal_random_u32() >> 1); }
int main(void) {
  board_init();
  printf("\r\n%s\r\n", GPMON_VERSION_STR);
  printf("FreeRTOS tasks: capture 12 > spill 10 > TCP 8 > WiFi/BLE 7 > Web 6 > background 5\r\n");
  gpmon_counters_init(); gpmon_auth_init();
  gpmon_queue_init(&s_queue);
  if (gpmon_spool_init() != 0) printf("WARN: spool unavailable, RAM-only\r\n");
  if (gpmon_seq_init() != 0) printf("WARN: seq init failed\r\n");
  if (!gpmon_capture_init(&s_queue)) printf("ERROR: UART init failed\r\n");
  gpmon_wifi_start();
  gpmon_web_init();
  gpmon_ble_start();
  hal_watchdog_init();
  xTaskCreate(capture_task, "capture", TASK_STACK_CAPTURE, NULL, TASK_PRIO_CAPTURE, NULL);
  xTaskCreate(spill_task, "spill", TASK_STACK_SPILL, &s_queue, TASK_PRIO_SPILL, NULL);
  xTaskCreate(gpmon_tcp_task, "tcp", TASK_STACK_TCP, &s_queue, TASK_PRIO_TCP, NULL);
  xTaskCreate(background_task, "bg", TASK_STACK_BACKGROUND, NULL, TASK_PRIO_BACKGROUND, NULL);
  vTaskStartScheduler();
  printf("ERROR: scheduler returned\r\n");
  for (;;) hal_delay_ms(1000);
}
