"""Carga los scripts de mac/ como módulos, con un HOME falso: nunca tocan tu config.json real."""
import importlib.util
import json
import os

import pytest

MAC = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))


@pytest.fixture
def cargar(tmp_path, monkeypatch):
    """cargar(config=None) importa robotito-notificaciones.py de nuevo, con HOME en una carpeta
    temporal. Si se da config, antes lo escribe como su config.json."""
    monkeypatch.setenv("HOME", str(tmp_path))
    monkeypatch.delenv("ROBOTITO", raising=False)
    monkeypatch.delenv("ROBOTITO_IP", raising=False)

    def _cargar(config=None):
        if config is not None:
            ruta = tmp_path / "Library" / "Application Support" / "Robotito" / "config.json"
            ruta.parent.mkdir(parents=True, exist_ok=True)
            ruta.write_text(json.dumps(config))
        spec = importlib.util.spec_from_file_location(
            "robotito_notificaciones", os.path.join(MAC, "robotito-notificaciones.py"))
        modulo = importlib.util.module_from_spec(spec)
        spec.loader.exec_module(modulo)
        return modulo

    return _cargar


@pytest.fixture
def notif(cargar):
    """El módulo sin config.json."""
    return cargar()
