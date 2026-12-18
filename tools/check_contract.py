"""Confere que cada campo de shared/board-schema.json existe nos três lados e é guardado na flash.

    python tools/check_contract.py

- firmware: membro em `Settings` (firmware/src/settings.h) e chave de NVS em firmware/src/settings.cpp
- API: campo da interface `Config` (worker/src/shared.ts)
- site: campo da interface `StationConfig` (web/src/types.ts)

Sai com erro listando o que falta. O CI roda junto com `gen_schema.py --check`.
"""
import json
import pathlib
import re
import sys

ROOT = pathlib.Path(__file__).resolve().parents[1]
S = json.loads((ROOT / "shared" / "board-schema.json").read_text(encoding="utf-8"))
read = lambda p: (ROOT / p).read_text(encoding="utf-8")

settings_h = read("firmware/src/settings.h")
settings_cpp = read("firmware/src/settings.cpp")
worker = read("worker/src/shared.ts")
web = read("web/src/types.ts")


def block(src: str, name: str) -> str:
    m = re.search(r"interface " + name + r" \{(.*?)\n\}", src, re.S)
    return m.group(1) if m else ""


worker_cfg, web_cfg = block(worker, "Config"), block(web, "StationConfig")
persisted = set(re.findall(r"X\((\w+), \"\w+\"\)", settings_cpp)) | {"intervalMin"}
nvs_keys = re.findall(r"X\(\w+, \"(\w+)\"\)", settings_cpp)

bad = []
dups = {k for k in nvs_keys if nvs_keys.count(k) > 1}
if dups:
    bad.append(f"chaves de NVS repetidas em settings.cpp: {sorted(dups)}")
if any(len(k) > 15 for k in nvs_keys):
    bad.append("chave de NVS com mais de 15 caracteres em settings.cpp")
for f in S["fields"]:
    k, fw = f["key"], f.get("fw")
    if not re.search(r"\b" + k + r"\??:", worker_cfg):
        bad.append(f"{k}: falta em Config (worker/src/shared.ts)")
    if not re.search(r"\b" + k + r"\??:", web_cfg):
        bad.append(f"{k}: falta em StationConfig (web/src/types.ts)")
    if fw:
        if not re.search(r"\b" + fw + r"\b", settings_h):
            bad.append(f"{k}: membro {fw} falta em Settings (firmware/src/settings.h)")
        if fw not in persisted:
            bad.append(f"{k}: {fw} não é guardado na flash (CFG_U8/CFG_F em firmware/src/settings.cpp)")
        if f.get("pin") and f"\"{k}\"" not in settings_cpp:
            bad.append(f"{k}: pino não é lido em applyRemoteConfig (firmware/src/settings.cpp)")

if bad:
    sys.exit("contrato quebrado:\n  " + "\n  ".join(bad))
print(f"contrato ok: {len(S['fields'])} campos no firmware, na API e no site")
