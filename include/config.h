#ifndef CONFIG_H
#define CONFIG_H

#define LCD_H_RES 400
#define LCD_V_RES 300

#define PIN_LCD_MOSI 12
#define PIN_LCD_SCLK 11
#define PIN_LCD_DC 5
#define PIN_LCD_CS 40
#define PIN_LCD_RST 41
#define LCD_SPI_HOST SPI2_HOST
#define LCD_SPI_PCLK_HZ (10 * 1000 * 1000)

#define PIN_I2C_SDA 13
#define PIN_I2C_SCL 14
#define I2C_FREQ_HZ 400000

#define PIN_I2S_MCLK 16
#define PIN_I2S_BCLK 9
#define PIN_I2S_WS 45
#define PIN_I2S_DOUT 8
#define PIN_I2S_DIN 10
#define PIN_SPK_AMP_EN 46

#define PIN_SD_CLK 38
#define PIN_SD_CMD 21
#define PIN_SD_D0 39
#define SD_MOUNT_POINT "/sd"

#define PIN_BAT_ADC 4
#define PIN_BTN_KEY 18
#define PIN_BTN_BOOT 0

#define VOICE_PERIOD_S 30
#define VOICE_NB_CMDS 4
#define VOICE_VOLUME_PCT 80
#define KEY_LONG_PRESS_MS 1200

#define WIFI_SSID "TurtleBot3"
#define WIFI_PASS "changeme"
#define ROBOT_HOST "192.168.0.10"
#define ROBOT_TCP_PORT 8888
#define WIFI_CONNECT_TIMEOUT_MS 15000
#define TCP_RECONNECT_MS 3000

#define LIDAR_MAX_POINTS 360
#define LOG_MAX_ENTRIES 60

#endif
