// robotito-vision.swift — Lo que ve la cámara de Robotito, procesado en el Mac.
//
// Lee el video de la ESP32-CAM, busca tu cara con Apple Vision (en el Mac, nada sale de la casa)
// y le manda a Robotito por UDP hacia dónde mirar, ~15 veces por segundo. Cada 5 s también le
// pasa la luz de la pieza (la mide la cámara) para que ajuste el brillo.
//
// Además decide cómo reacciona Robotito a lo que ve (sección Comportamientos):
//   saludo y despedida · tímido si lo miras fijo · pausas activas y postura · espejo de sonrisas
//   y ánimo (con gemma4 en Ollama) · guardián cuando no estás (si el Mac está bloqueado).
// Un árbitro evita que reaccione a todo a la vez: prioridades, esperas mínimas y respeta las
// alertas y el modo noche de Robotito (que responde 409 si está ocupado).
//
// Compilar:  swiftc -O -o robotito-vision robotito-vision.swift
// Uso:       ./robotito-vision          (Ctrl+C para detenerlo)
//            ./robotito-vision ver      (además muestra en la terminal lo que ve)
//
// Datos en ~/Library/Application Support/Robotito/config.json (los mismos del emparejamiento):
//   "ip"/"host", "token_vision"     → Robotito (la llave de visión la pide instalar-vision.sh)
//   "camara": {"ip", "host", "clave"} → la cámara (usuario "robotito")
//   "vision": {"espejo": false, ...}   → ajustes opcionales (ver Ajustes más abajo)
//   "comportamientos": {"guardian": true, "webhookGuardian": "https://hook...make.com/...", ...}

import Foundation
import Vision
import CoreImage
import CoreGraphics
import Darwin

// ---- Ajustes ------------------------------------------------------------------------

struct Ajustes {
    var espejo = false         // true si los ojos miran al lado contrario al que te mueves
    var invertirY = false      // true si miran hacia arriba cuando bajas la cabeza
    var gananciaX = 1.3        // >1: los ojos llegan al borde antes de que salgas del cuadro
    var gananciaY = 1.6
    var luzNormal = 30.0       // luz (0-100) desde la que la pantalla va a brillo completo
    var luzOscura = 6.0        // por debajo: brillo mínimo y "pieza oscura"
    var brilloMinimo = 35.0    // % del brillo con la pieza a oscuras
}

let RUTA_CONFIG = ProcessInfo.processInfo.environment["ROBOTITO_CONFIG"]
    ?? NSString(string: "~/Library/Application Support/Robotito/config.json").expandingTildeInPath
let PUERTO_ROBOTITO: UInt16 = 4210
let VER = CommandLine.arguments.dropFirst().contains("ver")

func hora() -> String {
    let f = DateFormatter()
    f.dateFormat = "HH:mm:ss"
    return f.string(from: Date())
}

func log(_ s: String) {
    print("\(hora()) \(s)")
    fflush(stdout)
}

func leerConfig() -> [String: Any] {
    guard let d = FileManager.default.contents(atPath: RUTA_CONFIG),
          let j = try? JSONSerialization.jsonObject(with: d) as? [String: Any] else { return [:] }
    return j
}

let config = leerConfig()
// Una llave que solo sirve para la visión (UDP, /reaccion, /e/durmiendo): quien capture sus
// paquetes no maneja lo demás (#4)
let llave = config["token_vision"] as? String ?? ""
if llave.count != 32 {
    print("Falta la llave de visión: bash mac/instalar-vision.sh (pide antes emparejar el Mac)")
    exit(1)
}
let cam = config["camara"] as? [String: Any] ?? [:]
let claveCam = cam["clave"] as? String ?? ""
if claveCam.isEmpty {
    print("Falta la cámara en \(RUTA_CONFIG):  \"camara\": {\"host\": \"robotito-cam.local\", \"clave\": \"...\"}")
    exit(1)
}
var ajustes = Ajustes()
if let v = config["vision"] as? [String: Any] {
    ajustes.espejo = v["espejo"] as? Bool ?? ajustes.espejo
    ajustes.invertirY = v["invertirY"] as? Bool ?? ajustes.invertirY
    ajustes.gananciaX = v["gananciaX"] as? Double ?? ajustes.gananciaX
    ajustes.gananciaY = v["gananciaY"] as? Double ?? ajustes.gananciaY
    ajustes.luzNormal = v["luzNormal"] as? Double ?? ajustes.luzNormal
    ajustes.luzOscura = v["luzOscura"] as? Double ?? ajustes.luzOscura
    ajustes.brilloMinimo = v["brilloMinimo"] as? Double ?? ajustes.brilloMinimo
}
let hostsCam = [cam["ip"] as? String, cam["host"] as? String, "robotito-cam.local"].compactMap { $0 }.filter { !$0.isEmpty }
// Dónde buscar a Robotito: la IP guardada, su nombre y robotito.local. Se relee de config.json
// cada vez que se resuelve, porque los avisos del Mac anotan ahí la IP nueva si le cambia. #2
func hostsRobotito() -> [String] {
    let c = leerConfig()
    return [c["ip"] as? String, c["host"] as? String, "robotito.local"].compactMap { $0 }.filter { !$0.isEmpty }
}

