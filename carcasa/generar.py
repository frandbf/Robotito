"""Carcasa "Mecha" de Robotito, versión compacta: sin protoboard ni MB102.

Medidas de los módulos reales (fotos con huincha, 2026-12-02):
  OLED GM009605 ×2   PCB 27,3 × 27,8, vidrio 1,2 mm, 4 agujeros M2 a 23,5 × 23,8
  TFT GMT020-02      60 × 36,5 × 3,6, área activa 40,8 × 30,6, agujeros ≈ 56 × 28
  ESP32-CAM + MB     espacio reservado 30 × 50 × 18 (cámara al frente, USB de la MB abajo)
  Nano 33 IoT        en placa perforada de 50 × 24 atornillada a la tapa; USB por el lateral izq.
El cable de la MB baja por una ranura del piso y sale por una canaleta del cuello hacia atrás.
Genera carcasa/stl/ (piezas) y carcasa/visor/ (mallas del visor index.html).

Uso:  python generar.py        (necesita: pip install manifold3d numpy)

Coordenadas del cuerpo: X = derecha del robot, Y = arriba, z = profundidad desde la cara del
frente (z=0) hacia atrás. Así el cuerpo sale listo para imprimir con el frente apoyado en la cama.
"""
import json
import os
import struct

import numpy as np
from manifold3d import CrossSection, JoinType, Manifold

# ---------------- Parámetros ----------------
W, H, D = 110, 90, 45      # caja exterior (con la tapa trasera)
T = 3                      # grosor de paredes
C = 10                     # chaflán de las aristas
TAPA = 3                   # grosor de la tapa trasera
PROF = D - TAPA            # 42: profundidad del cuerpo
SEG = 64
PILOTO = 2.2               # agujero para tornillo autorroscante M2.5
PASO = 2.8                 # agujero pasante para M2.5
CUELLO_Z = 22.5            # el cuello va centrado bajo la cabeza
HOYOS_CUELLO = ((-12, 10), (12, 10), (-12, 35), (12, 35))  # 4, para dejar libre la canaleta del centro
PILOTO_M2 = 1.6            # agujero para tornillo autorroscante M2
# Componentes (x, y del robot; z = profundidad desde la cara del frente)
OJO_X, OJO_Y = 33, 20
OLED_HOYOS = (11.75, 11.9)  # mitad de 23,5 × 23,8
OLED_ALTO = 1.4             # el vidrio (1,2) + cinta: la placa queda apoyada en los postes
BOCA_Y = -19
TFT_HOYOS = (28, 14)        # mitad de ≈ 56 × 28
TFT_ALTO = 3.9              # grosor de la pantalla (3,6) + holgura
CAM_X = 15.3                # medio ancho del espacio de la cámara (30 + holgura)
CAM_Y = (0, 38)             # largo de los rieles (no tocan la TFT)
CAM_Z = 22                  # la cámara + placas ocupan 18 mm detrás del frente
CABLE_Z = 20                # centro de la ranura del cable de la MB en el piso
NANO_POSTES = [(x, y) for x in (-48.5, -3.5) for y in (-28.5, -9.5)]  # (x, z) en el fondo del cuerpo
TORNILLOS = [(sx * 46, sy * 37) for sx in (-1, 1) for sy in (-1, 1)]

SALIDA = os.path.join(os.path.dirname(os.path.abspath(__file__)), "stl")
WEB = os.path.join(os.path.dirname(os.path.abspath(__file__)), "visor")  # mallas para index.html


# ---------------- Ayudas ----------------
def perfil(c=C, w=W, h=H):
    x, y = w / 2, h / 2
    return CrossSection([[(-x + c, -y), (x - c, -y), (x, -y + c), (x, y - c),
                          (x - c, y), (-x + c, y), (-x, y - c), (-x, -y + c)]])


def rr(w, h, r, cx=0, cy=0):
    """Rectángulo de esquinas redondeadas centrado en (cx, cy)."""
    return CrossSection.square([w - 2 * r, h - 2 * r], center=True).offset(
        r, JoinType.Round, circular_segments=SEG).translate([cx, cy])


