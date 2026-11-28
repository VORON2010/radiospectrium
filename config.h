// Плата, пины и что вообще есть в железе.
// Всё, что ниже в #ifndef, можно переопределить флагами сборки (tools/install.py так и делает).
#pragma once

#define FW_NAME    "BLACK BOX"
#define FW_VERSION "4.0"

// ---------------------------------------------------------------- плата

#if defined(BB_SIM)
  #define BOARD_NAME "ESP32"
  #define BOARD_ESP32 1
#elif defined(BB_LINUX)
  #define BOARD_NAME "RPi Zero 2W"
  #define BOARD_LINUX 1
#elif defined(ARDUINO_ARCH_ESP32)
  #include <sdkconfig.h>
  #if defined(CONFIG_IDF_TARGET_ESP32S3)
    #define BOARD_NAME "ESP32-S3"
    #define BOARD_ESP32S3 1
  #elif defined(CONFIG_IDF_TARGET_ESP32)
    #define BOARD_NAME "ESP32"
    #define BOARD_ESP32 1
  #else
    #error "Из ESP32 поддерживаются ESP32 и ESP32-S3"
  #endif
#elif defined(ARDUINO_ARCH_RP2040)
  #if defined(ARDUINO_RASPBERRY_PI_PICO_W) || defined(ARDUINO_RASPBERRY_PI_PICO_2W)
    #define BOARD_NAME "Pico W"
    #define BOARD_PICOW 1
  #else
    #define BOARD_NAME "Pico"
    #define BOARD_PICO 1
  #endif
  #define BOARD_RP2040 1
#else
  #error "Неизвестная плата: ESP32, ESP32-S3, Pico, Pico W или Linux (RPi Zero 2W)"
#endif

#if defined(BOARD_ESP32) || defined(BOARD_ESP32S3)
  #define BOARD_ESPRESSIF 1
#endif

// что умеет плата
#if defined(BOARD_ESPRESSIF)
  #define HAS_WIFI    1
  #define HAS_BLE     1
  #define HAS_PROMISC 1      // приём сырых кадров 802.11
#elif defined(BOARD_PICOW)
  #define HAS_WIFI    1
  #define HAS_BLE     0      // BTstack на Pico W пока не подключён
  #define HAS_PROMISC 0
#elif defined(BOARD_LINUX)
  #define HAS_WIFI    1      // через iw
  #ifndef HAS_BLE
    #define HAS_BLE   0      // linux/README: сборка с BLE=1 и libbluetooth
  #endif
  #define HAS_PROMISC 0
#else
  #define HAS_WIFI    0
  #define HAS_BLE     0
  #define HAS_PROMISC 0
#endif

#ifndef HAS_CC1101
  #if defined(BOARD_LINUX)
    #define HAS_CC1101 0
  #else
    #define HAS_CC1101 1
  #endif
#endif

// ---------------------------------------------------------------- экран
// BB_DISPLAY: 28 = 2.8" 320x240 (ILI9341/ST7789), 18 = 1.8" 160x128 (ST7735), 0 = без экрана.
// Если сборка из Arduino IDE без флагов, берутся настройки из TFT_eSPI/User_Setup.h,
// а размер определяется на ходу по tft.width().
#ifndef BB_DISPLAY
  #define BB_DISPLAY 28
#endif

// ---------------------------------------------------------------- пины

#if defined(BOARD_ESP32)
  // VSPI общая на экран, nRF24, CC1101 и тач
  #ifndef PIN_SCK
    #define PIN_SCK   18
    #define PIN_MISO  19
    #define PIN_MOSI  23
  #endif
  #ifndef PIN_NRF_CE
    #define PIN_NRF_CE  22
    #define PIN_NRF_CSN 21
  #endif
  #ifndef PIN_CC_CS
    #define PIN_CC_CS   27
    #define PIN_CC_GDO0 26
  #endif
  #ifndef PIN_GPS_RX
    #define PIN_GPS_RX 16      // сюда TX модуля
    #define PIN_GPS_TX 17
  #endif
  #ifndef PIN_BTN_BOARD
    #define PIN_BTN_BOARD 0    // BOOT
  #endif
  #ifndef PIN_BTN_UP
    #define PIN_BTN_UP 32
    #define PIN_BTN_DOWN 33
    #define PIN_BTN_OK   25
    #define PIN_BTN_BACK 14
  #endif
  #ifndef PIN_JOY_X
    #define PIN_JOY_X  34
    #define PIN_JOY_Y  35
    #define PIN_JOY_SW 13
  #endif
  #define ADC_MAX 4095