// ¿Responde Robotito en esta IP? Una IP guardada puede tenerla ahora otro aparato: antes de
// mandarle la llave (en cada paquete UDP y en las reacciones) se confirma con /hola, que no la
// pide. Es la misma regla de pedir() en robotito-notificaciones.py. #2
func esRobotito(_ ip: String) -> Bool {
    guard let url = URL(string: "http://\(ip)/hola") else { return false }
    var req = URLRequest(url: url)
    req.timeoutInterval = 3
    var si = false
    let listo = DispatchSemaphore(value: 0)
    URLSession.shared.dataTask(with: req) { d, _, _ in
        if let d = d, let j = try? JSONSerialization.jsonObject(with: d) as? [String: Any] { si = j["robotito"] as? Bool == true }
        listo.signal()
    }.resume()
    listo.wait()
    return si
}
let autorizacion = "Basic " + Data("robotito:\(claveCam)".utf8).base64EncodedString()

// ---- UDP a Robotito -----------------------------------------------------------------

final class Robotito {
    private let sock = socket(AF_INET, SOCK_DGRAM, 0)
    private var destino = sockaddr_in()
    private var listo = false
    private var resueltoEn = Date.distantPast
    private(set) var ip: String?   // la dirección confirmada, también para las reacciones

    private func resolver() {
        resueltoEn = Date()
        for h in hostsRobotito() {
            var pistas = addrinfo(ai_flags: 0, ai_family: AF_INET, ai_socktype: SOCK_DGRAM, ai_protocol: 0,
                                  ai_addrlen: 0, ai_canonname: nil, ai_addr: nil, ai_next: nil)
            var res: UnsafeMutablePointer<addrinfo>?
            let esIP = inet_pton(AF_INET, h, &destino.sin_addr) == 1
            if esIP && !esRobotito(h) { continue }   // un nombre ya lo confirma el mDNS
            if getaddrinfo(h, nil, &pistas, &res) == 0, let r = res {
                destino = r.pointee.ai_addr.withMemoryRebound(to: sockaddr_in.self, capacity: 1) { $0.pointee }
                destino.sin_port = PUERTO_ROBOTITO.bigEndian
                freeaddrinfo(res)
                ip = String(cString: inet_ntoa(destino.sin_addr))
                listo = true
                return
            }
        }
        listo = false
        ip = nil
    }

    // Para las reacciones: la dirección confirmada (la resuelve si hace falta).
    func direccion() -> String? {
        if !listo || Date().timeIntervalSince(resueltoEn) > 300 { resolver() }
        return listo ? ip : nil
    }

    // x, y en -1..1 (hacia dónde mirar); ambiente en %; oscuro = pieza a oscuras
    func enviar(cara: Bool, x: Double, y: Double, ambiente: Int, oscuro: Bool) {
        guard direccion() != nil else { return }  // se resuelve de nuevo cada 5 min, por si cambia la IP
        var p = [UInt8]("RBV1".utf8) + [UInt8](llave.utf8)
        func s8(_ v: Double) -> UInt8 { UInt8(bitPattern: Int8(max(-100, min(100, (v * 100).rounded())))) }
        p += [(cara ? 1 : 0) | (oscuro ? 2 : 0), s8(x), s8(y), UInt8(max(0, min(100, ambiente)))]
        var d = destino
        _ = withUnsafePointer(to: &d) { ptr in
            ptr.withMemoryRebound(to: sockaddr.self, capacity: 1) {
                sendto(sock, p, p.count, 0, $0, socklen_t(MemoryLayout<sockaddr_in>.size))
            }
        }
    }
}

// ---- Estado compartido ----------------------------------------------------------------

final class Estado {
    let cola = DispatchQueue(label: "estado")
    var x = 0.0, y = 0.0          // mirada suavizada
    var caraHasta = Date.distantPast
    var ambiente = 100
    var oscuro = false
    var ultimoEnvio = Date.distantPast
    var cuadros = 0, caras = 0
    var muestrasSonrisa = 0, sonrisasVistas = 0
    var ultimoJpeg: Data?
}

