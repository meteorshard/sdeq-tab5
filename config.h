#pragma once

// ── I2C 配置 ──────────────────────────────────────────────
#define I2C_SDA      53
#define I2C_SCL      54
#define I2C_FREQ     400000
#define I2C_ADDR     0x6D

// 传感器量程 (Pa)
#define P_MIN        0
#define P_MAX        40000

// ── 图表布局（逻辑横屏 1280×720）─────────────────────────
#define SCREEN_W     1280
#define SCREEN_H     720
#define STATUS_H     120

#define CHART_X      100
#define CHART_Y      592
#define CHART_W      1160
#define CHART_H      444
#define CHART_VISIBLE_POINTS 200
#define CHART_MIN_VISIBLE_POINTS 40
#define CHART_MAX_VISIBLE_POINTS (CHART_W + 1)  // 两端都可取值，每个样本独占一个横坐标
#define MAX_POINTS   10000  // 约 5 分钟历史（按 32ms/点估算）

// 按归零后的相对压力触发。回落超过回差后才允许下一次触发。
#define COIN_HPA               70
#define MUSHROOM_HPA          100
#define REWARD_HYSTERESIS_HPA   2

#define LONG_PRESS_MS 500
#define LONG_PRESS_MOVE_PX 14
#define PINCH_DISTANCE_DEADZONE_PX 6
#define PINCH_TOUCH_LOST_GRACE_MS 80

// ── 颜色 ───────────────────────────────────────────────────
#define COLOR_BG      0x0B0E11U
#define COLOR_PANEL   0x11161CU
#define COLOR_GRID    0x232E38U
#define COLOR_ZERO    0x516370U
#define COLOR_TEXT    0xF1F5F9U
#define COLOR_MUTED   0xA8BAC6U
#define COLOR_LINE    0x22D3EEU
#define COLOR_PAUSED  0xFFB13BU
#define COLOR_ERROR   0xFF887CU
#define COLOR_PRESSED 0x8AEBFFU

// ── 时序 ───────────────────────────────────────────────────
#define SENSOR_CONV_MS    32
#define SENSOR_TIMEOUT_MS 500
#define SENSOR_RETRY_MS   250
#define CALIB_DURATION_MS 3000
#define CALIB_MIN_SAMPLES ((CALIB_DURATION_MS / SENSOR_CONV_MS + 1) / 2)  // 至少一半的预期样本
#define RUNNING_FRAME_MS  16
#define DRAG_FRAME_MS     33  // 暂停后平移、长按取值
#define PINCH_FRAME_MS    33  // 双指缩放，输入仍按主循环处理
#define CALIB_FRAME_MS    100 // 归零倒计时精确到 0.1 秒
