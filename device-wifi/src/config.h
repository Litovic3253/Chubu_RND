#pragma once

// Пины экрана, сенсора и пищалки, поворот и тип экрана задаются с ПК (release/flash.bat)
// и хранятся в памяти платы — см. settings.h. Здесь только то, что одинаково для всех плат.

#define PIN_BUTTON 9          // BOOT на ESP32-C3 SuperMini, активный уровень LOW

// До первой настройки: экран на штатных ножках, сенсор и пищалка отключены,
// чтобы не подавать сигнал на ножку, к которой подключено неизвестно что.
#define DEFAULT_SDA 20
#define DEFAULT_SCL 21
#define OLED_ADDR 0x3C
#define TFT_SPI_HZ 40000000   // частота SPI цветных экранов

#define TELEMETRY_TIMEOUT_MS 2000
#define SHIFT_BEEP_HZ 3000
#define SHIFT_BEEP_MS 80
#define SHIFT_FLASH_HALF_PERIOD_MS 62
#define TOAST_MS 1200
#define FRAME_MS 33