let estado = Estado()
let robotito = Robotito()
let colaVision = DispatchQueue(label: "vision", qos: .userInteractive)
var procesando = false   // solo en colaVision o al decidir si se procesa (ver alLlegarCuadro)
var contadorSonrisa = 0  // solo en colaVision
let detectorSonrisa = CIDetector(ofType: CIDetectorTypeFace, context: nil, options: [CIDetectorAccuracy: CIDetectorAccuracyHigh])
let candado = NSLock()

func enviarAhora() {
    let ahora = Date()
    let cara = ahora < estado.caraHasta
    robotito.enviar(cara: cara, x: estado.x, y: estado.y, ambiente: estado.ambiente, oscuro: estado.oscuro)
    estado.ultimoEnvio = ahora
}

// ---- Vision: dónde está la cara ---------------------------------------------------------

func analizar(_ jpeg: Data) {
    let pedido = VNDetectFaceRectanglesRequest()
    let h = VNImageRequestHandler(data: jpeg, options: [:])
    try? h.perform([pedido])
    let caras = pedido.results ?? []
    if let ruta = ProcessInfo.processInfo.environment["VISION_GUARDAR"] {   // diagnóstico
        try? jpeg.write(to: URL(fileURLWithPath: ruta))
        log("cuadro \(jpeg.count) bytes, caras: \(caras.count)")
    }
    // La más grande es la más cercana: esa es la que mira
    let cara = caras.max { $0.boundingBox.width * $0.boundingBox.height < $1.boundingBox.width * $1.boundingBox.height }
    // Sonrisa: Vision no la detecta; CoreImage sí (más lento: 1 de cada 3 cuadros con cara)
    var sonrisa: Bool? = nil
    contadorSonrisa += 1
    if cara != nil && contadorSonrisa % 3 == 0, let img = CIImage(data: jpeg) {
        let f = detectorSonrisa?.features(in: img, options: [CIDetectorSmile: true]) ?? []
        sonrisa = (f.compactMap { $0 as? CIFaceFeature }.max { $0.bounds.width < $1.bounds.width })?.hasSmile
    }
    estado.cola.sync {
        estado.cuadros += 1
        estado.ultimoJpeg = jpeg
        if let s = sonrisa { estado.muestrasSonrisa += 1; if s { estado.sonrisasVistas += 1 } }
        if let c = cara {
            comportamientos.observar(Observacion(
                cx: Double(c.boundingBox.midX), cy: Double(c.boundingBox.midY), tam: Double(c.boundingBox.width),
                yaw: c.yaw?.doubleValue, pitch: c.pitch?.doubleValue, sonrisa: sonrisa))
        } else {
            comportamientos.observar(nil)
        }
        if let c = cara {
            estado.caras += 1
            let cx = Double(c.boundingBox.midX), cy = Double(c.boundingBox.midY)  // 0..1, origen abajo a la izquierda
            // Robotito te mira de frente: si estás a la izquierda de la imagen (su izquierda),
            // sus ojos deben irse hacia la derecha de la pantalla (vista de frente).
            var nx = (0.5 - cx) * 2 * ajustes.gananciaX
            var ny = (0.5 - cy) * 2 * ajustes.gananciaY       // más arriba en la imagen → mirar arriba (y < 0)
            if ajustes.espejo { nx = -nx }
            if ajustes.invertirY { ny = -ny }
            nx = max(-1, min(1, nx)); ny = max(-1, min(1, ny))
            let nueva = Date() >= estado.caraHasta
            let k = nueva ? 1.0 : 0.55                          // suaviza el temblor de la detección
            estado.x += (nx - estado.x) * k
            estado.y += (ny - estado.y) * k
            estado.caraHasta = Date().addingTimeInterval(0.6)
            if VER { log(String(format: "cara  x=%+.2f y=%+.2f  (tamaño %.0f%%)", estado.x, estado.y, c.boundingBox.width * 100)) }
            if Date().timeIntervalSince(estado.ultimoEnvio) > 0.06 { enviarAhora() }  // ~15 por segundo
        }
    }
}

func alLlegarCuadro(_ jpeg: Data) {
    candado.lock()
    if procesando { candado.unlock(); return }   // si Vision va atrasado, se salta este cuadro
    procesando = true
    candado.unlock()
    colaVision.async {
        analizar(jpeg)
        candado.lock(); procesando = false; candado.unlock()
    }
}

// ---- Video MJPEG de la cámara -------------------------------------------------------------

final class LectorVideo: NSObject, URLSessionDataDelegate {
    private var buffer = Data()
    private var sesion: URLSession!
    private var indiceHost = 0
    private var conectado = false

