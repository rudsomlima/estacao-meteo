#include "settings.h"
#include <Preferences.h>
#include <type_traits>

Settings cfg;
String wifiSsid, wifiPass, serverUrl, deviceKey, stationId, claimCode;

static Preferences prefs;

/**
 * Configuração guardada campo a campo (namespace "cfg"). Antes era um bloco de bytes do tamanho da estrutura: qualquer
 * firmware que mudasse a estrutura voltava tudo ao padrão (inclusive os pinos) até o servidor reenviar.
 * Campo que não existe na flash fica com o padrão; campo novo num firmware novo idem.
 */
#define CFG_U8(X)  X(windWindowS, "wwin") X(gustWindowS, "gwin") X(samples, "samp") X(wifiTimeoutS, "wto") X(chargeIntervalMin, "chint") \
  X(benchMin, "bench") X(slowFactor, "slowf") X(sendEvery, "sendn") X(continuousWind, "cont") X(urgentGustKmh, "urg") X(envSensor, "env") \
  X(hasWind, "hwind") X(hasVane, "hvane") X(hasRain, "hrain") X(rainBoth, "rboth") \
  X(pinSda, "psda") X(pinScl, "pscl") X(pinWind, "pwind") X(pinRain, "prain") X(pinVbat, "pvbat") X(pinI2cPwr, "pipwr") X(pinVanePwr, "pvpwr") X(pinVbatEn, "pvben") X(wifiTxSave, "txs") X(httpPlain, "hplain") X(idleEvery, "idle")
#define CFG_F(X)   X(mmPerTip, "mmtip") X(kWind, "kwind") X(windOffset, "woff") X(dirOffset, "north") X(slowBelowV, "slowv") X(criticalV, "critv") X(chargeAboveV, "chgv") \
  X(tempOffset, "toff") X(humOffset, "hoff") X(presOffset, "poff")

/** A estrutura do firmware 0.4.x, para ler o bloco antigo uma vez e passar para campo a campo. */
struct SettingsV1 {
  uint16_t intervalMin; uint8_t windWindowS, gustWindowS, samples, wifiTimeoutS;
  float mmPerTip, kWind, dirOffset, slowBelowV, criticalV, chargeAboveV;
  uint8_t chargeIntervalMin, benchMin, slowFactor, sendEvery, continuousWind, urgentGustKmh, envSensor;
  uint8_t pinSda, pinScl, pinWind, pinRain, pinVbat, wifiTxSave;
  uint32_t version;
};

static void loadSettings() {
  Preferences p;
  if (p.begin("cfg", true)) {
    cfg.intervalMin = p.getUShort("int", cfg.intervalMin);
    cfg.version = p.getUInt("ver", cfg.version);
#define RD_U8(f, k) cfg.f = p.getUChar(k, cfg.f);
#define RD_F(f, k) cfg.f = p.getFloat(k, cfg.f);
    CFG_U8(RD_U8) CFG_F(RD_F)
    p.end();
  }
}

void saveSettings() {
  Preferences p;
  p.begin("cfg", false);
  p.putUShort("int", cfg.intervalMin);
  p.putUInt("ver", cfg.version);
#define WR_U8(f, k) p.putUChar(k, cfg.f);
#define WR_F(f, k) p.putFloat(k, cfg.f);
  CFG_U8(WR_U8) CFG_F(WR_F)
  p.end();
}

