# GameLink AP — WiFi Game Bridge / 游戏桥

基于 GD32VW553 MCU 的无线局域网联机器。创建 WiFi 热点，通过 MAC 层桥接实现多设备间 TCP 直连，无需路由器、无需互联网，适用于 Minecraft 等局域网多人游戏。

## 原理

```
[设备A] ←——WiFi——→ [GD32VW553 SoftAP] ←——WiFi——→ [设备B]
         (192.168.237.3)                    (192.168.237.2)
```

- SoftAP 创建 WPA2 加密热点（默认 SSID: `GD32VW553-LAN`）
- `macif_vif_ap_isolation_set(vif_idx, false)` 关闭客户端隔离，MAC 帧在客户端间直接转发
- 内置 DHCP 服务器分配 IP（192.168.237.2 ~ .5）
- 内置 DNS 服务器（捕获门户 + 游戏域名解析）
- lwIP httpd 提供状态页面

## 硬件

- **MCU**: GD32VW553（RISC-V, 4MB Flash, 320KB SRAM）
- **开发板**: 任意 GD32VW553 开发板，带天线即可

## 构建

### 前置条件

- GD32VW553 SDK：`GD32VW55x_RELEASE_V1.0.3g`
- riscv-nuclei-elf-gcc 工具链
- CMake >= 3.15

### 步骤

1. 将本仓库文件覆盖到 SDK 目录：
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

3. 生成的固件位于 `SDK/scripts/images/image-ota.bin`

### 烧录

```bash
python dma_send.py --mcu GD32VW553 --upgrade --file image-ota.bin --port COM3
```

设备需进入升级模式（BOOT + 复位）。

## 使用

1. 上电后自动启动 WiFi 热点
2. 设备连接热点 `GD32VW553-LAN`，密码 `12345678`
3. 浏览器访问 `192.168.237.1` 查看状态页
4. 在游戏中使用 Direct Connect 输入对方 IP 和端口即可联机

### CLI 命令

串口115200波特率，支持以下命令：

| 命令 | 说明 |
|------|------|
| `help` | 显示帮助 |
| `version` | 显示版本 |
| `status` | 显示连接状态 |
| `ap` | 显示AP信息 |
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

## 限制

- 最多支持 **3 个无线客户端**（CFG_STA_NUM=3）
- 无互联网接入，纯局域网
- 不支持组播转发（仅 MAC 层单播桥接）

## 许可

MIT License
