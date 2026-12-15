/*
 * 07_BatteryTest — HS6620C GP-ADC battery readout (RE'd from stock 0x7624)
 *
 * Shows on LCD + Serial:
 *   raw = (ADC+0x58 & 0x3FF) + ((ADC+0x58 & 0x3FF000)>>12), nominal ~585..1026
 *   mv  = uncalibrated linear fit 3000..4200 mV — verify with a meter!
 *   pct = stock 16-step mapping.  a0 = analogRead(A0).
 *   chg = charger: UNPLUG / CHARGING / FULL (GPIO10 + ROM status).
 *         Same values ride in the BLE scan response (company 0xFFFF) so the
 *         host can iterate via `ble_ota_upload.py --list` hands-free.
 *
 * Calibrate: measure VBAT with a multimeter, note raw, then:
 *   hs6620_battery_calibrate(raw_empty, mv_empty, raw_full, mv_full);
 */
#include <JD9850.h>
#include <HS6620Power.h>

JD9850 tft;

static const char *chgText(HS6620ChargerStatus st) {
  switch (st) {
    case CHARGER_CHARGING: return "CHARGING";
    case CHARGER_FULL:     return "FULL";
    default:               return "UNPLUG";
  }
}

void setup() {
  Serial.begin(115200);
  Serial.println(F("=== BatteryTest: GP-ADC live ==="));
  tft.begin(24000000);
  tft.fillScreen(JD9850_BLACK);
  tft.setTextSize(1);
  tft.setTextColor(JD9850_CYAN, JD9850_BLACK);
  tft.setCursor(8, 4);
  tft.print("BATTERY");
}

void loop() {
  int raw = hs6620_battery_raw();
  int mv = hs6620_battery_mv();
  int pct = hs6620_battery_percent();
  int lv = hs6620_battery_level();
  int a0 = analogRead(A0);
  HS6620ChargerStatus chg = WatchPower.chargerStatus();
  int vbus = digitalRead(PIN_VBUS);

  Serial.print(F("raw=")); Serial.print(raw);
  Serial.print(F(" mv=")); Serial.print(mv);
  Serial.print(F(" pct=")); Serial.print(pct);
  Serial.print(F(" lv=")); Serial.print(lv);
  Serial.print(F(" a0=")); Serial.print(a0);
  Serial.print(F(" chg=")); Serial.print(chgText(chg));
  Serial.print(F(" vbus=")); Serial.print(vbus);
  Serial.print(F(" up=")); Serial.print(millis() / 1000);
  Serial.print(F(" rst=")); Serial.println(HS_PMU_RST_STAT, HEX);

  tft.setTextSize(1);
  tft.setTextColor(JD9850_WHITE, JD9850_BLACK);
  tft.setCursor(4, 24);  tft.print("raw      ");
  tft.setCursor(4, 36);  tft.print(raw);
  tft.setCursor(4, 52);  tft.print("mV(uncal)");
  tft.setCursor(4, 64);  tft.print(mv);
  tft.setCursor(4, 80);  tft.print("pct lv a0");
  tft.setCursor(4, 92);
  tft.print(pct); tft.print("% ");
  tft.print(lv); tft.print(" ");
  tft.print(a0);
  tft.setCursor(4, 108); tft.print("chg      ");
  tft.setCursor(4, 120); tft.print(chgText(chg));
  tft.setCursor(4, 136);
  tft.print("up"); tft.print(millis() / 1000); tft.print("s");
  tft.setCursor(4, 148);
  tft.print("rst");
  tft.print(HS_PMU_RST_STAT, HEX);

  delay(1000);
}
