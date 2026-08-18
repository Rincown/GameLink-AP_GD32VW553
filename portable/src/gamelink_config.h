/**
 * @file gamelink_config.h
 * @brief GameLink AP - User Configuration
 *
 * Edit these values to customize the AP behavior.
 */
#ifndef GAMELINK_CONFIG_H
#define GAMELINK_CONFIG_H

/* ===== WiFi AP Settings ===== */
#define AP_SSID         "GameLink-AP"
#define AP_PASSWORD     "12345678"
#define AP_CHANNEL      1           /* 1-13 */
#define AP_IP_ADDR      "192.168.4.1"

/* ===== Network Settings ===== */
/* DHCP pool: AP_IP + 1 to AP_IP + MAX_CLIENTS */
#define AP_MAX_CLIENTS  3

/* ===== TCP Tuning (lwIP) ===== */
/*
 * For memory-constrained MCUs (< 512KB SRAM), keep these modest.
 * For ESP32 (520KB SRAM), you can increase them.
 *
 * TCP_WND     = N * 1460 bytes (receive window per connection)
 * TCP_SND_BUF = M * 1460 bytes (send buffer per connection)
 *
 * Minimum viable for Minecraft: TCP_WND >= 4, TCP_SND_BUF >= 4
 * Recommended: TCP_WND >= 8, TCP_SND_BUF >= 6
 */
#define GAMELINK_TCP_WND_SEGMENTS      8
#define GAMELINK_TCP_SND_BUF_SEGMENTS  6

/*
 * PBUF_POOL_SIZE: number of pre-allocated packet buffers.
 * Set to 0 to use dynamic allocation (saves SRAM when idle).
 * Set to 12-24 for better performance under load.
 */
#define GAMELINK_PBUF_POOL_SIZE        0

#endif /* GAMELINK_CONFIG_H */
