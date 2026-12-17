# -*- coding: utf-8 -*-
"""Transforma uma placa (3MF so com geometria) em projeto do Bambu Studio ja configurado: impressora, filamento,
processo, mesa e os ajustes por peca. Usa a linha de comando do Bambu Studio instalado e os perfis de sistema dele.

Sem o Bambu Studio, placas_bambu.py deixa so a geometria e as configuracoes ficam na tabela do manual.
"""
import glob
import json
import os
import re
import shutil
import subprocess
import tempfile
import time
import zipfile

IMPRESSORAS = {   # nome curto -> (perfil da maquina, sufixo do processo, sufixo do filamento)
    'A1': ('Bambu Lab A1 0.4 nozzle', '@BBL A1', '@BBL A1'),
    'P1P': ('Bambu Lab P1P 0.4 nozzle', '@BBL P1P', '@BBL P1P'),
    'P1S': ('Bambu Lab P1S 0.4 nozzle', '@BBL X1C', '@BBL P1S 0.4 nozzle'),
    'X1C': ('Bambu Lab X1 Carbon 0.4 nozzle', '@BBL X1C', '@BBL X1C'),
}


def executavel():
    for p in (os.environ.get('BAMBU_STUDIO', ''), r'C:\Program Files\Bambu Studio\bambu-studio.exe',
              '/Applications/BambuStudio.app/Contents/MacOS/BambuStudio', shutil.which('bambu-studio') or ''):
        if p and os.path.exists(p):
            return p
    return None


def _pasta_sistema():
    for base in (os.environ.get('APPDATA', ''), os.path.expanduser('~/Library/Application Support'),
                 os.path.expanduser('~/.config')):
        p = os.path.join(base, 'BambuStudio', 'system', 'BBL')
        if os.path.isdir(p):
            return p
    return None


_indice = {}


def _perfil(tipo, nome):
    """perfil de sistema com a heranca ('inherits') resolvida: a linha de comando nao resolve sozinha."""
    if not _indice:
        for f in glob.glob(os.path.join(_pasta_sistema(), '*', '**', '*.json'), recursive=True):
            try:
                d = json.load(open(f, encoding='utf-8'))
            except (ValueError, OSError):
                continue
            if 'name' in d:
                _indice[(os.path.relpath(f, _pasta_sistema()).split(os.sep)[0], d['name'])] = d
    if (tipo, nome) not in _indice:
        raise SystemExit('perfil %s "%s" nao existe nesta instalacao do Bambu Studio' % (tipo, nome))
    d = dict(_indice[(tipo, nome)])
    pai = d.pop('inherits', None)
    base = _perfil(tipo, pai) if pai else {}
    base.update(d)
    return base


def _fecha_avisos(pid):
    """No Windows o Bambu Studio pode abrir, mesmo pela linha de comando, a janela 'Warning' sobre DLLs injetadas
    (por exemplo, o Nahimic dos drivers de som) e ficar parado esperando o OK. Fecha so essa janela, so deste processo."""
    import ctypes
    from ctypes import wintypes
    user32 = ctypes.windll.user32
    achadas = []

    def cada(hwnd, _):
        dono = wintypes.DWORD()
        user32.GetWindowThreadProcessId(hwnd, ctypes.byref(dono))
        if dono.value == pid:
            buf = ctypes.create_unicode_buffer(64)
            user32.GetWindowTextW(hwnd, buf, 64)
            if buf.value == 'Warning':
                achadas.append(hwnd)
        return True

    user32.EnumWindows(ctypes.WINFUNCTYPE(wintypes.BOOL, wintypes.HWND, wintypes.LPARAM)(cada), 0)
    for hwnd in achadas:
        user32.PostMessageW(hwnd, 0x0010, 0, 0)       # WM_CLOSE


def rodar(cmd, limite=900):
    """roda o Bambu Studio pela linha de comando; devolve o codigo de saida."""
    proc = subprocess.Popen(cmd, stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL)
    inicio = time.time()
    while proc.poll() is None:
        if os.name == 'nt':
            _fecha_avisos(proc.pid)
        if time.time() - inicio > limite:
            proc.kill()
            raise SystemExit('o Bambu Studio passou de %d s sem terminar' % limite)
        time.sleep(0.5)
    return proc.returncode


def _ajustes_por_peca(arq3mf, por_peca):
    """grava os ajustes de cada objeto (botao direito -> Add settings) no model_settings.config do projeto."""
    if not por_peca:
        return
    tmp = arq3mf + '.tmp'
    with zipfile.ZipFile(arq3mf) as zin, zipfile.ZipFile(tmp, 'w', zipfile.ZIP_DEFLATED) as zout:
        for item in zin.infolist():
            dados = zin.read(item.filename)
            if item.filename == 'Metadata/model_settings.config':
                txt = dados.decode('utf-8')
                for prefixo, ajustes in por_peca.items():
                    linhas = ''.join('    <metadata key="%s" value="%s"/>\n' % kv for kv in ajustes.items())
                    padrao = r'(<object id="\d+">\n    <metadata key="name" value="%s[^"]*"/>\n)' % re.escape(prefixo)
                    txt, n = re.subn(padrao, lambda m: m.group(1) + linhas, txt)
                    if not n:
                        raise SystemExit('objeto %s nao achado em %s' % (prefixo, arq3mf))
                dados = txt.encode('utf-8')
            zout.writestr(item, dados)
    os.replace(tmp, arq3mf)


def configurar(arq3mf, processo, ajustes, por_peca=None, impressora='A1', filamento='Generic PETG HF'):
    """reescreve arq3mf como projeto configurado. processo: nome sem sufixo ('0.20mm Standard')."""
    exe = executavel()
    maquina, suf_proc, suf_fil = IMPRESSORAS[impressora]
    with tempfile.TemporaryDirectory() as d:
        proc = _perfil('process', '%s %s' % (processo, suf_proc))
        proc.update(ajustes)
        proc['name'] = '%s %s - estacao' % (processo, suf_proc)
        proc['from'] = 'User'
        arqs = []
        for tipo, conteudo in (('machine', _perfil('machine', maquina)), ('process', proc),
                               ('filament', _perfil('filament', '%s %s' % (filamento, suf_fil)))):
            p = os.path.join(d, tipo + '.json')
            json.dump(conteudo, open(p, 'w', encoding='utf-8'), indent=1)
            arqs.append(p)
        saida = os.path.basename(arq3mf)
        cmd = [exe, '--load-settings', arqs[0] + ';' + arqs[1], '--load-filaments', arqs[2],
               '--outputdir', d, '--export-3mf', saida, arq3mf]
        codigo = rodar(cmd)
        gerado = os.path.join(d, saida)
        if codigo != 0 or not os.path.exists(gerado):
            res = os.path.join(d, 'result.json')
            msg = json.load(open(res)).get('error_string') if os.path.exists(res) else codigo
            raise SystemExit('Bambu Studio nao exportou %s: %s' % (saida, msg))
        shutil.copyfile(gerado, arq3mf)
    _ajustes_por_peca(arq3mf, por_peca)