def caja(x0, x1, y0, y1, z0, z1):
    return Manifold.cube([x1 - x0, y1 - y0, z1 - z0]).translate([x0, y0, z0])


def cil_z(r, z0, z1, x=0, y=0, r2=None):
    return Manifold.cylinder(z1 - z0, r, r if r2 is None else r2, SEG).translate([x, y, z0])


def cil_x(r, x0, x1, y, z):
    return Manifold.cylinder(x1 - x0, r, r, 32).rotate([0, 90, 0]).translate([x0, y, z])


def cil_y(r, y0, y1, x, z):
    return Manifold.cylinder(y1 - y0, r, r, 32).rotate([-90, 0, 0]).translate([x, y0, z])


def _sumar(partes):
    m = partes[0]
    for p in partes[1:]:
        m = m + p
    return m


def guardar(nombre, m):
    os.makedirs(SALIDA, exist_ok=True)
    mesh = m.to_mesh()
    v = np.asarray(mesh.vert_properties)[:, :3]
    t = np.asarray(mesh.tri_verts)
    tri = v[t]
    n = np.cross(tri[:, 1] - tri[:, 0], tri[:, 2] - tri[:, 0])
    n /= np.maximum(np.linalg.norm(n, axis=1, keepdims=True), 1e-12)
    ruta = os.path.join(SALIDA, nombre + ".stl")
    with open(ruta, "wb") as f:
        f.write(b"Robotito carcasa Mecha".ljust(80, b" "))
        f.write(struct.pack("<I", len(t)))
        datos = np.zeros(len(t), dtype=[("n", "<f4", 3), ("v", "<f4", (3, 3)), ("a", "<u2")])
        datos["n"], datos["v"] = n, tri
        f.write(datos.tobytes())
    os.makedirs(WEB, exist_ok=True)
    with open(os.path.join(WEB, nombre + ".json"), "w") as f:
        json.dump({"v": [round(float(a), 2) for a in v.ravel()], "t": [int(a) for a in t.ravel()]}, f, separators=(",", ":"))
    lo, hi = m.bounding_box()[:3], m.bounding_box()[3:]
    print(f"{nombre:18s} {hi[0]-lo[0]:6.1f} x {hi[1]-lo[1]:6.1f} x {hi[2]-lo[2]:5.1f} mm  "
          f"{m.volume()/1000:6.1f} cm3  {'OK' if m.status().name == 'NoError' else m.status()}")
    return m


# ---------------- Cuerpo ----------------
def cuerpo():
    exterior = perfil().extrude(PROF)
    interior = perfil().offset(-T, JoinType.Miter).extrude(PROF).translate([0, 0, T])
    m = exterior - interior

    # Torres para los tornillos de la tapa (pegadas a las esquinas en chaflán)
    for (x, y) in TORNILLOS:
        torre = cil_z(4, PROF - 16, PROF, x, y)
        torre = torre + caja(min(x, x + (6 if x > 0 else -6)), max(x, x + (6 if x > 0 else -6)),
                             min(y, y + (6 if y > 0 else -6)), max(y, y + (6 if y > 0 else -6)), PROF - 16, PROF)
        m = m + (torre ^ perfil().extrude(PROF))
        m = m - cil_z(PILOTO / 2, PROF - 12, PROF + 1, x, y)

    cortes = [
        # Frente: ventanas de los ojos, lente y boca
        caja(-44.5, -21.5, 14, 26, -1, T + 1),
        caja(21.5, 44.5, 14, 26, -1, T + 1),
        cil_z(4.5, -1, T + 1, 0, 20),
        caja(-20.5, 20.5, BOCA_Y - 15.5, BOCA_Y + 15.5, -1, T + 1),  # área activa de la TFT en horizontal
        # Agujero para la antena (varilla o cables de un LED)
        cil_y(1.6, 40, 46, 0, 36),
    ]
    # Rejilla superior (el aire caliente sale por arriba)
    for z0 in (9, 15, 21, 27):
        cortes.append(caja(-25, 25, 41, 46, z0, z0 + 3))
    # Rejilla inferior, fuera del cuello para que no quede tapada
    for x0 in (-40, -34, 31, 37):
        cortes.append(caja(x0, x0 + 3, -46, -41, 8, 34))
    # Agujeros para tornillos del cuello y base
    for (x, z) in HOYOS_CUELLO:
        cortes.append(cil_y(PASO / 2, -46, -41, x, z))
    # Lateral izquierdo: agujeros del zumbador (quedan bajo la oreja)
    for r in range(3):
        for c in range(5):
            cortes.append(cil_x(1.5, -56, -51, 21.5 - 6 * r, 9 + 6 * c))
    # Lateral izquierdo: muesca abierta hacia atrás para el USB del Nano (entra al cerrar la tapa)
    cortes.append(caja(-56, -51, -25, -13, 24, PROF + 1))
    # Piso: ranura para pasar el cable (y el enchufe) del USB de la MB hacia el cuello
    cortes.append(caja(-6.5, 6.5, -46, -41, CABLE_Z - 4.5, CABLE_Z + 4.5))
    # Lateral derecho: ranura para los cables del sensor (bajo la oreja) y rejilla
    cortes.append(caja(51, 56, 14, 17, 16, 26))
    for i in range(4):
        z1 = PROF - 6 - 7 * i
        cortes.append(caja(51, 56, -30, -10, z1 - 3, z1))
    m = m - _sumar(cortes)
    return m + soportes()


