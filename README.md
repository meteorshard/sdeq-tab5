# SDEQ Tab5

M5Stack Tab5（ESP32-P4）上的气压记录仪。接入 Grove 口的 I2C 压力传感器后，可归零、记录相对压力，并在暂停时查看历史曲线。

## 连接和操作

| 项目 | 配置 |
|---|---|
| 主控 | M5Stack Tab5，ESP32-P4，带 PSRAM |
| 屏幕 | 1280 × 720 横屏 |
| Grove 口 | SDA 为 GPIO53，SCL 为 GPIO54 |
| 传感器 | I2C 地址 `0x6D`，总线频率 400 kHz |
| 配置量程 | 0 到 400 hPa，图表显示减去基准后的相对压力 |

1. 保持基准压力稳定，点击屏幕开始 3 秒归零。校准成功后自动开始记录。
2. 记录中点击屏幕暂停。程序收完正在转换的最后一个样本后冻结曲线。
3. 单指左右滑动查看历史。双指缩放时，起始中点下的样本会跟随双指中点，直到窗口碰到历史边界。
4. 按住约 0.5 秒显示橙色虚线和读数，移动手指逐点查看，松开后隐藏。黄色气泡表示当前窗口最右端的样本。
5. 点击右上角 `Resume` 继续同一条记录，画面回到最新的 200 个点。

历史保存在内存中，最多 10000 点，写满后逐点覆盖最早的数据。按每点 32 ms 估算，可保留约 5 分 20 秒。暂停期间不采样，横轴表示样本顺序。暂停窗口可缩放至 40～1161 点，样本不足时显示已有数据。纵轴按可见样本自动缩放，包含零点，跨度至少为 100 hPa。

## 校准和异常恢复

| 屏幕提示 | 处理方式 |
|---|---|
| `Calibration failed` | 检查连接并保持压力稳定，点击屏幕重新校准。3 秒内需至少 47 个有效样本，校准结束时通信须正常。已取得样本后若连续 500 ms 没有有效数据，本次校准失败。 |
| `Sensor offline` | 记录中连续 500 ms 没有有效样本时冻结曲线。检查接线，程序每隔约 250 ms 重试。 |
| `Sensor back` | 已重新读到数据。点击屏幕重新归零，校准成功后清空旧历史并开始新记录。校准失败时保留旧历史。 |

采样周期、重试间隔、手势阈值和图表范围均在 [config.h](config.h) 中配置。

## 构建和烧录

项目使用 PlatformIO，环境名为 `m5stack-tab5`。配置锁定 pioarduino 平台 `55.03.38-1`、M5Unified `0.2.14` 和 M5GFX `0.2.20`。实际使用平台自带的 `m5stack-tab5-p4` 板卡定义。

```sh
python3 -m pip install platformio
pio run -e m5stack-tab5
```

构建前 [SPI 兼容脚本](scripts/fix_arduino_esp32p4_spi.py) 会检查本机 Arduino ESP32 框架。匹配到未修补的代码时，它会修改 PlatformIO 共享框架目录中的 `esp32-hal-spi.c`。

编译结果位于 `.pio/build/m5stack-tab5/`，其中 `firmware.bin` 为应用镜像，`firmware.factory.bin` 为含引导程序和分区表的合并镜像。

连接设备后可用以下命令烧录并查看串口输出。默认端口为 `/dev/cu.usbmodem1101`，如端口不同，分别用 `--upload-port` 和 `--port` 指定。

```sh
pio device list
pio run -e m5stack-tab5 -t upload
pio device monitor -e m5stack-tab5
```

## 自动化验证

先执行一次固件编译，确保项目中已安装 M5Unified。主机测试需要 Python 3 和支持 C++17 的编译器，默认使用 `c++`，也可通过环境变量 `CXX` 指定。

```sh
python3 test/run_host.py
```

支持 AddressSanitizer 和 UndefinedBehaviorSanitizer 的编译器可以运行 `python3 test/run_host.py --sanitize`。测试在临时目录生成可执行文件，运行结束后自动清理。

测试运行实际的采样、绘图、手势模块、Arduino 主循环及 M5Unified 的 `Touch_Class.cpp`。模拟时钟、I2C、触摸原始坐标和绘图接口，检查坐标往返、缓冲回绕、负压刻度、校准边界、断线恢复、最后一笔采样和按需刷新。主机测试不需要连接设备，也不能测量实际屏幕帧率或验证双核推送时序。

## 模块与刷新策略

| 文件 | 职责 |
|---|---|
| [eq_tab5.ino](eq_tab5.ino) | 初始化、输入分发、按需刷新、双画布交换及推送 |
| [sensor.cpp](sensor.cpp) | 触发 I2C 转换、读取原始压力并换算为 hPa |
| [measurement.cpp](measurement.cpp) | 校准、记录、暂停收尾、掉线检测与重试 |
| [chart_data.cpp](chart_data.cpp) | 固定容量环形缓冲，追加与按索引读取均为 O(1) |
| [chart_viewport.cpp](chart_viewport.cpp) | 可视窗口、平移与缩放边界、坐标转换、可见样本纵轴范围 |
| [gesture.cpp](gesture.cpp) | 暂停时的拖动、捏合、长按选点和继续按钮 |
| [chart_view.cpp](chart_view.cpp) | 状态、校准进度、曲线、刻度及气泡绘制 |
| [test/host](test/host) | 主机回归测试及模拟硬件，已从固件构建中排除 |

Core 1 在后台画布绘制，等待上一帧推送结束后交换画布。Core 0 负责 `pushSprite`。屏幕保持物理竖屏旋转值 0，两张 RGB565 画布以旋转值 1 横向绘制，像素缓冲合计约 3.69 MB。

记录时有新样本才更新曲线。暂停时按画面变化请求刷新，平移和长按移动按 33 ms 调度，双指缩放按 17 ms 调度。抬指时及时提交最后一次变化，静止时不重绘。实际帧率受绘制和传输耗时影响。

本次 `m5stack-tab5` 构建的 PlatformIO 报告为 RAM 约 13.7%，应用分区约 39.2%。画布在运行时分配，另计入 PSRAM。