#elif defined(BOARD_ESP32S3)
  #ifndef PIN_SCK
    #define PIN_SCK   12
    #define PIN_MISO  13
    #define PIN_MOSI  11
  #endif
  #ifndef PIN_NRF_CE
    #define PIN_NRF_CE  4
    #define PIN_NRF_CSN 5
  #endif
  #ifndef PIN_CC_CS
    #define PIN_CC_CS   6
    #define PIN_CC_GDO0 7
  #endif
  #ifndef PIN_GPS_RX
    #define PIN_GPS_RX 18
    #define PIN_GPS_TX 17
  #endif
  #ifndef PIN_BTN_BOARD
    #define PIN_BTN_BOARD 0
  #endif
  #ifndef PIN_BTN_UP
    #define PIN_BTN_UP 38
    #define PIN_BTN_DOWN 39
    #define PIN_BTN_OK   40
    #define PIN_BTN_BACK 41
  #endif
  #ifndef PIN_JOY_X
    #define PIN_JOY_X  1
    #define PIN_JOY_Y  2
    #define PIN_JOY_SW 21
  #endif
  #define ADC_MAX 4095

#elif defined(BOARD_RP2040)
  #ifndef PIN_SCK
    #define PIN_SCK   18
    #define PIN_MISO  16
    #define PIN_MOSI  19
  #endif
  #ifndef PIN_NRF_CE
    #define PIN_NRF_CE  15
    #define PIN_NRF_CSN 14
  #endif
  #ifndef PIN_CC_CS
    #define PIN_CC_CS   13
    #define PIN_CC_GDO0 12
  #endif
  #ifndef PIN_GPS_RX
    #define PIN_GPS_RX 1       // UART0
    #define PIN_GPS_TX 0
  #endif
  #ifndef PIN_BTN_BOARD
    #define PIN_BTN_BOARD -2   // BOOTSEL, читается отдельно
  #endif
  #ifndef PIN_BTN_UP
    #define PIN_BTN_UP 2
    #define PIN_BTN_DOWN 3
    #define PIN_BTN_OK   6
    #define PIN_BTN_BACK 7
  #endif
  #ifndef PIN_JOY_X
    #define PIN_JOY_X  26
    #define PIN_JOY_Y  27
    #define PIN_JOY_SW 28
  #endif
  #define ADC_MAX 1023

#elif defined(BOARD_LINUX)
  // номера BCM; nRF24 на spidev0.0, CE = GPIO25
  #ifndef PIN_NRF_CE
    #define PIN_NRF_CE  25
    #define PIN_NRF_CSN 0
  #endif
  #define PIN_CC_CS   -1
  #define PIN_CC_GDO0 -1
  #define PIN_GPS_RX  -1       // /dev/serial0
  #define PIN_GPS_TX  -1
  #ifndef PIN_BTN_BOARD
    #define PIN_BTN_BOARD -1
  #endif
  #ifndef PIN_BTN_UP
    #define PIN_BTN_UP 5
    #define PIN_BTN_DOWN 6
    #define PIN_BTN_OK   13
    #define PIN_BTN_BACK 19
  #endif
  #define PIN_JOY_X  -1        // у Zero нет АЦП
  #define PIN_JOY_Y  -1
  #define PIN_JOY_SW -1
  #define ADC_MAX 1023
#endif

#ifndef GPS_BAUD
  #define GPS_BAUD 9600
#endif
