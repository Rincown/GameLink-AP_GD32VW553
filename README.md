# GameLink AP — WiFi Game Bridge / 游戏桥

基于 GD32VW553 MCU 的无线局域网联机器。创建 WiFi 热点，通过 MAC 层桥接实现多设备间 TCP 直连，无需路由器、无需互联网，适用于 Minecraft 等局域网多人游戏。

## 原理

```
[设备A] ←——WiFi——→ [GD32VW553 SoftAP] ←——WiFi——→ [设备B]
         (192.168.4.2)                    (192.168.4.3)
```

核心思想：WiFi AP 默认隔离各客户端的单播帧。关闭隔离后，客户端之间的以太网帧在 MAC 层直接转发，等价于一个**无线交换机**。MCU CPU 不参与数据转发，零延迟、零开销。

```
A 发送 TCP 包给 B:
  A → [IP包] → [以太网帧 dst=B的MAC] → WiFi → AP MAC层
  AP 查转发表 → B的MAC → WiFi → B 收到
  全程 MCU CPU 不参与，硬件自动完成
```

关键代码只有一行：
```c
// 关闭客户端隔离，启用 MAC 层桥接
macif_vif_ap_isolation_set(vif_idx, false);
```

## 硬件

- **MCU**: GD32VW553（RISC-V, 4MB Flash, 320KB SRAM）
- **开发板**: 任意 GD32VW553 开发板，带天线即可

## 构建

### 前置条件

- GD32VW553 SDK：`GD32VW55x_RELEASE_V1.0.3g`
- riscv-nuclei-elf-gcc 工具链
- CMake >= 3.15

### 步骤

1. 将 `MSDK/` 目录下的文件覆盖到 SDK：
   ```
   GameLink-AP/MSDK/lan_relay_app/  →  SDK/MSDK/lan_relay_app/
   GameLink-AP/MSDK/lwip/           →  SDK/MSDK/lwip/（覆盖同名文件）
   ```

2. 进入 `SDK/MSDK` 目录，运行 CMake：
   ```bash
   cd SDK/cmake_build
   cmake -DAPP=lan_relay_app ..
   make -j
   ```

3. 生成固件位于 `SDK/scripts/images/image-ota.bin`

### 烧录

```bash
python dma_send.py --mcu GD32VW553 --upgrade --file image-ota.bin --port COM3
```

设备需进入升级模式（BOOT + 复位）。

## 使用

1. 上电后自动启动 WiFi 热点
2. 设备连接热点 `GameLink-AP`，密码 `12345678`
3. 浏览器访问 `192.168.4.1` 查看状态页
4. 在游戏中使用 Direct Connect 输入对方 IP 和端口即可联机

### CLI 命令

串口115200波特率：

| 命令 | 说明 |
|------|------|
| `help` | 显示帮助 |
| `version` | 显示版本 |
| `status` | 显示已连接设备 |
| `ap` | 重启 AP |
| `reset` | 重启设备 |
| `upgrade` | 进入升级模式 |

## 配置

在 `main.c` 顶部可修改：

```c
#define AP_SSID      "GD32VW553-LAN"
#define AP_PASSWORD  "12345678"
#define AP_CHANNEL   1
```

DHCP 池范围在 `wifi_dhcp_config()` 中配置（默认 .2 ~ .5，支持3个客户端）。

## 项目结构

```
GameLink-AP/
├── README.md
├── MSDK/                              ← GD32VW553 平台代码
│   ├── lan_relay_app/
│   │   ├── CMakeLists.txt             ← 构建配置
│   │   ├── main.c                     ← 主程序（AP+DHCP+DNS+CLI）
│   │   └── httpd_post_stub.c          ← httpd POST stub
│   └── lwip/lwip-2.2.0/port/
│       ├── httpd_resource.c           ← lwIP fsdata 网页资源
│       ├── lwipopts.h                 ← lwIP 配置（TCP 缓冲区调优）
│       └── dnsd.c                     ← DNS 捕获服务器
├── portable/                          ← 可移植代码（ESP32/STM32等）
│   ├── src/
│   │   ├── platform_hal.h             ← 平台抽象层接口（需实现）
│   │   ├── gamelink_app.c             ← 主应用逻辑（直接复用）
│   │   ├── gamelink_app.h             ← 公共 API
│   │   ├── gamelink_config.h          ← 配置文件
│   │   ├── dnsd.c / dnsd.h            ← DNS 服务器（基于 lwIP）
│   └── web/
│       └── portal.html                ← 状态页 HTML 源码
└── docs/
    ├── ARCHITECTURE.md                ← 架构原理详解
    └── PORTING.md                     ← 移植指南（含 ESP32 示例）
```

## 移植到其他平台

GameLink 的核心逻辑与平台无关。移植到 ESP32、STM32 等 MCU 只需实现 `platform_hal.h` 中的 9 个函数：

```c
int  hal_wifi_ap_start(ssid, password, channel);    // 启动 SoftAP
void hal_wifi_ap_disable_isolation();                // 关闭客户端隔离
int  hal_dhcp_get_client_count();                    // 获取客户端数
int  hal_dhcp_get_client(idx, ip, mac, hostname);    // 获取客户端信息
uint32_t hal_get_tick_ms();                          // 系统时钟
void hal_sleep_ms(ms);                               // 延时
void hal_reset();                                    // 复位
void hal_console_puts(str);                          // 串口输出
```

详见 [docs/PORTING.md](docs/PORTING.md)，内含完整的 ESP32 (ESP-IDF) 移植代码。

## 限制

- 最多支持 **3 个无线客户端**（CFG_STA_NUM=3）
- 无互联网接入，纯局域网
- 不支持跨网段路由（仅二层桥接）

## 许可

MIT License
