#pragma once
// Contas puras das medidas do padrão OMM, sem Arduino: compilam no computador e têm testes (firmware/test, `pio test -e native`).
// Direção por vetores unitários, σθ de Yamartino, rajada por anel de pulsos, intensidade da chuva por minuto e acumulador de ambiente.
#include <cmath>
#include <cstdint>

constexpr double WM_RAD2DEG = 57.29577951308232;

/** Soma de vetores unitários (cos, sen) das amostras de direção. Dela saem a média, a estabilidade e o σθ. */
struct VecAcc {
  double su, sv;
  uint32_t n;
  VecAcc() : su(0), sv(0), n(0) {}
  void add(double ux, double uy) { su += ux; sv += uy; n++; }
  /** Direção média em graus [0, 360) no mesmo referencial das amostras (atan2(sv, su)). false com menos de 1 amostra. */
  bool meanDeg(double &deg) const {
    if (!n) return false;
    deg = std::atan2(sv, su) * WM_RAD2DEG;
    if (deg < 0) deg += 360.0;
    return true;
  }
  /** 0 a 1: o comprimento do vetor médio (1 = sempre a mesma direção). */
  float steady() const { return n ? (float)(std::sqrt(su * su + sv * sv) / n) : 0.0f; }
  /** σθ pelo método de Yamartino, em graus. Precisa de 2 amostras ou mais; senão, false. */
  bool sdDeg(float &sd) const {
    if (n < 2) return false;
    const double sa = sv / n, ca = su / n;
    double e2 = 1.0 - (sa * sa + ca * ca);
    if (e2 < 0) e2 = 0;
    if (e2 > 1) e2 = 1;
    const double e = std::sqrt(e2);
    sd = (float)(std::asin(e) * (1.0 + 0.1547 * e * e * e) * WM_RAD2DEG);
    return true;
  }
};

/**
 * Rajada: a maior média de voltas por segundo numa janela de `spanUs` que TERMINA num pulso. A janela tem a largura exata: conta as
 * voltas inteiras e completa o começo com a fração do intervalo anterior (sem isso, a rajada sairia maior quando o vento acelera).
 */
struct GustTracker {
  static constexpr int RING = 256;   // mais pulsos que cabem numa rajada de 10 s com o rotor no limite
  int64_t ring[RING];
  uint16_t head, count;
  int64_t spanUs;
  float hz;                          // maior frequência vista (voltas por segundo)
  int64_t atUs;                      // quando terminou a janela da rajada máxima
  GustTracker() : head(0), count(0), spanUs(3000000), hz(0), atUs(0) {}
  void reset(int64_t span) { head = count = 0; spanUs = span; hz = 0; atUs = 0; }
  /** Registra um pulso em `t` (µs). true se a rajada máxima subiu. */
  bool add(int64_t t) {
    ring[head] = t;
    head = (head + 1) % RING;
    if (count < RING) count++;
    int k = 0;
    int64_t oldest = t, before = 0;
    for (uint16_t i = 1; i < count; i++) {
      const int64_t ti = ring[(head + RING - 1 - i) % RING];
      if (t - ti > spanUs) { before = ti; break; }
      oldest = ti; k = i;
    }
    if (k < 1) return false;
    float f = 0;
    if (before) {
      float frac = (float)(spanUs - (t - oldest)) / (float)(oldest - before);
      if (frac > 1.0f) frac = 1.0f;
      f = (k + frac) * 1e6f / (float)spanUs;
    } else if (t - oldest >= spanUs / 2) {   // começo da medição: ainda não há uma janela inteira
      f = k * 1e6f / (float)(t - oldest);
    } else {
      return false;
    }
    if (f > hz) { hz = f; atUs = t; return true; }
    return false;
  }
};

/** Amostras recentes de direção (válidas), com carimbo de tempo, para tirar a direção da rajada. */
struct DirRing {
  static constexpr int N = 16;
  int64_t t[N];
  float ux[N], uy[N];
  uint8_t head, count;
  DirRing() : head(0), count(0) {}
  void reset() { head = count = 0; }
  void add(int64_t at, double x, double y) {
    t[head] = at; ux[head] = (float)x; uy[head] = (float)y;
    head = (head + 1) % N;
    if (count < N) count++;
  }
  /** Direção média das amostras em (end - span, end]. Sem nenhuma, usa a mais recente até `end`. false se não há amostra. */
  bool meanDeg(int64_t end, int64_t span, double &deg) const {
    VecAcc acc;
    int64_t lastT = -1;
    double lx = 0, ly = 0;
    for (uint8_t i = 0; i < count; i++) {
      const uint8_t k = (head + N - 1 - i) % N;
      if (t[k] > end) continue;
      if (lastT < 0) { lastT = t[k]; lx = ux[k]; ly = uy[k]; }
      if (t[k] > end - span) acc.add(ux[k], uy[k]);
    }
    if (acc.n) return acc.meanDeg(deg);
    if (lastT < 0) return false;
    VecAcc one;
    one.add(lx, ly);
    return one.meanDeg(deg);
  }
};

/**
 * Intensidade da chuva: o maior número de basculadas dentro de um mesmo minuto. É estado puro (sem construtor) para viver na RAM RTC
 * e ser atualizado dentro da interrupção. `minute` é qualquer contador de minutos que não volte atrás (o uptime serve).
 */
struct RainMin {
  uint32_t idx;
  uint16_t cnt, max;
};
inline void rainMinTip(RainMin &r, uint32_t minute) {
  if (minute != r.idx) { r.idx = minute; r.cnt = 0; }
  if (r.cnt < 65535) r.cnt++;
  if (r.cnt > r.max) r.max = r.cnt;
}
/** Devolve o máximo por minuto do período e o zera. O minuto em andamento continua contando (sem partir uma rajada de chuva ao meio). */
inline uint16_t rainMinTake(RainMin &r, uint32_t minute) {
  if (minute != r.idx) { r.idx = minute; r.cnt = 0; }
  const uint16_t m = r.max;
  r.max = 0;   // `cnt` segue: se cair mais chuva neste mesmo minuto, o máximo do próximo período inclui o que já caiu
  return m;
}
/** mm/h a partir do máximo de basculadas por minuto. */
inline float rainRateMmH(uint16_t maxPerMin, float mmPerTip) { return maxPerMin * mmPerTip * 60.0f; }

/** Acumulador das leituras de 1 min do sensor de ambiente: média de T, UR e P, mínimo e máximo de T. */
struct EnvAcc {
  uint16_t n, nh, np;
  double st, sh, sp;
  float tmin, tmax;
  EnvAcc() : n(0), nh(0), np(0), st(0), sh(0), sp(0), tmin(0), tmax(0) {}
  void add(float t, float h, float p) {
    if (!std::isnan(t)) {
      if (!n || t < tmin) tmin = t;
      if (!n || t > tmax) tmax = t;
      st += t; n++;
    }
    if (!std::isnan(h)) { sh += h; nh++; }
    if (!std::isnan(p)) { sp += p; np++; }
  }
  float t() const { return n ? (float)(st / n) : NAN; }
  float h() const { return nh ? (float)(sh / nh) : NAN; }
  float p() const { return np ? (float)(sp / np) : NAN; }
};

/** Completude de uma série: `got` de `want` amostras, em % (0 a 100). Sem nada esperado, 100. */
inline uint8_t completenessPct(uint32_t got, uint32_t want) {
  if (!want) return 100;
  if (got >= want) return 100;
  return (uint8_t)((got * 100u + want / 2) / want);
}