void loadAll() {
  prefs.begin("meteo", false);
  wifiSsid = prefs.getString("ssid", "");
  wifiPass = prefs.getString("pass", "");
  serverUrl = prefs.getString("server", "");
  deviceKey = prefs.getString("key", "");
  stationId = prefs.getString("sid", "");
  claimCode = prefs.getString("claim", "");
  if (serverUrl.isEmpty()) serverUrl = DEFAULT_SERVER_URL;
  // firmware 0.4.x: bloco de bytes; passa para campo a campo e apaga o bloco
  SettingsV1 old;
  const bool legacy = prefs.getBytesLength("cfg") == sizeof(SettingsV1) && prefs.getBytes("cfg", &old, sizeof(old)) == sizeof(old);
  if (prefs.isKey("cfg")) prefs.remove("cfg");
  prefs.end();
  if (legacy) {
    cfg.intervalMin = old.intervalMin; cfg.windWindowS = old.windWindowS; cfg.gustWindowS = old.gustWindowS; cfg.samples = old.samples;
    cfg.wifiTimeoutS = old.wifiTimeoutS; cfg.mmPerTip = old.mmPerTip; cfg.kWind = old.kWind; cfg.dirOffset = old.dirOffset;
    cfg.slowBelowV = old.slowBelowV; cfg.criticalV = old.criticalV; cfg.chargeAboveV = old.chargeAboveV;
    cfg.chargeIntervalMin = old.chargeIntervalMin; cfg.benchMin = old.benchMin; cfg.slowFactor = old.slowFactor; cfg.sendEvery = old.sendEvery;
    cfg.continuousWind = old.continuousWind; cfg.urgentGustKmh = old.urgentGustKmh; cfg.envSensor = old.envSensor;
    cfg.pinSda = old.pinSda; cfg.pinScl = old.pinScl; cfg.pinWind = old.pinWind; cfg.pinRain = old.pinRain; cfg.pinVbat = old.pinVbat;
    cfg.wifiTxSave = old.wifiTxSave; cfg.version = old.version;
    saveSettings();
  } else {
    loadSettings();
  }
  // até o 0.8 havia mais opções de sensor de ambiente (2 e 3); o que sobrou delas é o BME280. O 4 é o AHT20 + BMP280.
  if (cfg.envSensor == 2 || cfg.envSensor == 3 || cfg.envSensor > ENV_AHT20_BMP280) cfg.envSensor = ENV_BME280;
}

void saveNetwork() {
  prefs.begin("meteo", false);
  prefs.putString("ssid", wifiSsid); prefs.putString("pass", wifiPass);
  prefs.putString("server", serverUrl); prefs.putString("key", deviceKey); prefs.putString("sid", stationId); prefs.putString("claim", claimCode);
  prefs.end();
}

bool applyRemoteConfig(JsonObjectConst c) {
  const uint8_t oldMode = cfg.continuousWind;
  // limites iguais aos do servidor e do site (schema_gen.h)
  // campos inteiros são arredondados (9,9999 vira 10, não 9), como no servidor
#define APPLY(json, m, lo, hi) { const float v = constrain((float)(c[json] | (float)cfg.m), lo, hi); \
    cfg.m = std::is_integral<decltype(cfg.m)>::value ? (decltype(cfg.m))lroundf(v) : (decltype(cfg.m))v; }
  SCHEMA_FIELDS(APPLY)
#undef APPLY
  // pinos: só aceita um conjunto válido; qualquer mudança reinicia a placa para religar interrupções e I2C nos pinos novos
  const int sda = c["pin_sda"] | cfg.pinSda, scl = c["pin_scl"] | cfg.pinScl, wind = c["pin_wind"] | cfg.pinWind;
  const int rain = c["pin_rain"] | cfg.pinRain, vbat = c["pin_vbat"] | cfg.pinVbat, pwr = c["pin_i2c_pwr"] | cfg.pinI2cPwr, vane = c["pin_vane_pwr"] | cfg.pinVanePwr;
  const int vben = c["pin_vbat_en"] | cfg.pinVbatEn;
  bool pinsChanged = false;
  if (pinsValid(sda, scl, wind, rain, vbat, pwr, vane, vben)) {
    pinsChanged = sda != cfg.pinSda || scl != cfg.pinScl || wind != cfg.pinWind || rain != cfg.pinRain || vbat != cfg.pinVbat || pwr != cfg.pinI2cPwr || vane != cfg.pinVanePwr || vben != cfg.pinVbatEn;
    cfg.pinSda = sda; cfg.pinScl = scl; cfg.pinWind = wind; cfg.pinRain = rain; cfg.pinVbat = vbat; cfg.pinI2cPwr = pwr; cfg.pinVanePwr = vane; cfg.pinVbatEn = vben;
  }
  cfg.version = c["version"] | cfg.version;
  saveSettings();
  return cfg.continuousWind != oldMode || pinsChanged;
}
