# Carcasa de Robotito (impresión 3D)

Cabeza de **110 × 90 × 45 mm** sobre una base con cuello (alto total 106 mm). Cada módulo tiene su
lugar impreso: postes para tornillos, rieles y guías medidos sobre las placas reales. No necesita
protoboard ni silicona.

| Archivo | Qué es |
|---|---|
| `index.html` | Vista 3D de la carcasa armada, despiezada y en la cama, con el orden de armado. Ábrelo con un servidor local (ver abajo) |
| `stl/` | Las 10 piezas listas para el slicer (Cura, PrusaSlicer, Bambu Studio, OrcaSlicer…) |
| `ESPECIFICACION.txt` | Medidas, colores, parámetros de impresión y tornillería. Es lo que se envía a un servicio de impresión junto con los STL |
| `generar.py` | El diseño paramétrico. Cambia las medidas del inicio y vuelve a generar `stl/` y `visor/` |
| `visor/` | Las mismas piezas en formato liviano para `index.html` |

Para ver `index.html` (el navegador no carga `visor/` si abres el archivo con doble clic):

```bash
cd carcasa && python3 -m http.server 8000     # luego abre http://localhost:8000
```

Para volver a generar las piezas:

```bash
pip install -r carcasa/requirements.txt
python3 carcasa/generar.py
```

## Piezas

| Archivo | Cant. | Color | Medidas (mm) | Cómo va en la cama |
|---|---|---|---|---|
| `01_cuerpo.stl` | 1 | gris | 110 × 90 × 42 | Frente apoyado, abierto hacia arriba |
| `02_tapa_trasera.stl` | 1 | gris | 110 × 90 × 22,5 | Cara exterior abajo |
| `10_base_cuello.stl` | 1 | naranjo | 80 × 56 × 16 | Pie abajo |
| `03_visor_marco.stl` | 1 | naranjo | 102 × 28 × 3 | Plano |
| `06_boca_marco.stl` | 1 | naranjo | 51 × 41 × 3 | Plano |
| `05_ceja_x2.stl` | 2 | naranjo | 24 × 4 × 3 | Plana |
| `07_oreja_x2.stl` | 2 | naranjo | Ø30 × 9,4 | Rejilla abajo |
| `08_antena_base.stl` | 1 | naranjo | Ø16 × 4 | Plana |
| `09_antena_bola.stl` | 1 | rojo o transparente | Ø9 × 8,4 | Base plana abajo (o usa un LED de 5 mm) |
| `04_visor_panel.stl` | 1 | negro | 94 × 20 × 1,2 | Plano, va dentro del marco del visor |

PLA, capa de 0,2 mm, 3 perímetros, 15–20 % de relleno, **sin soportes**. Unos 120–135 g en total;
el cuerpo tarda 4–5 h y cabe en una cama de 120 × 120 mm. **No escales los archivos**: los agujeros
son para tornillos autorroscantes M2 y M2.5.

## Cómo se sujeta cada módulo

- **Ojos (OLED ×2):** 4 postes por ojo; la placa se atornilla desde atrás (M2 × 5), con el vidrio apoyado en la ventana.
- **Boca (TFT 2"):** 4 postes y M2 × 6. La ventana mide 41 × 31 mm.
- **Cámara (ESP32-CAM + MB):** entra desde atrás entre dos rieles, con el lente contra su agujero. Una columna de la tapa la empuja hacia el frente: pon 1–2 mm de cinta de espuma en su punta.
- **Nano 33 IoT:** en una placa perforada de 50 × 24 mm atornillada a 4 postes de la tapa. El USB sale por la muesca del lateral izquierdo.
- **Zumbador:** se desliza entre dos guías del lateral izquierdo.
- **Sensor de clima:** por fuera, dentro de la oreja derecha; los cables entran por la ranura.

## Orden de armado

1. El cuello primero (4 × M2.5 × 10 desde adentro): los tornillos delanteros quedan bajo la boca.
2. Pasa el cable USB de la cámara por la canaleta del cuello y la ranura del piso.
3. Ojos, boca, zumbador y cámara.
4. Al final, la tapa con el Nano (4 × M2.5 × 10). Conecta su USB por la muesca y cierra.

Usa dos cables USB, uno para el Nano y otro para la cámara. Con un cargador de 5 V y 2 A y un cable
doble basta un enchufe. Antes de imprimir todo, conviene imprimir solo los primeros 3 mm del frente
para probar que las pantallas calcen.

Licencia: [CC BY 4.0](LICENSE.md).