    func conectar() {
        let host = hostsCam[indiceHost % hostsCam.count]
        var req = URLRequest(url: URL(string: "http://\(host):81/stream")!)
        req.setValue(autorizacion, forHTTPHeaderField: "Authorization")
        req.timeoutInterval = 10
        let cfg = URLSessionConfiguration.ephemeral
        cfg.timeoutIntervalForRequest = 10
        cfg.timeoutIntervalForResource = .infinity
        sesion = URLSession(configuration: cfg, delegate: self, delegateQueue: nil)
        buffer.removeAll()
        conectado = false
        sesion.dataTask(with: req).resume()
    }

    func urlSession(_ s: URLSession, dataTask: URLSessionDataTask, didReceive r: URLResponse,
                    completionHandler: @escaping (URLSession.ResponseDisposition) -> Void) {
        let codigo = (r as? HTTPURLResponse)?.statusCode ?? 0
        if codigo == 401 { log("✗ La cámara no acepta la clave guardada en config.json"); }
        // (con video MJPEG, URLSession llama aquí una vez por cuadro)
        if codigo == 200 && !conectado { log("Viendo el video de \(r.url?.host ?? "la cámara")"); conectado = true }
        completionHandler(codigo == 200 ? .allow : .cancel)
    }

    func urlSession(_ s: URLSession, dataTask: URLSessionDataTask, didReceive d: Data) {
        buffer.append(d)
        // Cada cuadro es un JPEG completo: de FF D8 a FF D9. Se queda con el último entero.
        var ultimo: Data?
        while let ini = buffer.firstRange(of: Data([0xFF, 0xD8])),
              let fin = buffer.firstRange(of: Data([0xFF, 0xD9]), in: ini.upperBound..<buffer.endIndex) {
            ultimo = buffer.subdata(in: ini.lowerBound..<fin.upperBound)
            buffer.removeSubrange(buffer.startIndex..<fin.upperBound)
        }
        if buffer.count > 2_000_000 { buffer.removeAll() }   // basura: empieza de nuevo
        if let j = ultimo { alLlegarCuadro(j) }
    }

    func urlSession(_ s: URLSession, task: URLSessionTask, didCompleteWithError e: Error?) {
        if !conectado { indiceHost += 1 }   // prueba el otro nombre/IP
        log("Se cortó el video (\(e?.localizedDescription ?? "fin")); reintento en 3 s")
        s.invalidateAndCancel()
        DispatchQueue.global().asyncAfter(deadline: .now() + 3) { self.conectar() }
    }
}

// ---- Luz de la pieza (la mide la cámara) ---------------------------------------------------

func revisarLuz() {
    let host = hostsCam[0]
    var req = URLRequest(url: URL(string: "http://\(host)/estado")!)
    req.setValue(autorizacion, forHTTPHeaderField: "Authorization")
    req.timeoutInterval = 4
    URLSession.shared.dataTask(with: req) { d, _, _ in
        guard let d = d, let j = try? JSONSerialization.jsonObject(with: d) as? [String: Any],
              let luz = j["luz"] as? Double, luz >= 0 else { return }
        estado.cola.sync {
            let a = ajustes
            let f = max(0, min(1, (luz - a.luzOscura) / (a.luzNormal - a.luzOscura)))
            estado.ambiente = Int((a.brilloMinimo + (100 - a.brilloMinimo) * f).rounded())
            // con margen, para que no titile justo en el límite
            if estado.oscuro { estado.oscuro = luz < a.luzOscura + 4 } else { estado.oscuro = luz < a.luzOscura }
            if VER { log("luz \(Int(luz)) → brillo \(estado.ambiente)%\(estado.oscuro ? " (oscuro)" : "")") }
        }
    }.resume()
}


// ---- Comportamientos (etapas 2 a 5) ---------------------------------------------------------

struct Observacion {
    let cx, cy, tam: Double        // centro y ancho de la cara (0..1; y desde abajo)
    let yaw, pitch: Double?        // giro de la cabeza en radianes (0 = de frente a la cámara)
    let sonrisa: Bool?             // nil = no se revisó en este cuadro
}

struct OpcionesComportamiento {
    var saludo = true, timido = true, sonrisa = true, animo = true
    var pausas = true, postura = true, guardian = true
    var minutosSentado = 50.0      // aviso de pausa
    var webhookGuardian = ""       // URL de un webhook de Make (opcional)
}

var opciones = OpcionesComportamiento()
if let c = config["comportamientos"] as? [String: Any] {
    opciones.saludo = c["saludo"] as? Bool ?? true
    opciones.timido = c["timido"] as? Bool ?? true
    opciones.sonrisa = c["sonrisa"] as? Bool ?? true
    opciones.animo = c["animo"] as? Bool ?? true
    opciones.pausas = c["pausas"] as? Bool ?? true
    opciones.postura = c["postura"] as? Bool ?? true
    opciones.guardian = c["guardian"] as? Bool ?? true
    opciones.minutosSentado = c["minutosSentado"] as? Double ?? 50
    opciones.webhookGuardian = c["webhookGuardian"] as? String ?? ""
}

