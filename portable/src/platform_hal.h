/**
 * @file platform_hal.h
 * @brief GameLink AP - Platform Abstraction Layer
 *
 * Porting to a new MCU platform: implement these functions.
 * All other GameLink code is platform-independent.
 */
#ifndef PLATFORM_HAL_H
#define PLATFORM_HAL_H

#include <stdint.h>
#include <stddef.h>

#ifdef __cplusplus
extern "C" {
#endif

/* ===== WiFi AP Control ===== */

/**
 * Start a WiFi SoftAP (Access Point).
 * @param ssid      SSID string (max 32 chars)
 * @param password  WPA2 password (min 8 chars)
 * @param channel   WiFi channel (1-13)
 * @return 0 on success, negative on error
 */
int hal_wifi_ap_start(const char *ssid, const char *password, uint8_t channel);

/**
 * Stop the WiFi AP.
 */
void hal_wifi_ap_stop(void);

/**
 * Disable client-to-client isolation (enable MAC bridge between STA clients).
 * This is the KEY feature that makes LAN play work without explicit TCP relay.
 * On most platforms, AP isolation is OFF by default, so you may only need to
 * ensure it's not explicitly enabled.
 */
void hal_wifi_ap_disable_isolation(void);

/* ===== DHCP Server ===== */

/**
 * Get the number of active DHCP leases.
 * @return number of connected clients
 */
int hal_dhcp_get_client_count(void);

/**
 * Get DHCP client info by index.
 * @param index     client index (0 to count-1)
 * @param ip_out    output IP string buffer (min 16 bytes)
 * @param mac_out   output MAC string buffer (min 18 bytes, "xx:xx:xx:xx:xx:xx")
 * @param hostname_out  output hostname buffer (min 64 bytes)
 * @return 0 on success, negative if index invalid
 */
int hal_dhcp_get_client(int index, char *ip_out, char *mac_out, char *hostname_out);

/* ===== System ===== */

/**
 * Get system uptime in milliseconds.
 */
uint32_t hal_get_tick_ms(void);

/**
 * Sleep for the specified number of milliseconds.
 */
void hal_sleep_ms(uint32_t ms);

/**
 * Software reset the device.
 */
void hal_reset(void);

/**
 * Print a string to the debug/console output (UART or USB CDC).
 */
void hal_console_puts(const char *s);

#ifdef __cplusplus
}
#endif
#endif /* PLATFORM_HAL_H */
