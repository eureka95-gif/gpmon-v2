/* hal.h — tiny time/random/reset helpers over Bouffalo SDK.
   Kya karta hai: millis, delay, print, MAC (TODO), watchdog feed, reset, random.
   Chahiye: bflb_mtimer + bflb_sec_trng. Koi FreeRTOS/WiFi/LittleFS dependency nahi.
   Dusre project me copy karo: sirf hal.c me SDK calls badlo, ye header waisa hi rahega.
   Note: ye Arduino sketch layer NAHI hai — setup()/loop() yahan nahi hai. */
#ifndef GPMON_HAL_H
#define GPMON_HAL_H
#include <stdint.h>
#include <stdbool.h>
#ifdef __cplusplus
extern "C" {
#endif
uint32_t hal_millis(void);
void hal_delay_ms(uint32_t ms);
void hal_serial_print(const char *s);
void hal_serial_println(const char *s);
int hal_get_mac(uint8_t mac[6]);
void hal_watchdog_feed(void);
void hal_watchdog_init(void);
void hal_system_reset(void);
uint32_t hal_random_u32(void);
#ifdef __cplusplus
}
#endif
#endif
