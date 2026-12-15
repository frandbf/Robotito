"""instalar-vision.sh compila antes de detener la visión: si la compilación falla, la que estaba
corriendo sigue andando (#9)."""
import os
import stat
import subprocess

MAC = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))


def instalar(tmp_path, compila, da_llave=True):
    falsos = tmp_path / "falsos"
    falsos.mkdir(exist_ok=True)
    anotado = tmp_path / "llamadas.txt"
    swiftc = ('salida=""; while [ $# -gt 0 ]; do [ "$1" = "-o" ] && salida="$2"; shift; done; '
              f'echo "swiftc" >> "{anotado}"; ' +
              ('printf binario-nuevo > "$salida"' if compila else 'echo "error: falla" >&2; exit 1'))
    programas = {
        "swiftc": swiftc,
        "launchctl": f'echo "launchctl $1" >> "{anotado}"',
        "osacompile": 'mkdir -p "$2/Contents"; touch "$2/Contents/Info.plist"',
        "plutil": "true", "codesign": "true",
        "python3": f'echo "python3 ${{2:-}}" >> "{anotado}"; ' + ("true" if da_llave else "exit 1"),
    }
    for nombre, cuerpo in programas.items():
        p = falsos / nombre
        p.write_text("#!/bin/bash\n" + cuerpo + "\n")
        p.chmod(p.stat().st_mode | stat.S_IEXEC)
    r = subprocess.run(["bash", os.path.join(MAC, "instalar-vision.sh")],
                       env={"HOME": str(tmp_path), "PATH": f"{falsos}:/usr/bin:/bin"}, capture_output=True)
    return r.returncode, anotado.read_text().split("\n")


def binario(tmp_path):
    return tmp_path / "Library" / "Application Support" / "Robotito" / "robotito-vision"


def test_si_no_compila_no_detiene_la_vision(tmp_path):
    binario(tmp_path).parent.mkdir(parents=True)
    binario(tmp_path).write_text("binario-viejo")
    codigo, llamadas = instalar(tmp_path, compila=False)
    assert codigo != 0
    assert "launchctl bootout" not in llamadas
    assert binario(tmp_path).read_text() == "binario-viejo"


def test_si_compila_reemplaza_y_reinicia(tmp_path):
    binario(tmp_path).parent.mkdir(parents=True)
    binario(tmp_path).write_text("binario-viejo")
    codigo, llamadas = instalar(tmp_path, compila=True)
    assert codigo == 0
    assert llamadas.index("swiftc") < llamadas.index("launchctl bootout") < llamadas.index("launchctl bootstrap")
    assert binario(tmp_path).read_text() == "binario-nuevo"
    assert [p.name for p in binario(tmp_path).parent.iterdir() if p.name.startswith("robotito-vision")] == ["robotito-vision"]


def test_quitar_detiene_la_vision_y_borra_el_binario(tmp_path):
    instalar(tmp_path, compila=True)
    (tmp_path / "llamadas.txt").write_text("")
    r = subprocess.run(["bash", os.path.join(MAC, "instalar-vision.sh"), "quitar"],
                       env={"HOME": str(tmp_path), "PATH": f"{tmp_path / 'falsos'}:/usr/bin:/bin"}, capture_output=True)
    assert r.returncode == 0
    assert "launchctl bootout" in (tmp_path / "llamadas.txt").read_text()
    assert not binario(tmp_path).exists()


def test_pide_la_llave_de_vision_antes_de_compilar(tmp_path):
    codigo, llamadas = instalar(tmp_path, compila=True)
    assert codigo == 0
    assert llamadas.index("python3 llave-vision") < llamadas.index("swiftc")


def test_sin_llave_de_vision_no_toca_la_vision_que_corre(tmp_path):
    binario(tmp_path).parent.mkdir(parents=True)
    binario(tmp_path).write_text("binario-viejo")
    codigo, llamadas = instalar(tmp_path, compila=True, da_llave=False)
    assert codigo != 0
    assert "swiftc" not in llamadas and "launchctl bootout" not in llamadas
    assert binario(tmp_path).read_text() == "binario-viejo"