let CARPETA = (RUTA_CONFIG as NSString).deletingLastPathComponent
let CARPETA_GUARDIAN = CARPETA + "/guardian"

func pantallaBloqueada() -> Bool {
    guard let d = CGSessionCopyCurrentDictionary() as? [String: Any] else { return false }
    return d["CGSSessionScreenIsLocked"] as? Bool ?? false
}

// Pide una reacción a Robotito. listo(true) si la hizo; false si estaba ocupado o no respondió.
func pedirReaccion(_ params: [String: String], ruta: String = "/reaccion", listo: ((Bool) -> Void)? = nil) {
    dispatchPrecondition(condition: .onQueue(estado.cola))   // como Robotito.enviar: todo en estado.cola
    guard let ip = robotito.direccion() else {
        log("   Robotito no hizo \(ruta) \(params["e"] ?? ""): no lo encuentro"); listo?(false); return
    }
    var c = URLComponents()
    c.scheme = "http"
    c.host = ip
    c.path = ruta
    c.queryItems = params.map { URLQueryItem(name: $0.key, value: $0.value) }
    guard let url = c.url else { listo?(false); return }
    var req = URLRequest(url: url)
    req.setValue(llave, forHTTPHeaderField: "X-Robotito-Token")
    req.timeoutInterval = 5
    URLSession.shared.dataTask(with: req) { _, r, e in
        let codigo = (r as? HTTPURLResponse)?.statusCode ?? 0
        if codigo != 200 { log("   Robotito no hizo \(ruta) \(params["e"] ?? ""): " + (codigo == 409 ? "ocupado (409)" : codigo == 0 ? (e?.localizedDescription ?? "sin respuesta") : "código \(codigo)")) }
        listo?(codigo == 200)
    }.resume()
}

final class Comportamientos {
    // Todo corre en estado.cola
    let inicio = Date()
    var ultimaCara = Date.distantPast         // último cuadro con cara
    var caraDesde: Date?                      // desde cuándo la ve sin cortes (cortes < 2 s no cuentan)
    var ausenteDesde: Date? = Date()          // sin cara desde (al arrancar: "recién", así no saluda al tiro)
    var saludado = true
    var despedido = true
    var sentadoDesde: Date?                   // se reinicia si te vas 3 min o más
    var proximaPausa: Date?

    // árbitro
    var ultimaReaccion = Date.distantPast
    var enfriamiento: [String: Date] = [:]
    var enCurso = false

    // tímido
    var noFrontalUltimo = Date.distantPast
    var frontalDesde: Date?

    // sonrisa y ánimo
    var sonrisas: [Date] = []
    var ultimaSonrisa = Date()
    var sonrisasHoy = 0                    // sonrisas devueltas hoy: a la tercera se enamora
    var diaSonrisas = Calendar.current.startOfDay(for: Date())
    var revisandoAnimo = false

    // postura
    var baseCy: Double?, baseTam: Double?
    var muestrasBase = 0
    var encorvadoDesde: Date?

    // guardián
    var armado = false
    var sospechaDesde: Date?
    var alarmado = false

    // Reacción con prioridad (menor = más importante), espera propia y espera mínima entre todas
    func reaccionar(_ nombre: String, _ params: [String: String], espera: TimeInterval,
                    forzar: Bool = false, despues: (() -> Void)? = nil) {
        let ahora = Date()
        if enCurso && !forzar { return }
        if !forzar && ahora.timeIntervalSince(ultimaReaccion) < 20 { return }
        if let e = enfriamiento[nombre], ahora < e { return }
        enCurso = true
        var p = params
        if forzar { p["f"] = "1" }
        pedirReaccion(p) { ok in
            estado.cola.async {
                self.enCurso = false
                if ok {
                    self.ultimaReaccion = Date()
                    self.enfriamiento[nombre] = Date().addingTimeInterval(espera)
                    log("→ reacción: \(nombre)")
                    despues?()
                } else {
                    // ocupado (alerta, chiste, noche) o sin respuesta: se reintenta en 30 s
                    self.enfriamiento[nombre] = Date().addingTimeInterval(30)
                }
            }
        }
    }