def soportes():
    """Postes, rieles y bolsillo que sujetan los componentes (todos crecen desde el frente o el
    lateral, así se imprimen sin soportes con el cuerpo de cara a la cama)."""
    partes, hoyos = [], []
    # OLED: 4 postes por ojo; la placa se atornilla con M2 × 5 desde atrás
    for sx in (-1, 1):
        for dx in (-1, 1):
            for dy in (-1, 1):
                x, y = sx * OJO_X + dx * OLED_HOYOS[0], OJO_Y + dy * OLED_HOYOS[1]
                partes.append(cil_z(2.25, T - 0.5, T + OLED_ALTO, x, y))
                hoyos.append(cil_z(PILOTO_M2 / 2, 1, T + OLED_ALTO + 1, x, y))
    # TFT: 4 postes; la pantalla queda en la ventana de la boca
    for dx in (-1, 1):
        for dy in (-1, 1):
            x, y = dx * TFT_HOYOS[0], BOCA_Y + dy * TFT_HOYOS[1]
            partes.append(cil_z(2.5, T - 0.5, T + TFT_ALTO, x, y))
            hoyos.append(cil_z(PILOTO_M2 / 2, 1, T + TFT_ALTO + 1, x, y))
    # ESP32-CAM + MB: cuna de dos rieles; entra desde atrás y la tapa la empuja contra el frente
    for sx in (-1, 1):
        x0 = sx * CAM_X
        partes.append(caja(min(x0, x0 + sx * 2), max(x0, x0 + sx * 2), CAM_Y[0], CAM_Y[1], T - 0.5, CAM_Z))
    # Zumbador (20 × 35) contra el lateral izquierdo, frente a sus agujeros: dos guías y un tope
    partes.append(caja(-52.5, -47, 30.3, 31.8, T - 0.5, 31))
    partes.append(caja(-52.5, -47, -6.8, -5.3, T - 0.5, 31))
    partes.append(caja(-52.5, -48, -5.3, 30.3, T - 0.5, 11))
    m = _sumar(partes) ^ perfil().offset(-T + 0.5, JoinType.Miter).extrude(PROF)
    return m - _sumar(hoyos)


