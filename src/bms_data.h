#pragma once
#include <Arduino.h>
#include "config.h"

enum : uint8_t { PROTO_AUTO = 0, PROTO_JK02_24S = 1, PROTO_JK02_32S = 2 };
enum : uint8_t { IFACE_BLE = 0, IFACE_UART = 1 };  // звідки беруться дані батареї

// Знімок стану BMS. Заповнюється BLE-задачею, читається через Jk::snapshot().
struct BmsData {
  bool hasData = false;   // отримано хоча б один кадр з даними комірок
  bool online = false;    // дані свіжі (виставляє snapshot)
  uint32_t ageMs = 0;
  uint32_t lastUpdate = 0;
  uint8_t proto = PROTO_AUTO;
  uint8_t src = IFACE_BLE;  // через UART немає: опорів дротів, струму балансування, SOH, підігріву, передзаряду

  // Комірки
  uint8_t cellCount = 0;
  float cellV[BMS_MAX_CELLS] = {0};
  float cellR[BMS_MAX_CELLS] = {0};   // опір балансувального дроту, Ом
  float cellAvg = 0, cellDelta = 0, cellMax = 0, cellMin = 0;
  uint8_t cellMaxIdx = 0, cellMinIdx = 0;  // нумерація з 1

  // Батарея
  float voltage = 0, current = 0, power = 0;  // струм: + заряд, - розряд
  float tMos = 0, t1 = 0, t2 = 0;
  float balanceCurrent = 0;
  uint8_t balanceAction = 0;
  uint8_t soc = 0, soh = 0;
  float capRemain = 0, capNominal = 0, cycleCapacity = 0;
  uint32_t cycles = 0, runtime = 0;
  uint32_t errors = 0;      // BLE: 32-бітна маска JK02; UART: 16-бітна маска регістра 0x8B (інші біти)
  bool chargeOn = false, dischargeOn = false, balancing = false, precharge = false, heating = false;

  // Інформація про пристрій (кадр 0x03)
  bool infoValid = false;
  char model[17] = {0}, hwVer[9] = {0}, swVer[9] = {0}, serial[12] = {0}, mfgDate[9] = {0}, devName[17] = {0};
  uint32_t powerOnCount = 0;
};
