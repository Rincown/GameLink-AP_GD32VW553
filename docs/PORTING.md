# GameLink AP — 移植指南

## 移植概览

GameLink AP 的设计将**平台相关代码**和**应用逻辑**完全分离。移植到新平台只需实现 `platform_hal.h` 中的 6 个函数。

```
需要移植的               不需要移植的
─────────────           ─────────────
platform_hal.h          gamelink_app.c    ← 主逻辑
platform_hal.c          gamelink_config.h ← 配置
WiFi AP 配置            dnsd.c            ← DNS服务器
lwIP 配置               httpd_resource.c  ← 网页
                        portal.html       ← HTML源码
```

## 移植清单

### Step 1: 实现 platform_hal.h

| 函数 | 说明 | 难度 |
|------|------|------|
| `hal_wifi_ap_start()` | 创建 SoftAP | ★☆☆ |
| `hal_wifi_ap_stop()` | 关闭 SoftAP | ★☆☆ |
| `hal_wifi_ap_disable_isolation()` | 关闭客户端隔离 | ★★☆ |
| `hal_dhcp_get_client_count()` | 获取 DHCP 客户端数 | ★☆☆ |
| `hal_dhcp_get_client()` | 获取客户端 IP/MAC/主机名 | ★☆☆ |
| `hal_get_tick_ms()` | 系统毫秒时钟 | ★☆☆ |
| `hal_sleep_ms()` | 毫秒延时 | ★☆☆ |
| `hal_reset()` | 软件复位 | ★☆☆ |
| `hal_console_puts()` | 串口输出 | ★☆☆ |

### Step 2: 集成 lwIP

GameLink 的 DNS 服务器和 HTTP 服务器基于 lwIP。确保你的平台有 lwIP 支持：
- ESP32: 自带 lwIP（ESP-IDF 默认启用）
- STM32: CubeMX 生成 lwIP 配置
- 其他: 需要自行移植 lwIP

### Step 3: 配置 lwIP

在你的 lwipopts.h 中添加：

```c
/* GameLink TCP tuning */
#define TCP_WND             (8 * TCP_MSS)     /* 接收窗口 ~11.7KB */
#define TCP_SND_BUF         (6 * TCP_MSS)     /* 发送缓冲 ~8.8KB */
#define TCP_SND_QUEUELEN    ((4 * TCP_SND_BUF) / TCP_SND_BUF)
#define PBUF_POOL_SIZE      0                 /* 动态分配，省SRAM */

/* 启用 httpd */
#define LWIP_HTTPD              1
#define LWIP_HTTPD_SUPPORT_POST 1
#define HTTPD_FSDATA_FILE       "httpd_resource.c"
```

### Step 4: 集成 DNS 服务器

将 `portable/src/dnsd.c` 添加到你的构建系统。它依赖 lwIP 的 UDP API。

### Step 5: 集成网页资源

将 `portable/web/portal.html` 转换为 lwIP fsdata 格式，或参考 `MSDK/lwip/lwip-2.2.0/port/httpd_resource.c` 的格式编写。

lwIP fsdata 格式：
```
[filename\0] [HTTP header] [HTML body]
```
文件结构体中 `name` 指针指向 `\0` 之后（跳过文件名），`data` 指向 HTTP header 起始位置。

### Step 6: 配置 gamelink_config.h

```c
#define AP_SSID         "GameLink-AP"
#define AP_PASSWORD     "12345678"
#define AP_CHANNEL      1
#define AP_MAX_CLIENTS  3
```

---

## ESP32 移植示例

ESP32 (ESP-IDF) 是最简单的移植目标，因为它自带 WiFi AP、DHCP、lwIP。

### platform_hal_esp32.c