def tapa_trasera():
    m = perfil().extrude(TAPA)
    cortes = []
    for y in (35, 29, 23, 17, 11):
        cortes.append(caja(-25, 25, y - 3, y, -1, TAPA + 1))
    for (x, y) in TORNILLOS:
        cortes.append(cil_z(PASO / 2, -1, TAPA + 1, x, y))
        cortes.append(cil_z(PASO / 2 + 2, -1, 1, x, y, r2=PASO / 2))  # avellanado en la cara exterior (z = 0)
    m = m - _sumar(cortes)
    # Por dentro: 4 postes para la placa perforada del Nano y una columna que empuja la cámara
    for (x, y) in NANO_POSTES:
        m = m + cil_z(2.5, TAPA - 0.5, TAPA + 3, x, y) - cil_z(PILOTO_M2 / 2, TAPA - 0.5, TAPA + 4, x, y)
    m = m + caja(5, 11, 22, 28, TAPA - 0.5, TAPA + (PROF - CAM_Z) - 0.5)
    # Se imprime con la cara exterior en la cama: vista desde atrás, la X queda invertida
    return m.mirror([1, 0, 0])


# ---------------- Detalles (para imprimir en otro color) ----------------
def visor_marco():
    return (rr(102, 28, 11) - rr(95, 21, 8)).extrude(3)


def visor_panel():
    s = rr(94.4, 20.4, 7.7) - CrossSection.square([23, 12]).translate([-44.5, -6]) \
        - CrossSection.square([23, 12]).translate([21.5, -6]) - CrossSection.circle(4.5, SEG)
    return s.extrude(1.2)


def ceja():
    return rr(24, 4, 2).extrude(3)


def boca_marco():
    return (rr(51, 41, 8) - rr(41, 31, 2)).extrude(3)


def oreja():
    anillo = (CrossSection.circle(15, SEG) - CrossSection.circle(12.5, SEG)).extrude(8)
    cara = CrossSection.circle(12.5, SEG).extrude(1.6)
    agujeros = []
    for x in np.arange(-8, 8.1, 4):
        for y in np.arange(-8, 8.1, 4):
            if x * x + y * y <= 8.6 ** 2:
                agujeros.append(cil_z(1.3, -1, 3, x, y))
    reborde = (CrossSection.circle(12, SEG) - CrossSection.circle(9.3, SEG)).extrude(1.4).translate([0, 0, -1.4])
    m = anillo + (cara - _sumar(agujeros)) + reborde
    return m.translate([0, 0, 1.4])  # se imprime con la rejilla en la cama


def antena_base():
    m = cil_z(8, 0, 4, r2=7)
    return m - cil_z(1.1, -1, 5)


def antena_bola():
    bola = Manifold.sphere(4.5, SEG).translate([0, 0, 4.5])
    return (bola - cil_z(1.1, -1, 5.5)) ^ caja(-5, 5, -5, 5, 0.6, 10)  # base plana para que no ruede


def base_cuello():
    pie = rr(80, 56, 12).extrude(6)
    cuello = rr(44, 38, 8).extrude(10).translate([0, 0, 6])
    m = pie + cuello
    # Los agujeros calzan con el fondo del cuerpo (x, z del cuerpo -> x, y de la base)
    for (x, z) in HOYOS_CUELLO:
        m = m - cil_z(PILOTO / 2, 6, 17, x, CUELLO_Z - z)
    # Canaleta abierta arriba: bajo la ranura del piso hasta la cara trasera del cuello.
    # Al atornillar la cabeza queda cerrada como un túnel. 13 × 8 deja pasar un enchufe micro-USB.
    y0 = CUELLO_Z - CABLE_Z
    m = m - caja(-6.5, 6.5, -40, y0 + 4.5, 8, 17)
    return m


if __name__ == "__main__":
    # Primero se calculan todas; recién después se escribe. Si una pieza falla, stl/ y visor/
    # quedan como estaban, no mezclados con piezas nuevas (#10).
    piezas = [
        ("01_cuerpo", cuerpo()),
        ("02_tapa_trasera", tapa_trasera()),
        ("03_visor_marco", visor_marco()),
        ("04_visor_panel", visor_panel()),
        ("05_ceja_x2", ceja()),
        ("06_boca_marco", boca_marco()),
        ("07_oreja_x2", oreja()),
        ("08_antena_base", antena_base()),
        ("09_antena_bola", antena_bola()),
        ("10_base_cuello", base_cuello()),
    ]
    print("pieza               medidas (x · y · z)        volumen")
    for nombre, m in piezas:
        guardar(nombre, m)
