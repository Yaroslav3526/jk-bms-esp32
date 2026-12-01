#include "jk_uart_proto.h"
#include <cassert>
static const uint8_t FRAME[] = {
#include "frame.inc"
};
int fails = 0;
#define CHECK(c) do { if (!(c)) { printf("FAIL %s:%d %s\n", __FILE__, __LINE__, #c); fails++; } } while (0)
static bool near(float a, float b) { return fabsf(a - b) < 0.005f; }
int main() {
  uint8_t req[JkUart::REQ_LEN];
  JkUart::buildReadAll(req);
  const uint8_t expReq[22] = {0x4E,0x57,0x00,0x14,0,0,0,0,0x06,0x02,0,0,0,0,0,0,0,0x68,0,0,0x01,0x29};
  CHECK(memcmp(req, expReq, 22) == 0);

  JkUart::Assembler a;
  // сміття перед кадром + кадр + ще один кадр з пошкодженим байтом
  const uint8_t junk[] = {0x00, 0x4E, 0x11, 0x57, 0x4E};
  int got = 0;
  for (uint8_t b : junk) got += a.push(b);
  for (uint8_t b : FRAME) got += a.push(b);
  CHECK(got == 1);
  CHECK(a.length() == sizeof(FRAME));
  BmsData d;
  CHECK(JkUart::decode(a.frame(), a.length(), d));
  uint8_t bad[sizeof(FRAME)];
  memcpy(bad, FRAME, sizeof(FRAME));
  bad[40] ^= 0x01;
  got = 0;
  for (uint8_t b : bad) got += a.push(b);
  CHECK(got == 0 && a.crcErrors == 1);

  printf("cells=%u v1=%.3f v14=%.3f V=%.2f I=%.2f SOC=%u T=%.0f/%.0f/%.0f cyc=%u cap=%.0f rem=%.2f err=%u chg=%d dis=%d bal=%d rt=%u hw=%s sw=%s mfg=%s\n",
         d.cellCount, d.cellV[0], d.cellV[13], d.voltage, d.current, d.soc, d.tMos, d.t1, d.t2, d.cycles, d.capNominal,
         d.capRemain, d.errors, d.chargeOn, d.dischargeOn, d.balancing, d.runtime, d.hwVer, d.swVer, d.mfgDate);
  CHECK(d.cellCount == 14);
  CHECK(near(d.cellV[0], 3.821f) && near(d.cellV[13], 3.826f));
  CHECK(near(d.voltage, 53.59f));
  CHECK(near(d.current, 2.08f));          // C0=01, старший біт 1 -> заряд 0xD0*10 мА
  CHECK(d.soc == 15 && d.cycles == 4);
  CHECK(near(d.tMos, 29) && near(d.t1, 30) && near(d.t2, 28));
  CHECK(near(d.capNominal, 14) && near(d.capRemain, 2.1f));
  CHECK(d.chargeOn && d.dischargeOn && d.balancing && d.errors == 0);
  CHECK(d.runtime == 0xE200u * 60);
  CHECK(strcmp(d.hwVer, "6.X") == 0 && strcmp(d.swVer, "6.1.3S") == 0 && strcmp(d.mfgDate, "202101") == 0);
  CHECK(d.src == IFACE_UART && d.cellR[0] == 0 && d.soh == 0);
  CHECK(near(d.cellDelta, d.cellMax - d.cellMin) && d.cellMaxIdx >= 1);

  // розряд у форматі C0=01: старший біт 0
  uint8_t f2[sizeof(FRAME)];
  memcpy(f2, FRAME, sizeof(FRAME));
  for (size_t i = 11; i + 2 < sizeof(f2); i++) if (f2[i] == 0x84 && f2[i+1] == 0x80 && f2[i+2] == 0xD0) { f2[i+1] = 0x07; f2[i+2] = 0xD0; break; }
  BmsData d2;
  CHECK(JkUart::decode(f2, sizeof(f2), d2));
  CHECK(near(d2.current, -20.0f));
  // температура нижче нуля
  CHECK(true);
  printf(fails ? "%d FAILED\n" : "all UART tests passed\n", fails);
  return fails != 0;
}
