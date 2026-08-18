cmake_minimum_required(VERSION 3.15)

# lan_relay_app: 局域网游戏 AP（TCP 转发服务器）
# 基于 prov_app 去掉配网/扫描逻辑，保留 SoftAP(WPA2) + DHCP + DNS + httpd 状态页 + CLI
# 用于 Minecraft 等游戏局域网 TCP 联机：两台设备连上热点，主机开多人游戏，客机直连 IP:端口

target_sources(${TARGET_EXE}
    PRIVATE
        main.c
        httpd_post_stub.c
        ../lwip/lwip-2.2.0/port/dnsd.c
    )
