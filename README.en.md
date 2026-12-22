# Estação Meteo (Weather Station)

A **low-power ESP32-C3 weather station** designed for battery and solar operation, with a web app that shows a **network of stations on a map**. It measures wind (speed, gust, direction), temperature, humidity, pressure, rain and battery voltage.

[Português](README.md)

![Station network map](docs/img/captura-mapa.png)

> **Status:** the firmware compiles, the API has automated tests, and the web app was checked in a browser, but **the sensors, field electronics and power consumption have not been validated on a bench yet** (the firmware was flashed and tested on a real ESP32-C3 board: flashing from the site, USB provisioning and uploads). Energy numbers are datasheet-based estimates. Please report what you measure.

## Features

- **Multi-station map** with wind particles interpolated between stations, pins with a summary and stackable layers (wind, temperature, pressure, 24 h rain, battery, Wi-Fi signal, last seen), details panel and a table of the network.
- **Station page** with an animated illustration of the equipment: every instrument moves with its own data and has a live label. Works on phones.
- **Charts** (6 h, 24 h, 7 days), wind rose and trends.
- **Energy and telemetry:** voltage, Wi-Fi signal, sleep cycle and a **live autonomy estimate**.
- **Remote configuration:** the station pulls its settings on every upload. Battery chemistry and capacity are set per station (Li-ion, LiFePO4, LiPo, 2×AA).
- **Environment sensor and pins from the site:** BME280, AHT20 + BMP280 or none, and the GPIOs for SDA, SCL, wind, rain and battery, plus the optional ones (I²C module power, vane power, battery divider switch), validated against the ESP32-C3 rules on the site, the server and the firmware.
- **Config status:** the site shows whether the station has applied the saved version (pending → applied).
- **Checked data:** sea-level pressure with a 3 h tendency, out-of-range readings dropped by the server (`qc` event), resends not duplicated, and temperature, humidity and pressure offsets.
- **Self-recovery:** a watchdog puts the board to sleep if a wake cycle hangs, and a failed OTA update rolls back to the previous version.
- **Diagnostics:** unexpected reboots, firmware updates and calibration/test sessions show up on the site.
- **Telegram alerts:** station offline, low battery, strong gust and rain, with editable messages. One alert per state change, not per reading.
- **Analysis:** compare up to 3 stations and browse a monthly summary with a temperature calendar.
- **Site settings:** units (km/h, m/s, kn, mph; °C/°F; mm/in; hPa/inHg/mmHg), default map layers and basemap, favorite stations and Telegram. CSV export, backup and data refresh live in the admin panel.
- **Google sign-in and roles:** visitors read, users edit the stations they own, admins register stations and boards.
- **Admin panel:** network overview, bulk configuration, firmware rollout tracking per station, USB boards, users, sessions and an activity log.
- **Board setup from the browser:** for a new board, the wizard flashes the firmware, configures Wi-Fi and station credentials, and confirms the first reading. Advanced flashing updates or recovers firmware only; flashing just the app at `0x10000` preserves saved board data. Reconfiguring an existing station rotates its key and invalidates the previous key. See the [firmware guide](docs/firmware.md#gravar-o-firmware-pelo-navegador).
- **Over-the-air firmware updates** published from the site, verified with SHA-256, with automatic rollback if the new firmware keeps failing.
- **Nothing lost when the internet is down:** every reading has a sequence number and a timestamp, is kept in a flash log and is resent until the server confirms it.
- **Calibration/test mode:** a local page with live readings, I²C scan and the vane north offset, no serial cable needed. Opens with a tap on the BOOT button in the first 6 s after power-up (on the Wi-Fi the station already knows; if it can't connect, on its own open network `EstacaoCalib-XXXX`), at power-on (`bench_min`), or on request from the site's Diagnostics tab. Holding BOOT for 2 s opens the Wi-Fi setup portal instead. The board LED blinks slowly in the portal and fast in calibration mode.
- **Signed requests:** the admin token (for scripts) never travels (HMAC with a 2-minute window), and stations can upload over HTTP with signatures instead of HTTPS (forgery protection, not eavesdropping protection).
- **Efficient firmware:** deep sleep, wind counting in light sleep, batched uploads, fast Wi-Fi reconnect, urgent gust alerts and a captive Wi-Fi portal for first setup.
- **Professional-grade wind data:** a continuous mode that reports the mean, gust and vector-averaged direction for the whole period.

## Architecture

![Architecture](docs/img/arquitetura.svg)

Every interval (10 min by default) the station closes a reading; in the factory profile it stays in light sleep counting the wind. Every N readings (or immediately on a strong gust) it connects to Wi-Fi and POSTs the batch over HTTPS, each reading with a sequence number and a UTC timestamp. A Cloudflare Worker stores it in D1, acknowledges what it received, returns the time and new configuration if any, notifies open browsers over a WebSocket, sends Telegram alerts and serves the web app. Admins can also talk to the board directly over USB.

## Quick start

```bash
# web app in demo mode (no hardware, no backend)
cd web && npm ci && npm run dev

# local API with 6 sample stations
cd worker && npm ci
npm run db:local && npm run seed:local && npm run dev
```

## Wiring

![Wiring diagram](docs/img/ligacao.svg)

| Sensor | ESP32-C3 |
|---|---|
| BME280 and AS5600 | SDA = GPIO6, SCL = GPIO7 (pins are chosen on the site) |
| Anemometer DRV5032 Hall sensor | GPIO4 |
| Rain gauge DRV5032 Hall sensor | GPIO3 (wakes from deep sleep) |
| Battery | GPIO0, 2× 10 kΩ divider behind a MOSFET switch on GPIO1 |

A PCB with Gerbers, drill file and BOM is in [`pcb/`](pcb/README.md) (never manufactured yet). The full [electrical schematic](docs/img/esquema.svg) is checked against the board netlist. Optional: I²C module power from GPIO10, or only the vane's from GPIO5.

![ESP32-C3 SuperMini pinout](docs/img/pinagem.svg)

## Estimated consumption

One reading every 10 min, upload every 3 readings, 3000 mAh, with BME280, AS5600 and both DRV5032 (datasheet-based estimates):

| Profile | Average current | Runtime without sun |
|---|---|---|
| WMO continuous, factory setup: vane always powered | ≈ 1.9 mA | ~52 days |
| WMO continuous, vane powered only to read (`pin_vane_pwr`) | ≈ 0.48 mA | ~208 days |
| Economy (window), I²C modules off while asleep (`pin_i2c_pwr`) | ≈ 0.22 mA | ~445 days in theory |

## Documentation

The detailed documentation is in Portuguese (Brazil), in [docs/](docs/): [first station, step by step with screenshots](docs/guia-primeira-estacao.md), [architecture](docs/arquitetura.md), [hardware](docs/hardware.md), [firmware](docs/firmware.md), [deployment](docs/implantacao.md), [API](docs/api.md), [energy](docs/energia.md), [measurement standards (WMO)](docs/padroes-de-medicao.md), [optional circuits](docs/circuitos-opcionais.md), [calibration](docs/calibracao.md), [troubleshooting](docs/solucao-de-problemas.md). Translations are welcome (see [CONTRIBUTING.md](CONTRIBUTING.md)).

## Known limits

- Only flashing, USB provisioning and uploads were tested on a real board; sensors, power consumption and field behavior are not validated yet.
- The DRV5032 samples slowly, so the rotor needs 3 magnets in an arc (reliable up to about 14 m/s, calculated, not measured). The AS5600 cuts battery life sharply unless its power comes from a GPIO.
- HTTPS certificates are validated; if validation fails, uploads continue unvalidated but signed, and the site records a `tls` event.
- After a power loss or reboot a few readings may be lost (see [known issues](docs/pendencias-de-teste.md#problemas-conhecidos), in Portuguese).
- No rate limiting on the API (add a Cloudflare rate-limit rule for `/api/ingest`); read endpoints are public.

## License

Code under the [MIT license](LICENSE). The 3D parts (vane, anemometer, rain gauge and the environment-sensor tower for an AHT20 + BMP280 module; the firmware currently reads only a BME280) are based on PeppeBytes' **Fully optional smart weather station** and laisch's **Rain Gauge**, which have their own licenses: see [THIRD_PARTY.md](THIRD_PARTY.md). Map data © OpenStreetMap contributors.
