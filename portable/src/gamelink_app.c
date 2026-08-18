/**
 * @file gamelink_app.c
 * @brief GameLink AP - Main Application Logic (Platform Independent)
 *
 * This file contains the core application flow. It calls platform HAL
 * functions for hardware-specific operations. Port this file as-is;
 * only implement platform_hal.h for your target MCU.
 *
 * Startup sequence:
 *   1. Start WiFi SoftAP (WPA2)
 *   2. Wait for network interface ready
 *   3. Start DNS server (captive portal)
 *   4. Start HTTP server (status page)
 *   5. Start CLI task (optional, for debugging)
 */

#include "platform_hal.h"
#include "gamelink_config.h"

/* ===== External references (from lwIP / DNS) ===== */
extern void dns_server_start(void);   /* from dnsd.c */
extern void httpd_init(void);         /* from lwIP httpd */

/* ===== Forward declarations ===== */
static void cli_process(const char *line);
static void cli_print_status(void);

/* ===== CLI (simple line-based, polling) ===== */
#define CLI_BUF_SIZE  64

static char     cli_buf[CLI_BUF_SIZE];
static uint16_t cli_idx = 0;

/**
 * Call this from your UART RX interrupt or polling loop.
 * Feeds characters into the CLI line buffer.
 */
void gamelink_cli_feed(char c)
{
    if (c == '\r' || c == '\n') {
        if (cli_idx > 0) {
            cli_buf[cli_idx] = '\0';
            cli_process(cli_buf);
            cli_idx = 0;
        }
        hal_console_puts("\r\n> ");
    } else if (c == '\b' || c == 0x7F) {
        if (cli_idx > 0) cli_idx--;
    } else if (cli_idx < CLI_BUF_SIZE - 1) {
        cli_buf[cli_idx++] = c;
    }
}

static void cli_process(const char *line)
{
    if (strcmp(line, "help") == 0) {
        hal_console_puts(
            "\r\nCommands:\r\n"
            "  help     - show this help\r\n"
            "  status   - show connected clients\r\n"
            "  reset    - reboot device\r\n"
        );
    } else if (strcmp(line, "status") == 0) {
        cli_print_status();
    } else if (strcmp(line, "reset") == 0) {
        hal_console_puts("Rebooting...\r\n");
        hal_sleep_ms(100);
        hal_reset();
    } else {
        hal_console_puts("Unknown command. Type 'help'.\r\n");
    }
}

static void cli_print_status(void)
{
    char ip[16], mac[18], hostname[64];
    int count = hal_dhcp_get_client_count();

    hal_console_puts("\r\n--- Connected Clients ---\r\n");
    hal_console_puts("  IP              MAC                Hostname\r\n");

    for (int i = 0; i < count; i++) {
        if (hal_dhcp_get_client(i, ip, mac, hostname) == 0) {
            char line[100];
            snprintf(line, sizeof(line), "  %-15s %-17s %s\r\n", ip, mac, hostname);
            hal_console_puts(line);
        }
    }

    char summary[32];
    snprintf(summary, sizeof(summary), "Total: %d client(s)\r\n", count);
    hal_console_puts(summary);
}

/* ===== Main Application Entry ===== */

/**
 * Initialize and start the GameLink AP.
 * Call this once after your RTOS scheduler has started (if any).
 *
 * Execution flow:
 *   1. hal_wifi_ap_start() — creates WPA2 hotspot
 *   2. hal_wifi_ap_disable_isolation() — enable MAC bridging between clients
 *   3. dns_server_start() — captive portal DNS (resolves all domains to AP IP)
 *   4. httpd_init() — lwIP httpd serves status page
 *   5. CLI loop (blocking) — for debugging via UART
 *
 * If your platform uses an RTOS, run this in a dedicated task.
 * The CLI loop at the end blocks forever; remove it if you don't need CLI.
 */
void gamelink_start(void)
{
    /* Step 1: Start WiFi AP */
    hal_console_puts("[GameLink] Starting WiFi AP...\r\n");
    int rc = hal_wifi_ap_start(AP_SSID, AP_PASSWORD, AP_CHANNEL);
    if (rc != 0) {
        hal_console_puts("[GameLink] AP start FAILED!\r\n");
        return;
    }
    hal_console_puts("[GameLink] AP started OK\r\n");

    /* Step 2: Disable client isolation */
    hal_wifi_ap_disable_isolation();

    /* Step 3: Wait for network interface ready */
    hal_sleep_ms(500);

    /* Step 4: Start DNS server (captive portal) */
    hal_console_puts("[GameLink] Starting DNS server...\r\n");
    dns_server_start();
    hal_console_puts("[GameLink] DNS started\r\n");

    /* Step 5: Start HTTP server */
    hal_console_puts("[GameLink] Starting HTTP server...\r\n");
    httpd_init();
    hal_console_puts("[GameLink] HTTP started\r\n");

    /* Step 6: Ready */
    hal_console_puts("\r\n==== GameLink AP Ready ====\r\n");
    hal_console_puts("SSID: " AP_SSID "\r\n");
    hal_console_puts("Password: " AP_PASSWORD "\r\n");
    hal_console_puts("AP IP: " AP_IP_ADDR "\r\n");
    hal_console_puts("Type 'help' for commands\r\n> ");

    /* Step 7: CLI loop (blocking) */
    for (;;) {
        hal_sleep_ms(10);
        /* In a real implementation, poll UART RX here or rely on interrupt
           calling gamelink_cli_feed() */
    }
}
