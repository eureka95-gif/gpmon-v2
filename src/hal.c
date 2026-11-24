/* hal.c — tiny time/random/reset helpers. Dekho hal.h top comment.
   Copy-paste: sirf is file me SDK calls badlo. Koi setup()/loop() yahan nahi. */
#include "hal.h"
#include "bflb_mtimer.h"
#include "bflb_sec_trng.h"
#include <stdio.h>
#include <string.h>
uint32_t hal_millis(void) { return (uint32_t)(bflb_mtimer_get_time_us() / 1000ull); }
void hal_delay_ms(uint32_t ms) { bflb_mtimer_delay_ms(ms); }
void hal_serial_print(const char *s) { if (s) printf("%s", s); }
void hal_serial_println(const char *s) { if (s) printf("%s\r\n", s); else printf("\r\n"); }
int hal_get_mac(uint8_t mac[6]) {
  /* TODO: exact SDK MAC API SDK version par check karo. Fail ho to -1, caller fake MAC mat banaye. */
  if (!mac) return -1;
  memset(mac, 0, 6);
  return -1;
}
void hal_watchdog_init(void) { /* TODO: BL602 WDT API sure nahi, stub no-op. SDK wdg example se bharo. */ }
void hal_watchdog_feed(void) { /* TODO: same — feed only from capture task */ }
void hal_system_reset(void) {
  /* TODO: GLB_SW_System_Reset() jaisa SDK call check karo. Tab tak watchdog timeout se reset. */
  for (;;) { hal_delay_ms(1000); }
}
uint32_t hal_random_u32(void) {
  uint32_t v = 0;
  if (bflb_trng_readlen((uint8_t *)&v, sizeof(v)) != 0) v = hal_millis() * 2654435761u;
  return v;
}
