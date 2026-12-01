#pragma once

// Веб-інтерфейс і HTTP API (ESPAsyncWebServer, порт 80).
namespace Web {
void begin();
void loop();   // відкладене перезавантаження після збереження налаштувань / OTA
}
