/*!
    \file    main.c
    \brief   lan_relay_app - 局域网游戏 AP（TCP 转发服务器）
             SoftAP(WPA2) + DHCP + captive DNS + httpd 状态页 + UART CLI
             用于 Minecraft 等游戏局域网 TCP 联机：
             两台设备连上热点，主机开多人游戏，客机直连 IP:端口。
             无需显式 TCP 中继 — GD32VW553 SoftAP 在 MAC 层桥接客户端单播。
             Link at 0x0800A000 (image0).
*/

#include <stdint.h>
#include <string.h>
#include <stdio.h>
#include "config_gdm32.h"
#include "wifi_export.h"
#include "gd32vw55x_platform.h"
#include "gd32vw55x.h"
#include "wrapper_os.h"
#include "util.h"
#include "wlan_config.h"
#include "wifi_init.h"
#include "user_setting.h"
#include "log_uart.h"
#include "uart_config.h"
#include "version.h"
#include "_build_date.h"
#include "app_cfg.h"
#include "dbg_print.h"
#include "uart.h"
#include "lwip/apps/fs.h"
#include "macif_api.h"
#include "leases.h"
#include "dhcpd_conf.h"
#include "dnsd.h"

/* print helper */
static void dbg_puts(const char *s)
{
    while (*s) log_uart_putc_noint((uint8_t)*s++);
}

/* ---------- 自定义 httpd 文件 (/version.txt, /status.json) ---------- */
#define HTTP_BUF_MAX  1024u

static char s_http_buf[HTTP_BUF_MAX];
static volatile int32_t s_http_len = 0;

static const char s_http_hdr[] =
    "HTTP/1.0 200 OK\r\n"
    "Server: lwIP/pre-0.6 (http://www.sics.se/~adam/lwip/)\r\n"
    "Content-type: application/json\r\n\r\n";

static int http_build(const char *body)
{
    int n = (int)strlen(s_http_hdr);
    if (n >= (int)sizeof(s_http_buf)) return 0;
    memcpy(s_http_buf, s_http_hdr, (size_t)n);
    return n + snprintf(&s_http_buf[n], sizeof(s_http_buf) - (size_t)n, "%s", body);
}

/* extern declarations to avoid lwip pbuf.h / lwip_import.h header conflicts */
extern int wifi_management_ap_start(char *ssid, char *passwd, uint32_t channel, int auth_mode, uint32_t hidden);
extern int wifi_netlink_auto_conn_set(uint8_t auto_conn_enable);
extern void httpd_init(void);
extern void httpd_stop(void);
#define AUTH_MODE_WPA2  3

/* DHCP lease table (defined in dhcpd.c, not static) */
extern struct dhcpOfferedAddr leases[DHCPD_MAX_LEASES];

/* 构建 /status.json: {"clients":[{"ip":"..","mac":"..","hostname":".."}], "count":N} */
static void status_json_build(void)
{
    char buf[HTTP_BUF_MAX];
    int w = snprintf(buf, sizeof(buf), "{\"clients\":[");
    uint32_t now = sys_current_time_get();  /* ms */
    int count = 0;

    for (int i = 0; i < DHCPD_MAX_LEASES; i++) {
        struct dhcpOfferedAddr *lp = &leases[i];
        /* skip expired/empty entries */
        if (lp->yiaddr.s_addr == 0) continue;
        if (lp->expires != 0 && lp->expires < now / 1000) continue;

        /* format MAC xx:xx:xx:xx:xx:xx */
        char mac[20];
        snprintf(mac, sizeof(mac), "%02x:%02x:%02x:%02x:%02x:%02x",
                 lp->chaddr[0], lp->chaddr[1], lp->chaddr[2],
                 lp->chaddr[3], lp->chaddr[4], lp->chaddr[5]);

        const char *ip = inet_ntoa(lp->yiaddr);
        const char *hn = (lp->hostname && lp->hostname[0]) ? (const char *)lp->hostname : "";

        if (count++ > 0) w += snprintf(buf + w, sizeof(buf) - (size_t)w, ",");
        w += snprintf(buf + w, sizeof(buf) - (size_t)w,
                      "{\"ip\":\"%s\",\"mac\":\"%s\",\"hostname\":\"%s\"}", ip, mac, hn);
        if (w >= (int)sizeof(buf) - 80) break;
    }
    w += snprintf(buf + w, sizeof(buf) - (size_t)w, "],\"count\":%d}", count);
    http_build(buf);
}

int fs_open_custom(struct fs_file *file, const char *name)
{
    (void)file;
    (void)name;
    return 0;
}