    func observar(_ o: Observacion?) {
        let ahora = Date()
        if let o = o {
            if caraDesde == nil || ahora.timeIntervalSince(ultimaCara) > 2 { caraDesde = ahora }
            ultimaCara = ahora
            if let a = ausenteDesde {
                let fuera = ahora.timeIntervalSince(a)
                if fuera >= 180 { saludado = false; sentadoDesde = nil }
                ausenteDesde = nil
            }
            if sentadoDesde == nil { sentadoDesde = ahora; proximaPausa = ahora.addingTimeInterval(opciones.minutosSentado * 60) }
            despedido = false
            timido(o, ahora)
            sonrisa(o, ahora)
            postura(o, ahora)
        }
        // lo demás se revisa en tic(), una vez por segundo
    }

    func tic() {
        let ahora = Date()
        let presente = ahora.timeIntervalSince(ultimaCara) < 2
        let estable = presente && (caraDesde.map { ahora.timeIntervalSince($0) } ?? 0) >= 3
        if !presente && ausenteDesde == nil { ausenteDesde = ultimaCara; caraDesde = nil; frontalDesde = nil; encorvadoDesde = nil }
        let fuera = ausenteDesde.map { ahora.timeIntervalSince($0) } ?? 0

        // ---- 8 · Guardián: si no estás y aparece una cara con el Mac bloqueado ----
        if opciones.guardian {
            if fuera >= 120 && !alarmado { armado = true }
            if armado && presente {
                if !pantallaBloqueada() {
                    armado = false; sospechaDesde = nil          // desbloqueaste el Mac: eres tú
                } else if sospechaDesde == nil {
                    sospechaDesde = ahora
                    log("guardián: alguien llegó y el Mac sigue bloqueado; espero 30 s")
                } else if ahora.timeIntervalSince(sospechaDesde!) >= 30 {
                    alarma()
                }
            }
            if alarmado && !pantallaBloqueada() { alarmado = false }   // volviste: se rearma la próxima vez
        }
        let sospechoso = armado && sospechaDesde != nil

        // ---- 2 · Saludo y despedida ----
        if opciones.saludo {
            if estable && !saludado && !sospechoso {
                let frases = ["¡Hola de nuevo!", "¡Volviste!", "¡Hola! Te estaba esperando", "¡Qué bueno verte!"]
                reaccionar("saludo", ["e": "emocionado", "ms": "3500", "t": frases.randomElement()!], espera: 60) {
                    self.saludado = true
                }
            }
            if !presente && !despedido && fuera >= 90, let s = sentadoDesde, ultimaCara.timeIntervalSince(s) >= 300 {
                despedido = true
                reaccionar("despedida", ["e": "guino", "ms": "2500", "t": "¡Chao!"], espera: 60) {
                    // y se duerme (despierta solo cuando te vuelve a ver); en estado.cola, o se cae (#75)
                    estado.cola.asyncAfter(deadline: .now() + 4) {
                        pedirReaccion([:], ruta: "/e/durmiendo")
                    }
                }
            }
        }

        // ---- 9 · Pausas activas ----
        if opciones.pausas, presente, let p = proximaPausa, ahora >= p, let s = sentadoDesde {
            let min = Int(ahora.timeIntervalSince(s) / 60)
            reaccionar("pausa", ["e": "cansado", "ms": "6000", "t": "Llevas \(min) min sentado. ¡Estírate!"], espera: 600) {
                self.proximaPausa = Date().addingTimeInterval(20 * 60)   // si sigues sentado, otra vez en 20 min
            }
        }

        // ---- 3 · Ánimo: mucho rato sin sonreír → gemma4 mira la foto ----
        if opciones.animo && estable && !revisandoAnimo && ahora.timeIntervalSince(ultimaSonrisa) > 20 * 60,
           (enfriamiento["animo"] ?? .distantPast) < ahora, let jpeg = estado.ultimoJpeg {
            revisandoAnimo = true
            enfriamiento["animo"] = ahora.addingTimeInterval(20 * 60)   // no preguntar de nuevo por 20 min
            revisarAnimo(jpeg)
        }
    }

    // ---- 12 · Tímido: lo miras de frente 3 s después de haber estado mirando a otro lado ----
    func timido(_ o: Observacion, _ ahora: Date) {
        guard opciones.timido, let yaw = o.yaw else { return }
        let frontal = abs(yaw) < 0.2 && abs(o.pitch ?? 0) < 0.3
        if !frontal { noFrontalUltimo = ahora; frontalDesde = nil; return }
        if frontalDesde == nil { frontalDesde = ahora }
        let giraste = frontalDesde!.timeIntervalSince(noFrontalUltimo) < 10   // te giraste hacia él
        if giraste && ahora.timeIntervalSince(frontalDesde!) >= 3 {
            let lado = Bool.random() ? "0.9" : "-0.9"
            reaccionar("timido", ["e": "timido", "ms": "3000", "mx": lado, "my": "0.6", "mms": "2500", "pausa": "3500"],
                       espera: 15 * 60)
            frontalDesde = nil
        }
    }