```c
#include "platform_hal.h"
#include "esp_wifi.h"
#include "esp_netif.h"
#include "esp_log.h"
#include "esp_system.h"
#include "dhcpserver/dhcpserver_options.h"
#include "lwip/inet.h"
#include <string.h>
#include <stdio.h>

static const char *TAG = "GameLink";

/* ===== WiFi AP ===== */

int hal_wifi_ap_start(const char *ssid, const char *password, uint8_t channel)
{
    /* 初始化网络接口 */
    esp_netif_create_default_wifi_ap();

    wifi_init_config_t cfg = WIFI_INIT_CONFIG_DEFAULT();
    esp_wifi_init(&cfg);

    wifi_config_t wifi_config = {
        .ap = {
            .max_connection = 4,
            .authmode = WIFI_AUTH_WPA2_PSK,
            .channel = channel,
        },
    };
    strncpy((char *)wifi_config.ap.ssid, ssid, sizeof(wifi_config.ap.ssid) - 1);
    wifi_config.ap.ssid_len = strlen(ssid);
    strncpy((char *)wifi_config.ap.password, password, sizeof(wifi_config.ap.password) - 1);

    esp_wifi_set_mode(WIFI_MODE_AP);
    esp_wifi_set_config(WIFI_IF_AP, &wifi_config);
    esp_wifi_start();

    ESP_LOGI(TAG, "AP started: %s", ssid);
    return 0;
}

void hal_wifi_ap_stop(void)
{
    esp_wifi_stop();
}

void hal_wifi_ap_disable_isolation(void)
{
    /*
     * ESP32 的 WiFi AP 默认不隔离客户端（与 GD32VW553 不同）。
     * 如果需要显式关闭，可以调用 esp_wifi 配置 API。
     * 通常不需要做任何事。
     */
    ESP_LOGI(TAG, "AP isolation: disabled (default on ESP32)");
}

/* ===== DHCP ===== */

int hal_dhcp_get_client_count(void)
{
    /* ESP-IDF 提供 wifi_ap_get_sta_list() */
    wifi_sta_list_t sta_list;
    if (esp_wifi_ap_get_sta_list(&sta_list) == ESP_OK) {
        return sta_list.num;
    }
    return 0;
}

int hal_dhcp_get_client(int index, char *ip_out, char *mac_out, char *hostname_out)
{
    wifi_sta_list_t sta_list;
    if (esp_wifi_ap_get_sta_list(&sta_list) != ESP_OK) return -1;
    if (index < 0 || index >= sta_list.num) return -1;

    /* MAC */
    uint8_t *mac = sta_list.sta[index].mac;
    snprintf(mac_out, 18, "%02x:%02x:%02x:%02x:%02x:%02x",
             mac[0], mac[1], mac[2], mac[3], mac[4], mac[5]);

    /* IP — 需要从 ARP 表或 DHCP 租约查找 */
    /* ESP-IDF 的 dhcps API 可以查询租约表 */
    ip_out[0] = '\0';
    hostname_out[0] = '\0';

    /* 简化：通过 ARP 表查找 */
    extern struct netif *netif_list;  /* lwIP 内部 */
    /* 实际实现需要遍历 ARP 缓存匹配 MAC */
    snprintf(ip_out, 16, "192.168.4.%d", index + 2);

    return 0;
}

/* ===== System ===== */

uint32_t hal_get_tick_ms(void)
{
    return xTaskGetTickCount() * portTICK_PERIOD_MS;
}

void hal_sleep_ms(uint32_t ms)
{
    vTaskDelay(ms / portTICK_PERIOD_MS);
}

void hal_reset(void)
{
    esp_restart();
}

void hal_console_puts(const char *s)
{
    /* ESP-IDF 的 ESP_LOGI 输出到 UART0 */
    printf("%s", s);
}
```

### ESP32 CMakeLists.txt 片段

```cmake
idf_component_register(
    SRCS
        "main.c"
        "platform_hal_esp32.c"
        "gamelink_app.c"
        "dnsd.c"
    INCLUDE_DIRS
        "."
        "../portable/src"
)

# lwIP 配置
target_compile_definitions(${COMPONENT_LIB} PUBLIC
    LWIP_HTTPD=1
    LWIP_HTTPD_SUPPORT_POST=1
    TCP_WND=11680
    TCP_SND_BUF=8760
    PBUF_POOL_SIZE=0
)
```

### ESP32 main.c

```c
#include "gamelink_app.h"
#include "nvs_flash.h"
#include "esp_netif.h"
#include "esp_event.h"

void app_main(void)
{
    nvs_flash_init();
    esp_netif_init();
    esp_event_loop_create_default();

    /* GameLink 启动（阻塞） */
    gamelink_start();
}
```

---

## STM32 + lwIP 移植要点

STM32 使用 CubeMX 生成 lwIP 代码，移植时需要：

1. **在 CubeMX 中启用 lwIP httpd**
2. **在 lwipopts.h 中添加 TCP 调优参数**
3. **实现 platform_hal.c**，调用 STM32 HAL 库和 lwIP API
4. **WiFi 模块**：STM32 本身没有 WiFi，需要外接 ESP8266/ESP32 AT 固件模块，或使用 STM32WB/WL 系列

## 通用 lwIP 配置建议

| 参数 | 小内存 (≤256KB SRAM) | 中等 (256-512KB) | 大内存 (≥1MB) |
|------|---------------------|------------------|---------------|
| TCP_WND | 4 * TCP_MSS | 8 * TCP_MSS | 16 * TCP_MSS |
| TCP_SND_BUF | 4 * TCP_MSS | 6 * TCP_MSS | 12 * TCP_MSS |
| PBUF_POOL_SIZE | 0 | 0 | 16-32 |
| MEMP_NUM_PBUF | 8 | 16 | 32 |

TCP_MSS = 1460 字节（标准以太网 MSS）。

**关键原则**：先用最小值测试通过，再逐步增大。过大的 TCP 缓冲区会挤占 WiFi 驱动的内存，导致 AP 不稳定或客户端掉线。
