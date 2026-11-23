# TCP/0.4.6 同步验证（2026-11-24）

- 基线SDK：ccaf6a11dacfb55756364d70bc36530980288c99。仅同步通用TCP流及固件0.4.6接线，保留既有HTTP/配网、时钟与最小IDF构建配置。
- SDK联网回归：`python -m pytest tests/test_esp32.py -q`，4 passed；Windows GNU MIPS 15.2.0与本地主机GCC。
- 实际TCP工作线程/C客户端/帧服务器：`python3 tests/test_esp32_tcp_host.py`，160项、24,000字节本地回显通过；仅POSIX任务/套接字边界，不是实体USB/无线测试。
- ESP-IDF：880a203ae603d08a94d06aa01e0d6761958e5e9e（v5.5.6），原生固件重新构建通过；`flash_firmware.py --check --all`验证6个文件与Flash地址，无刷写。
- 本次新固件 `h1_wifi.bin` SHA-256：`548986be68bf283960d20c96553fa54d82f304f6efc0aab67e47b5c916db918f`。该SDK重建文件未刷入设备；已有H1 QQ验证使用先前同0.4.6生产实现。

GitHub Actions将对该提交另行构建，不能把本地结果当成Actions已成功。