void fs_close_custom(struct fs_file *file) { (void)file; }

/* SysTimer soft reset + upgrade flag (match DMA bootloader UPD_MAGIC) */
#define UPD_MAGIC_ADDR   0x2000F000UL
#define UPD_MAGIC        0x4744424CUL    /* "GDBL" */

#define CLI_STACK_SIZE   768u
#define CLI_PRIO         (16 + 1)
#define CLI_LINE_MAX     64

#define STARTUP_STACK_SIZE  1536u
#define STARTUP_PRIO        (16 + 2)

/* AP 配置 */
#define AP_SSID         "GD32VW553-LAN"
#define AP_PASSWORD     "12345678"
#define AP_CHANNEL      1

/* ---------------- CLI: interrupt-driven line receive ---------------- */
static char g_cmd_line[CLI_LINE_MAX];
static volatile uint16_t g_cmd_idx = 0;
static volatile uint8_t  g_cmd_ready = 0;

static void lan_uart_rx_irq_hdl(uint32_t uart_port)
{
    char c;
    while (1) {
        if (RESET != usart_flag_get((uint32_t)uart_port, USART_FLAG_ORERR))
            usart_flag_clear((uint32_t)uart_port, USART_FLAG_ORERR);
        if (RESET != usart_flag_get((uint32_t)uart_port, USART_FLAG_RBNE))
            c = (char)(usart_data_receive((uint32_t)uart_port) & 0xFF);
        else break;
        if (c == '\0') break;
        if (c == '\r' || c == '\n') {
            if (g_cmd_ready == 0) { g_cmd_line[g_cmd_idx] = '\0'; g_cmd_ready = 1; }
            log_uart_putc_noint((uint8_t)'\r');
            log_uart_putc_noint((uint8_t)'\n');
            g_cmd_idx = 0;
        } else if (c == 0x7F || c == '\b') { if (g_cmd_idx > 0) g_cmd_idx--; }
        else if (g_cmd_idx < (CLI_LINE_MAX - 1)) { g_cmd_line[g_cmd_idx++] = c; log_uart_putc_noint((uint8_t)c); }
    }
}

static void cli_header(void)
{
    dbg_puts("\r\n==== lan_relay_app: LAN Game AP (GD32VW553) ====\r\n");
    dbg_puts("Type 'help' for commands\r\n# ");
}

static void cli_version(void)
{
    dbg_puts("\r\nlan_relay_app v1.0.0 (GD32VW553, 0x0800A000)\r\nSDK: ");
    dbg_puts(WIFI_GIT_REVISION);
    dbg_puts("\r\nBuild: "); dbg_puts(SDK_BUILD_DATE);
    dbg_puts("\r\n");
}

static void cli_help(void)
{
    dbg_puts("\r\nCommands:\r\n  version  - show version\r\n  help     - show this help\r\n"
             "  status   - show connected clients\r\n"
             "  ap       - restart AP (" AP_SSID ")\r\n"
             "  reset    - soft reset (reboot app)\r\n"
             "  upgrade  - enter DMA bootloader update mode\r\n");
}

static void do_software_reset(void)
{
    *(volatile uint32_t *)0xD1000FF0UL = 0x80000A5FUL;
    for (;;) { }
}


static void cli_ap(void)
{
    int rc = wifi_management_ap_start(AP_SSID, AP_PASSWORD, AP_CHANNEL, AUTH_MODE_WPA2, 0);
    dbg_puts("\r\nap_start(" AP_SSID ") -> ");
    dbg_puts(rc == 0 ? "OK" : "FAIL");
    if (rc != 0) { char b[16]; snprintf(b, sizeof(b), " rc=%d\r\n", rc); dbg_puts(b); }
    else dbg_puts("\r\n");
}

static void cli_upgrade(void)
{
    dbg_puts("\r\nEntering update mode...\r\n");
    *(volatile uint32_t *)UPD_MAGIC_ADDR = UPD_MAGIC;
    do_software_reset();
}

static void cli_reset(void)
{
    dbg_puts("\r\nreset (reboot app)...\r\n");
    do_software_reset();
}