    // ---- 3 · Espejo de sonrisas ----
    func sonrisa(_ o: Observacion, _ ahora: Date) {
        guard let s = o.sonrisa else { return }
        // Un "no" suelto no corta la sonrisa (el detector parpadea); 2 s sin un "sí" sí la corta
        if let u = sonrisas.last, ahora.timeIntervalSince(u) > 2 { sonrisas.removeAll() }
        if !s { return }
        sonrisas.append(ahora)
        ultimaSonrisa = ahora
        // 1,5 s sonriendo (varias muestras seguidas) → sonríe de vuelta
        if opciones.sonrisa, sonrisas.count >= 3, let p = sonrisas.first, ahora.timeIntervalSince(p) >= 1.5 {
            let hoy = Calendar.current.startOfDay(for: ahora)
            if hoy != diaSonrisas { diaSonrisas = hoy; sonrisasHoy = 0 }
            if sonrisasHoy == 2 {
                reaccionar("sonrisa", ["e": "enamorado", "ms": "4000", "t": "Me encanta tu sonrisa"], espera: 10 * 60) {
                    self.sonrisasHoy += 1
                }
            } else {
                reaccionar("sonrisa", ["e": "feliz", "ms": "3000"], espera: 10 * 60) { self.sonrisasHoy += 1 }
            }
            sonrisas.removeAll()
        }
    }

    // ---- 9 · Postura: la cabeza más abajo o más cerca de lo normal por más de 1 minuto ----
    func postura(_ o: Observacion, _ ahora: Date) {
        guard opciones.postura else { return }
        guard let bcy = baseCy, let btam = baseTam, muestrasBase > 300 else {
            // aprende tu posición normal (~30 s de muestras)
            baseCy = baseCy.map { $0 + (o.cy - $0) * 0.02 } ?? o.cy
            baseTam = baseTam.map { $0 + (o.tam - $0) * 0.02 } ?? o.tam
            muestrasBase += 1
            return
        }
        let encorvado = o.cy < bcy - 0.10 || o.tam > btam * 1.3
        if !encorvado {
            encorvadoDesde = nil
            // la posición normal se adapta despacio (si cambias de silla o mueves la cámara)
            baseCy = bcy + (o.cy - bcy) * 0.0005
            baseTam = btam + (o.tam - btam) * 0.0005
            return
        }
        if encorvadoDesde == nil { encorvadoDesde = ahora }
        if ahora.timeIntervalSince(encorvadoDesde!) >= 60 {
            let t = o.tam > btam * 1.3 ? "Estás muy cerca de la pantalla" : "¡Endereza la espalda!"
            reaccionar("postura", ["e": "preocupado", "ms": "4000", "t": t], espera: 20 * 60)
            encorvadoDesde = nil
        }
    }

    func revisarAnimo(_ jpeg: Data) {
        let cuerpo: [String: Any] = [
            "model": "gemma4", "stream": false, "think": false, "keep_alive": "1m",
            "format": ["type": "object", "required": ["estado"],
                       "properties": ["estado": ["type": "string",
                                                 "enum": ["contento", "neutral", "concentrado", "cansado", "triste"]]]],
            "messages": [["role": "user",
                          "content": "Mira la cara de la persona en esta foto. ¿Cómo se ve? Elige solo un estado.",
                          "images": [jpeg.base64EncodedString()]]],
        ]
        var req = URLRequest(url: URL(string: "http://localhost:11434/api/chat")!)
        req.httpMethod = "POST"
        req.setValue("application/json", forHTTPHeaderField: "Content-Type")
        req.httpBody = try? JSONSerialization.data(withJSONObject: cuerpo)
        req.timeoutInterval = 120
        URLSession.shared.dataTask(with: req) { d, _, _ in
            var animo = ""
            if let d = d, let j = try? JSONSerialization.jsonObject(with: d) as? [String: Any],
               let m = j["message"] as? [String: Any], let c = m["content"] as? String,
               let e = try? JSONSerialization.jsonObject(with: Data(c.utf8)) as? [String: Any] {
                animo = e["estado"] as? String ?? ""
            }
            estado.cola.async {
                self.revisandoAnimo = false
                log("ánimo (gemma4): \(animo.isEmpty ? "sin respuesta (¿Ollama abierto?)" : animo)")
                guard animo == "triste" || animo == "cansado" else { return }
                self.reaccionar("animo", ["e": "triste", "ms": "2500", "t": "Te veo \(animo). ¿Un chiste?"], espera: 40 * 60) {
                    contarChiste()
                }
            }
        }.resume()
    }

