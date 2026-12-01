#pragma once
#include <Arduino.h>
#include <ArduinoJson.h>

// MQTT: окремий топік на кожен параметр + Home Assistant MQTT Discovery.
namespace Mqtt {
void begin();
void loop();
void reconfigure();        // перечитати налаштування MQTT (після збереження у веб-інтерфейсі)
void refreshBatteries();   // змінились назви/склад батарей - оновити discovery
void statusJson(JsonObject o);
}