/* 打印当前 DHCP 客户端表 */
static void cli_status(void)
{
    uint32_t now = sys_current_time_get() / 1000;
    int count = 0;
    char line[80];

    dbg_puts("\r\n--- Connected Clients ---\r\n");
    dbg_puts("  IP              MAC                Hostname\r\n");
    for (int i = 0; i < DHCPD_MAX_LEASES; i++) {
        struct dhcpOfferedAddr *lp = &leases[i];
        if (lp->yiaddr.s_addr == 0) continue;
        if (lp->expires != 0 && lp->expires < now) continue;

        char mac[20];
        snprintf(mac, sizeof(mac), "%02x:%02x:%02x:%02x:%02x:%02x",
                 lp->chaddr[0], lp->chaddr[1], lp->chaddr[2],
                 lp->chaddr[3], lp->chaddr[4], lp->chaddr[5]);
        const char *hn = (lp->hostname && lp->hostname[0]) ? (const char *)lp->hostname : "-";
        snprintf(line, sizeof(line), "  %-15s %-17s %s\r\n", inet_ntoa(lp->yiaddr), mac, hn);
        dbg_puts(line);
        count++;
    }
    snprintf(line, sizeof(line), "Total: %d client(s)\r\n", count);
    dbg_puts(line);
}

static void cli_process_line(char *line)
{
    if (0 == strcmp(line, "version"))        cli_version();
    else if (0 == strcmp(line, "help"))      cli_help();
    else if (0 == strcmp(line, "status"))    cli_status();
    else if (0 == strcmp(line, "ap"))        cli_ap();
    else if (0 == strcmp(line, "reset"))     cli_reset();
    else if (0 == strcmp(line, "upgrade"))   cli_upgrade();
    else if (line[0] != '\0')               { dbg_puts("Unknown: "); dbg_puts(line); dbg_puts("\r\n"); }
}

static void cli_task(void *param)
{
    (void)param;
    cli_header();
    for (;;) {
        if (g_cmd_ready) { g_cmd_ready = 0; cli_process_line(g_cmd_line); dbg_puts("# "); }
        else sys_ms_sleep(10);
    }
}

/* ---------------- startup task (runs after scheduler starts) ---------------- */
static void lan_startup_task(void *param)
{
    (void)param;

    /* 先启动 WPA2 热点，确保网络接口就绪 */
    dbg_puts("[lan] ap_start...\r\n");
    {
        int rc = wifi_management_ap_start(AP_SSID, AP_PASSWORD, AP_CHANNEL, AUTH_MODE_WPA2, 0);
        dbg_puts("[lan] ap_start -> ");
        dbg_puts(rc == 0 ? "OK\r\n" : "FAIL\r\n");
    }

    /* 等待网络接口完全就绪 */
    sys_ms_sleep(500);

    /* 启动 captive DNS */
    dbg_puts("[lan] dns_server_start...\r\n");
    dns_server_start();
    dbg_puts("[lan] dns_server_start done\r\n");

    /* 启动 httpd */
    dbg_puts("[lan] httpd_init...\r\n");
    httpd_init();
    dbg_puts("[lan] httpd_init done\r\n");

    /* CLI */
    uart_irq_callback_register(LOG_UART, lan_uart_rx_irq_hdl);
    g_cmd_idx = 0; g_cmd_ready = 0;

    dbg_puts("[lan] cli task create...\r\n");
    sys_task_create_dynamic((const uint8_t *)"lan_cli", CLI_STACK_SIZE, CLI_PRIO, cli_task, NULL);
    dbg_puts("[lan] app init done\r\n");

    sys_task_delete(NULL);
}

/* ---------------- app init (before scheduler starts) ---------------- */
static void application_init(void)
{
    dbg_puts("\r\n[lan] util_init...\r\n"); util_init();
    dbg_puts("[lan] user_setting_init...\r\n"); user_setting_init();

#ifdef CFG_WLAN_SUPPORT
    dbg_puts("[lan] wifi_init...\r\n");
    if (wifi_init()) dbg_print(ERR, "wifi init failed\r\n");
    dbg_puts("[lan] wifi_init done\r\n");
#endif

    /* 禁用 STA 自动重连（纯 AP 模式） */
    wifi_netlink_auto_conn_set(0);

    /* 创建启动任务 — 调度器启动后才执行 AP/DNS/httpd/CLI */
    sys_task_create_dynamic((const uint8_t *)"lan_init", STARTUP_STACK_SIZE, STARTUP_PRIO, lan_startup_task, NULL);
}

int main(void)
{
    sys_os_init();
    platform_init();
    dbg_puts("[lan] platform_init done\r\n");

    dbg_print(NOTICE, "SDK Version: %s\n", WIFI_GIT_REVISION);
    dbg_print(NOTICE, "Build date: %s\n", SDK_BUILD_DATE);

    application_init();
    sys_os_start();
    for (;;) { }
}
