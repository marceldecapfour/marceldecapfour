#ifndef CONFIG_H
#define CONFIG_H

#define LCD_H_RES 480
#define LCD_V_RES 480

#define PIN_LCD_SCLK 0
#define PIN_LCD_D0 1
#define PIN_LCD_D1 2
#define PIN_LCD_D2 3
#define PIN_LCD_D3 4
#define PIN_LCD_CS 15

#define PIN_I2C_SDA 8
#define PIN_I2C_SCL 7
#define I2C_FREQ_HZ 400000

#define AXP2101_ADDR 0x34
#define TOUCH_CST9220_ADDR 0x5A
#define PIN_TOUCH_RST 11
#define PIN_TOUCH_INT 5

#define PIN_SD_CS 6

#define PIN_I2S_MCLK 19
#define PIN_I2S_BCLK 20
#define PIN_I2S_WS 22
#define PIN_I2S_DOUT 23
#define PIN_I2S_DIN 21

#define VOICE_PERIOD_S 30
#define VOICE_NB_CMDS 4
#define VOICE_VOLUME_PCT 80

#define WIFI_SSID "TurtleBot3"
#define WIFI_PASS "changeme"
#define ROBOT_HOST "192.168.0.10"
#define ROBOT_TCP_PORT 8888
#define WIFI_CONNECT_TIMEOUT_MS 15000
#define TCP_RECONNECT_MS 3000

#define LIDAR_CANVAS_SIZE 260
#define LIDAR_MAX_POINTS 360
#define LOG_MAX_ENTRIES 60

#endif