    func alarma() {
        alarmado = true
        armado = false
        sospechaDesde = nil
        log("⚠️ guardián: alguien en tu escritorio con el Mac bloqueado")
        reaccionar("guardian", ["e": "furioso", "ms": "15000", "t": "¡Alto! Le avisé a mi dueño"], espera: 300, forzar: true)
        guard let jpeg = estado.ultimoJpeg else { return }
        // Foto guardada solo en el Mac; se borran solas a los 7 días
        let fm = FileManager.default
        try? fm.createDirectory(atPath: CARPETA_GUARDIAN, withIntermediateDirectories: true)
        let f = DateFormatter(); f.dateFormat = "yyyy-MM-dd_HH-mm-ss"
        let ruta = CARPETA_GUARDIAN + "/\(f.string(from: Date())).jpg"
        fm.createFile(atPath: ruta, contents: jpeg, attributes: [.posixPermissions: 0o600])
        for a in (try? fm.contentsOfDirectory(atPath: CARPETA_GUARDIAN)) ?? [] {
            let p = CARPETA_GUARDIAN + "/" + a
            if let fecha = (try? fm.attributesOfItem(atPath: p))?[.creationDate] as? Date,
               Date().timeIntervalSince(fecha) > 7 * 86400 { try? fm.removeItem(atPath: p) }
        }
        if let url = URL(string: opciones.webhookGuardian), opciones.webhookGuardian.hasPrefix("https://") {
            var req = URLRequest(url: url)
            req.httpMethod = "POST"
            req.setValue("application/json", forHTTPHeaderField: "Content-Type")
            req.httpBody = try? JSONSerialization.data(withJSONObject: [
                "evento": "guardian", "mensaje": "Alguien está en tu escritorio y el Mac está bloqueado",
                "hora": ISO8601DateFormatter().string(from: Date()), "foto_jpeg_base64": jpeg.base64EncodedString()])
            URLSession.shared.dataTask(with: req) { _, r, e in
                log("guardián: aviso a Make → \((r as? HTTPURLResponse)?.statusCode.description ?? e?.localizedDescription ?? "?")")
            }.resume()
        }
    }
}

// Reusa los chistes de robotito-notificaciones.py (el instalado o el del repositorio)
func contarChiste() {
    let rutas = [CARPETA + "/robotito-notificaciones.py",
                 (CommandLine.arguments[0] as NSString).deletingLastPathComponent + "/robotito-notificaciones.py"]
    guard let py = rutas.first(where: { FileManager.default.fileExists(atPath: $0) }) else { return }
    let p = Process()
    p.executableURL = URL(fileURLWithPath: "/usr/bin/python3")
    p.arguments = [py, "chiste"]
    p.standardOutput = FileHandle.nullDevice
    p.standardError = FileHandle.nullDevice
    try? p.run()
}

let comportamientos = Comportamientos()

// ---- Arranque ---------------------------------------------------------------------------

signal(SIGPIPE, SIG_IGN)
log("robotito-vision: cámara \(hostsCam.first!) → Robotito \(hostsRobotito().first!) (UDP \(PUERTO_ROBOTITO))")
let lector = LectorVideo()
lector.conectar()
revisarLuz()

// Sin cara también se avisa 2 veces por segundo: así Robotito sabe que la cámara está activa
let pulso = DispatchSource.makeTimerSource(queue: estado.cola)
pulso.schedule(deadline: .now() + 0.5, repeating: 0.5)
pulso.setEventHandler {
    if Date().timeIntervalSince(estado.ultimoEnvio) >= 0.45 { enviarAhora() }
}
pulso.resume()

let relojLuz = DispatchSource.makeTimerSource(queue: .global())
relojLuz.schedule(deadline: .now() + 5, repeating: 5)
relojLuz.setEventHandler { revisarLuz() }
relojLuz.resume()

let relojComportamientos = DispatchSource.makeTimerSource(queue: estado.cola)
relojComportamientos.schedule(deadline: .now() + 1, repeating: 1)
relojComportamientos.setEventHandler { comportamientos.tic() }
relojComportamientos.resume()

let relojResumen = DispatchSource.makeTimerSource(queue: estado.cola)
relojResumen.schedule(deadline: .now() + 60, repeating: 60)
relojResumen.setEventHandler {
    log("último minuto: \(estado.cuadros) cuadros analizados, cara en \(estado.caras), sonrisa en \(estado.sonrisasVistas) de \(estado.muestrasSonrisa) revisiones")
    estado.muestrasSonrisa = 0; estado.sonrisasVistas = 0
    estado.cuadros = 0; estado.caras = 0
}
relojResumen.resume()

dispatchMain()
