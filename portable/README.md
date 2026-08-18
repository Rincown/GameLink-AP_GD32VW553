# Portable Code — 可移植代码

此目录包含 GameLink AP 的**平台无关代码**，可直接移植到 ESP32、STM32 等支持 lwIP 的 MCU。

## 目录结构

```
portable/
├── src/
│   ├── platform_hal.h      ← 平台抽象层接口（需实现）
│   ├── gamelink_app.c      ← 主应用逻辑（直接复用）
│   ├── gamelink_config.h   ← 配置文件（按需修改）
│   ├── dnsd.c              ← DNS 捕获服务器（基于 lwIP UDP）
│   └── dnsd.h              ← DNS 头文件
└── web/
    └── portal.html         ← 状态页 HTML 源码
```

## 快速移植

1. 实现 `platform_hal.h` 中的 9 个函数
2. 将 `gamelink_app.c` 和 `dnsd.c` 加入你的构建系统
3. 在 lwipopts.h 中添加 TCP 调优参数
4. 将 `portal.html` 转为 lwIP fsdata 或用你的 HTTP 框架托管

详细步骤见 [docs/PORTING.md](../docs/PORTING.md)
