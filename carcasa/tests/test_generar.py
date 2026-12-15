"""generar.py no deja stl/ ni visor/ a medias si una pieza falla (#10).

Copia generar.py a una carpeta temporal, con archivos testigo en stl/ y visor/, y hace fallar la
segunda pieza (tapa_trasera). Si generar.py escribiera cada pieza apenas la calcula, 01_cuerpo ya
estaría sobrescrito al fallar la segunda.
"""
import os
import pathlib
import subprocess
import sys

AQUI = pathlib.Path(__file__).resolve().parent.parent
TESTIGO = b"testigo: no tocar"


def preparar(tmp, falla):
    src = (AQUI / "generar.py").read_text(encoding="utf-8")
    if falla:
        marca = "def tapa_trasera():\n"
        assert src.count(marca) == 1
        src = src.replace(marca, marca + '    raise RuntimeError("falla de prueba")\n')
    (tmp / "generar.py").write_text(src, encoding="utf-8")
    for carpeta, nombre in (("stl", "01_cuerpo.stl"), ("visor", "01_cuerpo.json")):
        (tmp / carpeta).mkdir()
        (tmp / carpeta / nombre).write_bytes(TESTIGO)


def correr(tmp):
    return subprocess.run([sys.executable, str(tmp / "generar.py")], capture_output=True, text=True, timeout=600)


def test_una_pieza_que_falla_no_toca_lo_ya_generado(tmp_path):
    preparar(tmp_path, falla=True)
    r = correr(tmp_path)
    assert r.returncode != 0 and "falla de prueba" in r.stderr
    assert (tmp_path / "stl" / "01_cuerpo.stl").read_bytes() == TESTIGO
    assert (tmp_path / "visor" / "01_cuerpo.json").read_bytes() == TESTIGO
    assert sorted(os.listdir(tmp_path / "stl")) == ["01_cuerpo.stl"]
    assert sorted(os.listdir(tmp_path / "visor")) == ["01_cuerpo.json"]
