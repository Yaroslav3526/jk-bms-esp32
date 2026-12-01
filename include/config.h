#pragma once
#if __has_include(<sdkconfig.h>)
#include <sdkconfig.h>  // CONFIG_IDF_TARGET_* - для якого чипа збирається прошивка
#endif

#define FW_VERSION "1.3.1"

// Плата визначається чипом, для якого йде збирання (середовище в platformio.ini):
//   ESP32-C3  - ESP32-C3 SuperMini (4 МБ flash)               [env:esp32c3]
//   ESP32-S3  - ESP32-S3 N16R8 CAM (16 МБ flash, 8 МБ PSRAM)   [env:esp32s3cam]
#if defined(CONFIG_IDF_TARGET_ESP32S3)
#define BOARD_S3 1
#define BOARD_NAME              "ESP32-S3"
#define BOARD_FILE              "esp32s3cam"   // частина назви файлів прошивки в release/
#else
#define BOARD_S3 0
#define BOARD_NAME              "ESP32-C3"
#define BOARD_FILE              "esp32c3"
#endif

// ---- Мережа ----
#define DEFAULT_HOSTNAME        "jkbms"
// Мова інтерфейсу нових пристроїв: 0 - українська, 1 - English. Пристрої, оновлені з попередніх версій
// (у NVS уже є налаштування), лишаються українськими. Змінюється на сторінці налаштувань.
#define DEFAULT_LANG            1
#define AP_SSID_PREFIX          "JK-BMS-Setup-"   // + 4 hex символи MAC, мережа без пароля
#define WIFI_CONNECT_TIMEOUT_MS 20000   // скільки чекати Wi-Fi при старті, далі вмикається точка доступу
#define WIFI_LOST_AP_DELAY_MS   120000  // втрата Wi-Fi довше цього часу -> знову вмикається точка доступу
#define WIFI_RETRY_IN_AP_MS     60000   // у режимі AP повторна спроба підключення (лише коли до AP ніхто не підключений)
#define AP_LINGER_MS            60000   // після успішного підключення AP ще живе хвилину, щоб побачити нову IP
#define WIFI_RECONNECT_MS       20000   // при втраті Wi-Fi повторна спроба кожні 20 с (до переходу в режим AP)
// Потужність передавача Wi-Fi за замовчуванням, у 0.25 дБм (34 = 8.5 дБм, 78 = 19.5 дБм). ESP32-C3 SuperMini
// на повній потужності часто не може підключитися до роутера - відома апаратна проблема плати.
#if BOARD_S3
#define WIFI_TX_DEFAULT         78
#else
#define WIFI_TX_DEFAULT         34
#endif

// ---- Апаратні піни ----
#if BOARD_S3
// ESP32-S3 N16R8 CAM: кнопка BOOT - GPIO0, світлодіод - GPIO2 (на платах без нього нічого не станеться).
// Піни камери (4-13, 15-18), PSRAM (35-37), USB (19, 20) і консолі (43, 44) не використовуються.
#define PIN_BOOT_BUTTON         0       // утримання 5 с -> скидання Wi-Fi і запуск точки доступу
#define PIN_STATUS_LED          2       // -1 щоб вимкнути
#define STATUS_LED_ACTIVE_LOW   0
#else
// ESP32-C3 SuperMini
#define PIN_BOOT_BUTTON         9       // утримання 5 с -> скидання Wi-Fi і запуск точки доступу
#define PIN_STATUS_LED          8       // -1 щоб вимкнути
#define STATUS_LED_ACTIVE_LOW   1
#endif

// ---- BMS ----
#define BMS_COUNT               2       // скільки батарей можна підключити одночасно (1-3)
#define BMS_MAX_CELLS           32
#define BMS_DATA_TIMEOUT_MS     15000   // дані старіші за це вважаються неактуальними
#define BMS_RECONNECT_MS        10000   // пауза між спробами BLE-підключення
#define BMS_AUTO_RESCAN_MS      30000   // пауза між пошуками, якщо BMS не знайдено (автопошук)

// ---- UART (порт GPS JK BMS, TTL 3.3 В, 115200) ----
#define UART_BAUD               115200
#define UART_POLL_MS            1000    // як часто запитувати дані
#define UART_TIMEOUT_MS         800     // скільки чекати відповідь на запит
#if BOARD_S3
// Два апаратні UART (UART1, UART2) - дві батареї дротом одночасно; консоль лишається на UART0 (порт COM).
// Піни, які можна вибрати в налаштуваннях: вільні на ESP32-S3 CAM (38-40 зайняті, якщо стоїть SD-карта).
#define UART_PIN_LIST           1, 14, 21, 38, 39, 40, 41, 42, 47
#define UART_DEFAULT_RX         41
#define UART_DEFAULT_TX         42
#else
// Піни без strapping (2, 8, 9), флешу (11-17) і USB (18, 19)
#define UART_PIN_LIST           0, 1, 3, 4, 5, 6, 7, 10, 20, 21
#define UART_DEFAULT_RX         20      // піни за замовчуванням (на SuperMini підписані RX/TX)
#define UART_DEFAULT_TX         21
#endif

// ---- Час ----
#define TZ_INFO                 "EET-2EEST,M3.5.0/3,M10.5.0/4"   // Київ (з переходом на літній час)
#define NTP_SERVER_1            "pool.ntp.org"
#define NTP_SERVER_2            "time.google.com"

// ---- Статистика ----
#define STATS_IDLE_W            20.0f   // поріг входу: |потужність| більше - заряд (+) / розряд (-), менше - «Спокій»
#define STATS_EXIT_W            10.0f   // поріг виходу (гістерезис): заряд / розряд закінчується, лише коли |потужність| <= 10 Вт
#define STATS_CONFIRM_S         30      // новий стан записується, якщо тримається стільки секунд
#define STATS_MAX_GAP_S         60      // довша перерва в даних не враховується в енергії й часі
#define STATS_FLUSH_MS          600000  // запис у флеш раз на 10 хвилин
// Обсяг історії (на всі батареї разом). Зміна обсягу не стирає наявні записи: при старті файл
// переписується в новий розмір (якщо записів більше, ніж влазить, лишаються найновіші).
#if BOARD_S3
// розділ статистики ~3,9 МБ: 7300 діб = 10 років для двох батарей (230 КБ), 100 000 переходів (1,6 МБ)
#define STATS_DAYS_CAP          7300
#define STATS_EVENTS_CAP        100000
#else
// розділ статистики 128 КБ: 800 діб і 1500 переходів (~50 КБ)
#define STATS_DAYS_CAP          800
#define STATS_EVENTS_CAP        1500
#endif
