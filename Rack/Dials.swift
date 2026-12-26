import SwiftUI

// Dial designs, chosen separately for each rack module.
//   Rack          this app's own knobs, one finish per module
//   Modular       the silver cap from Vektur Modular
//   the other 11  the dials offered in Vektur Drum (Settings, Appearance), which began in Vektur Drum, Vocal and Vortex
// All are Dream Music Temple's own designs, redrawn here as vectors. Differences from the originals, on purpose:
//   the lit part starts at the centre for two-way controls; the Scientific dial has no 0 to 100 numerals, because the
//   values here are in dB, Hz and ms; the Blueprint dial has a blue face so that it can be read on brushed metal.

enum DialStyle: String, CaseIterable, Identifiable {
    case rack, modular, classic, machined, chrome, wood, mecha, porcelain, blueprint, interstellar, aqua, scientific, holo
    var id: String { rawValue }
    var name: String {
        switch self {
        case .rack: "Rack"; case .modular: "Silver cap"; case .classic: "Classic"; case .machined: "Machined"; case .chrome: "Chrome"; case .wood: "Wood"
        case .mecha: "Mecha"; case .porcelain: "Porcelain"; case .blueprint: "Blueprint"; case .interstellar: "Interstellar"; case .aqua: "Aqua"
        case .scientific: "Scientific"; case .holo: "Holo ring"
        }
    }
    var origin: String {
        switch self {
        case .rack: "Mastering"; case .modular: "Vektur Modular"; case .classic: "Vektur Drum"
        case .machined, .chrome, .wood, .mecha, .porcelain, .blueprint: "Vektur Vocal"
        case .interstellar, .aqua, .scientific, .holo: "Vektur Vortex"
        }
    }
}

/// The rack modules that have dials.
enum DialModule: String, CaseIterable, Identifiable {
    case mastering, vocal, choir, reverb, dynamics
    var id: String { rawValue }
    var name: String { rawValue.capitalized }
    var style: ModuleStyle {
        switch self { case .mastering: .mastering; case .vocal: .vocal; case .choir: .choir; case .reverb: .reverb; case .dynamics: .dynamics }
    }
}

/// Saved on this device, not in the project: it changes how the rack looks and never how it sounds.
/// The app and the plug-in each keep their own choice.
@MainActor final class DialChoices: ObservableObject {
    static let shared = DialChoices()
    private static let key = "dials"
    @Published private(set) var map: [DialModule: DialStyle]
    private init() {
        var m: [DialModule: DialStyle] = [:]
        for (k, v) in UserDefaults.standard.dictionary(forKey: Self.key) ?? [:] { if let a = DialModule(rawValue: k), let b = (v as? String).flatMap(DialStyle.init(rawValue:)) { m[a] = b } }
        map = m
    }
    subscript(_ m: DialModule) -> DialStyle { map[m] ?? .rack }
    func set(_ s: DialStyle, for modules: [DialModule]) {
        var m = map
        for k in modules { m[k] = s == .rack ? nil : s }
        map = m
        UserDefaults.standard.set(Dictionary(uniqueKeysWithValues: m.map { ($0.key.rawValue, $0.value.rawValue) }), forKey: Self.key)
    }
}

private struct DialsKey: EnvironmentKey { static let defaultValue: [DialModule: DialStyle] = [:] }
private struct OpenDialsKey: EnvironmentKey { static let defaultValue: @MainActor @Sendable (DialModule) -> Void = { _ in } }
extension EnvironmentValues {
    var dials: [DialModule: DialStyle] { get { self[DialsKey.self] } set { self[DialsKey.self] = newValue } }
    var openDials: @MainActor @Sendable (DialModule) -> Void { get { self[OpenDialsKey.self] } set { self[OpenDialsKey.self] = newValue } }
}

/// The key on a module's front that opens its dial choices.
struct DialKey: View {
    let module: DialModule
    @Environment(\.u) private var u
    @Environment(\.openDials) private var open
    var body: some View {
        Button { open(module) } label: {
            Canvas { c, s in
                let r = s.width / 2 - 1.5, m = CGPoint(x: s.width / 2, y: s.height / 2), ink = GraphicsContext.Shading.color(Color(white: 0.88))
                var ring = Path(); ring.addArc(center: m, radius: r, startAngle: .degrees(135), endAngle: .degrees(405), clockwise: false)
                c.stroke(ring, with: ink, style: StrokeStyle(lineWidth: 1.8, lineCap: .round))
                c.fill(Path(ellipseIn: CGRect(x: m.x - r * 0.56, y: m.y - r * 0.56, width: r * 1.12, height: r * 1.12)), with: ink)
                var p = Path(); p.move(to: m); p.addLine(to: CGPoint(x: m.x + r * 0.5, y: m.y - r * 0.5)); c.stroke(p, with: .color(.black), lineWidth: 1.8)
            }
            .frame(width: 18 * u, height: 18 * u).frame(width: max(38 * u, 34), height: max(30 * u, 30))
        }
        .buttonStyle(KeycapStyle(lit: nil)).accessibilityLabel("Choose \(module.name) dials")
    }
}

// MARK: - The dial

/// One dial, without its legend or value. `size` is the nominal knob size; drawing reaches a little outside it.
struct DialFace: View {
    let kind: DialStyle
    let position: Double
    let bipolar: Bool
    let size: CGFloat
    let active: Bool
    @Environment(\.style) private var style
    var body: some View {
        if kind == .rack { RackDial(p: position, bipolar: bipolar, d: size, active: active) } else {
            let design = kind, p = min(1, max(0, position)), light = style.accent, held = active
            let lo = bipolar ? min(p, 0.5) : 0, hi = bipolar ? max(p, 0.5) : p
            Canvas { c, s in DialDraw.draw(design, &c, s.width, p, lo, hi, light, held) }.frame(width: size * 1.36, height: size * 1.36).allowsHitTesting(false)
        }
    }
}

/// The rack's own knob: a rendered metal body in the module's finish.
struct RackDial: View {
    let p: Double, bipolar: Bool, d: CGFloat, active: Bool
    @Environment(\.u) private var u
    @Environment(\.style) private var style
    var body: some View {
        ZStack {
            Ticks().stroke(.white.opacity(0.55), lineWidth: 1.3 * u).frame(width: d * 1.16, height: d * 1.16)
            Circle().trim(from: 0.125, to: 0.875).stroke(.black.opacity(0.7), style: StrokeStyle(lineWidth: 4.5 * u)).rotationEffect(.degrees(90)).frame(width: d, height: d)
            arc.stroke(style.accent, style: StrokeStyle(lineWidth: 3.2 * u, lineCap: .round)).frame(width: d, height: d).shadow(color: style.glow.opacity(0.9), radius: active ? 6 * u : 3 * u)
            Image(style.knob).resizable().frame(width: d * 1.12, height: d * 1.12)
            Capsule().fill(style.pointer).frame(width: 3.4 * u, height: d * 0.2).shadow(color: .black.opacity(0.5), radius: 1).offset(y: -d * 0.245).rotationEffect(.degrees(-135 + 270 * p))
        }
    }
    private var arc: some Shape { let a = bipolar ? 0.5 : 0, lo = min(a, p), hi = max(a, p); return Circle().trim(from: 0.125 + 0.75 * lo, to: 0.125 + 0.75 * max(hi, lo + 0.004)).rotation(.degrees(90)) }
    private struct Ticks: Shape {
        func path(in r: CGRect) -> Path {
            var p = Path(); let c = CGPoint(x: r.midX, y: r.midY), R = r.width / 2
            for i in 0...10 { let a = (-225 + 27 * Double(i)) * .pi / 180, k = i % 5 == 0 ? 0.90 : 0.94; p.move(to: CGPoint(x: c.x + R * k * cos(a), y: c.y + R * k * sin(a))); p.addLine(to: CGPoint(x: c.x + R * cos(a), y: c.y + R * sin(a))) }
            return p
        }
    }
}

/// Drawing code. Angles run clockwise from 3 o'clock; a dial turns 270 degrees from A0.
enum DialDraw {
    typealias GC = GraphicsContext
    static let A0 = 0.75 * Double.pi, SW = 1.5 * Double.pi, TAU = 2 * Double.pi

    static func draw(_ k: DialStyle, _ ctx: inout GC, _ frame: Double, _ t: Double, _ lo: Double, _ hi: Double, _ light: Color, _ active: Bool) {
        let nominal = frame / 1.36
        var c = ctx
        switch k {
        case .rack: break
        case .machined, .chrome, .wood, .mecha, .porcelain, .blueprint:      // drawn in a 66-unit box
            let s = nominal * 1.28 / 66, off = (frame - 66 * s) / 2
            c.translateBy(x: off, y: off); c.scaleBy(x: s, y: s)
            solid(k, &c, t, lo, hi, light)
        default:
            let w = nominal * (k == .classic ? 1.06 : 1.16), off = (frame - w) / 2
            c.translateBy(x: off, y: off)
            switch k {
            case .classic: classic(&c, w, t, lo, hi, light)
            case .modular: silver(&c, w, t, lo, hi, light)
            case .interstellar: interstellar(&c, w, t, lo, hi, light, active)
            case .aqua: aqua(&c, w, t, lo, hi, light, active)
            case .scientific: scientific(&c, w, t, lo, hi, light)
            default: holo(&c, w, t, lo, hi, light)
            }
        }
    }

    // helpers
    static func hex(_ v: UInt32, _ a: Double = 1) -> Color { Color(red: Double((v >> 16) & 255) / 255, green: Double((v >> 8) & 255) / 255, blue: Double(v & 255) / 255).opacity(a) }
    static func hash(_ n: Double) -> Double { let x = sin(n * 127.1 + 311.7) * 43758.5453; return x - x.rounded(.down) }
    static func circle(_ c: CGPoint, _ r: Double) -> Path { Path(ellipseIn: CGRect(x: c.x - r, y: c.y - r, width: r * 2, height: r * 2)) }
    static func pt(_ c: CGPoint, _ a: Double, _ r: Double) -> CGPoint { CGPoint(x: c.x + cos(a) * r, y: c.y + sin(a) * r) }
    static func arc(_ c: CGPoint, _ r: Double, _ a0: Double, _ a1: Double) -> Path { var p = Path(); p.addArc(center: c, radius: r, startAngle: .radians(a0), endAngle: .radians(max(a1, a0 + 0.02)), clockwise: false); return p }
    static func line(_ a: CGPoint, _ b: CGPoint) -> Path { var p = Path(); p.move(to: a); p.addLine(to: b); return p }
    static func shadowed(_ ctx: inout GC, _ w: Double, _ alpha: Double, _ body: (inout GC) -> Void) { ctx.drawLayer { l in l.addFilter(.shadow(color: .black.opacity(alpha), radius: w * 0.045, x: 0, y: w * 0.032)); body(&l) } }
    static func glowing(_ ctx: inout GC, _ color: Color, _ radius: Double, _ body: (inout GC) -> Void) { ctx.drawLayer { l in l.addFilter(.shadow(color: color, radius: radius)); body(&l) } }
    static func vertical(_ colors: [Color], _ c: CGPoint, _ r: Double) -> GC.Shading { .linearGradient(Gradient(colors: colors), startPoint: CGPoint(x: c.x, y: c.y - r), endPoint: CGPoint(x: c.x, y: c.y + r)) }
    static func topLight(_ c: CGPoint, _ r: Double, _ a: Double) -> GC.Shading { .linearGradient(Gradient(colors: [.white.opacity(a), .white.opacity(a * 0.15), .white.opacity(0)]), startPoint: CGPoint(x: c.x, y: c.y - r), endPoint: CGPoint(x: c.x, y: c.y + r * 0.6)) }
    /// Radial gradient placed as a fraction of the circle's box, as in the SVG originals.
    static func radial(_ stops: [Gradient.Stop], _ c: CGPoint, _ r: Double, _ x: Double, _ y: Double, _ reach: Double) -> GC.Shading {
        .radialGradient(Gradient(stops: stops), center: CGPoint(x: c.x + (x - 0.5) * 2 * r, y: c.y + (y - 0.5) * 2 * r), startRadius: 0, endRadius: reach * 2 * r)
    }
    static func stop(_ c: Color, _ l: Double) -> Gradient.Stop { Gradient.Stop(color: c, location: l) }

    // MARK: Vektur Vocal: six solid bodies inside a scale of 31 notches
    static func solid(_ k: DialStyle, _ g: inout GC, _ t: Double, _ lo: Double, _ hi: Double, _ light: Color) {
        let c = CGPoint(x: 33, y: 33), va = A0 + t * SW, R = 21.0, cap = 15.54
        for i in 0...30 {
            let u = Double(i) / 30, a = A0 + u * SW, major = i % 5 == 0, on = u >= lo - 0.0167 && u <= hi + 0.0001 && !(lo == 0 && hi < 0.001 && i > 0)
            g.stroke(line(pt(c, a, 24), pt(c, a, major ? 30 : 27.5)), with: .color(on ? light : .white.opacity(0.26)), style: StrokeStyle(lineWidth: major ? 1.8 : 1.1, lineCap: .round))
        }
        func drop(_ dy: Double, _ alpha: Double, _ blur: Double, _ color: Color = .black) { g.drawLayer { l in l.addFilter(.blur(radius: blur)); l.fill(circle(CGPoint(x: 33, y: 33 + dy), R), with: .color(color.opacity(alpha))) } }
        func octagon(_ x: Double, _ y: Double, _ r: Double) -> Path { var p = Path(); for i in 0..<8 { let q = pt(CGPoint(x: x, y: y), (22.5 + 45 * Double(i)) * .pi / 180, r); if i == 0 { p.move(to: q) } else { p.addLine(to: q) } }; p.closeSubpath(); return p }
        var pointer = g; pointer.translateBy(x: 33, y: 33); pointer.rotate(by: .radians(va))      // drawn along +x
        func bar(_ x1: Double, _ x2: Double, _ color: Color, _ w: Double, _ lineCap: CGLineCap = .round) { pointer.stroke(line(CGPoint(x: x1, y: 0), CGPoint(x: x2, y: 0)), with: .color(color), style: StrokeStyle(lineWidth: w, lineCap: lineCap)) }
        switch k {
        case .machined:
            drop(1.5, 0.55, 2)
            g.fill(circle(c, R), with: radial([stop(hex(0x3a3e48), 0), stop(hex(0x1c1e25), 1)], c, R, 0.35, 0.3, 0.9))
            for i in 0..<45 { let a = Double(i) * 8 * .pi / 180; g.stroke(line(pt(c, a, 16.8), pt(c, a, 20.2)), with: .color(.black.opacity(i % 2 == 0 ? 0.55 : 0.25)), lineWidth: 1) }
            g.fill(circle(c, cap), with: vertical([hex(0x4d4d4d), hex(0x2b2e36), hex(0x141414)], c, cap)); g.stroke(circle(c, cap), with: .color(.black.opacity(0.8)), lineWidth: 1)
            g.fill(Path(ellipseIn: CGRect(x: 33 - 8.55, y: 25.23 - 5.44, width: 17.1, height: 10.88)), with: .color(.white.opacity(0.06)))
            bar(4, 14.3, hex(0xE8ECF4), 2.2); pointer.fill(circle(CGPoint(x: 18.3, y: 0), 2.3), with: .color(light))
        case .chrome:
            drop(2.5, 0.6, 2)
            g.fill(circle(c, R), with: .linearGradient(Gradient(stops: [stop(hex(0xf4f6f8), 0), stop(hex(0x8e949c), 0.3), stop(hex(0xe2e5e8), 0.5), stop(hex(0x7d838b), 0.75), stop(hex(0xeef0f2), 1)]), startPoint: CGPoint(x: 12, y: 12), endPoint: CGPoint(x: 54, y: 54)))
            for i in 0..<60 { let a = Double(i) * 6 * .pi / 180; g.stroke(line(pt(c, a, 16.8), pt(c, a, 20.2)), with: .color(.black.opacity(i % 2 == 0 ? 0.35 : 0.16)), lineWidth: 1) }
            g.fill(circle(c, cap), with: radial([stop(.white, 0), stop(hex(0xc9cdd3), 0.55), stop(hex(0x8e949c), 1)], c, cap, 0.4, 0.35, 0.8)); g.stroke(circle(c, cap), with: .color(.black.opacity(0.5)), lineWidth: 1)
            for r in [3.45, 6.91, 10.36, 13.81] { g.stroke(circle(c, r), with: .color(.black.opacity(0.07)), lineWidth: 0.6) }
            bar(2.3, 20, hex(0x111214), 2.4, .butt)
        case .wood:
            drop(2, 0.6, 2)
            g.fill(circle(c, R), with: radial([stop(hex(0xA06A3E), 0), stop(hex(0x5C3A20), 1)], c, R, 0.38, 0.32, 0.9))
            for i in 0..<7 { let rx = 5.25 + 2.31 * Double(i), ry = rx * 0.96, x = 33 + (i % 2 == 0 ? 0 : 1.2); g.stroke(Path(ellipseIn: CGRect(x: x - rx, y: 33 - ry, width: rx * 2, height: ry * 2)), with: .color(.black.opacity(0.14)), lineWidth: 1) }
            g.stroke(circle(c, R), with: .color(.black.opacity(0.55)), lineWidth: 1)
            bar(4.2, 18.9, hex(0xF4E8D0), 3); pointer.fill(circle(CGPoint(x: 18.9, y: 0), 2), with: .color(light))
        case .mecha:
            g.fill(octagon(35, 36, R), with: .color(.black))
            g.fill(octagon(33, 33, R), with: .color(hex(0x6E7890))); g.fill(octagon(33, 33, 18.06), with: .color(hex(0x22E4FF)))
            var h = g; h.clip(to: octagon(33, 33, 18.06))                                          // hazard stripes
            for i in -6...6 { let x = 33 + Double(i) * 7.07; h.stroke(line(CGPoint(x: x - 22, y: 55), CGPoint(x: x + 22, y: 11)), with: .color(.black), lineWidth: 2.5) }
            g.fill(octagon(33, 33, 14.76), with: vertical([hex(0xA8B2C4), hex(0x6E7890)], c, 13.6)); g.stroke(octagon(33, 33, 14.76), with: .color(.black), lineWidth: 2)
            g.stroke(octagon(33, 33, R), with: .color(.black), lineWidth: 2)
            var a = Path(); a.move(to: CGPoint(x: 14.8, y: 0)); a.addLine(to: CGPoint(x: 3, y: -3.4)); a.addLine(to: CGPoint(x: 3, y: 3.4)); a.closeSubpath()
            pointer.fill(a, with: .color(hex(0x7CFF4F))); pointer.stroke(a, with: .color(.black), style: StrokeStyle(lineWidth: 1.5, lineJoin: .round))
        case .porcelain:
            drop(3, 0.45, 3, hex(0x0c1824))
            g.fill(circle(c, R), with: radial([stop(.white, 0), stop(hex(0xE2E8EE), 1)], c, R, 0.35, 0.3, 0.9)); g.stroke(circle(c, R), with: .color(hex(0x9aa7b5)), lineWidth: 1)
            g.fill(circle(c, cap), with: radial([stop(.white, 0), stop(hex(0xFAFCFD), 1)], c, cap, 0.35, 0.3, 0.9)); g.stroke(circle(c, cap), with: .color(hex(0x9aa7b5, 0.7)), lineWidth: 0.8)
            pointer.fill(circle(CGPoint(x: 10.9, y: 0), 3), with: .color(light)); pointer.stroke(circle(CGPoint(x: 10.9, y: 0), 3), with: .color(.black.opacity(0.35)), lineWidth: 0.7)
        default:                                                                                    // blueprint
            g.fill(circle(c, R), with: .color(hex(0x1A4B8D, 0.94))); g.stroke(circle(c, R), with: .color(.white), lineWidth: 1.3)
            g.stroke(circle(c, cap), with: .color(.white.opacity(0.7)), style: StrokeStyle(lineWidth: 0.8, dash: [2, 2])); g.stroke(circle(c, 2), with: .color(.white), lineWidth: 0.8)
            for a in [0, 0.5, 1, 1.5] { g.stroke(line(pt(c, a * .pi, 6.3), pt(c, a * .pi, 20.4)), with: .color(.white.opacity(0.55)), style: StrokeStyle(lineWidth: 0.6, dash: [4, 1.5, 1, 1.5])) }
            bar(0, 20, .white, 1.4, .butt); pointer.stroke(circle(CGPoint(x: 13, y: 0), 2.4), with: .color(.white), lineWidth: 1); pointer.fill(circle(CGPoint(x: 13, y: 0), 1), with: .color(light))
        }
    }

    // MARK: Vektur Drum: Classic
    static func classic(_ g: inout GC, _ w: Double, _ t: Double, _ lo: Double, _ hi: Double, _ light: Color) {
        let c = CGPoint(x: w / 2, y: w / 2), r = w * 0.4, band = w * 0.19 * 0.98, cap = w * 0.33
        g.stroke(arc(c, r, A0, A0 + SW), with: .color(hex(0x25272b)), lineWidth: band)
        g.stroke(arc(c, r, A0 + lo * SW, A0 + hi * SW), with: .color(light), lineWidth: band)
        shadowed(&g, w * 1.3, 0.75) { $0.fill(circle(c, cap), with: .radialGradient(Gradient(stops: [stop(hex(0x5b5f66), 0), stop(hex(0x34373c), 0.42), stop(hex(0x1d1f22), 0.78)]), center: CGPoint(x: c.x, y: c.y - cap * 0.56), startRadius: 0, endRadius: cap * 1.85)) }
        g.stroke(circle(c, cap - 0.5), with: vertical([.white.opacity(0.3), .clear, .black.opacity(0.5)], c, cap), lineWidth: 1)
        let a = A0 + t * SW
        glowing(&g, hex(0xffdca0, 0.35), 2) { $0.stroke(line(pt(c, a, cap * 0.18), pt(c, a, cap * 0.86)), with: .color(hex(0xefe9dc)), style: StrokeStyle(lineWidth: max(2, w * 0.035), lineCap: .round)) }
    }

    // MARK: Vektur Modular: knurled skirt, silver cap, black pointer. The lit outer scale is added so the value reads at a glance.
    static func silver(_ g: inout GC, _ w: Double, _ t: Double, _ lo: Double, _ hi: Double, _ light: Color) {
        let c = CGPoint(x: w / 2, y: w / 2), R = w * 0.38, cap = R * 0.76, va = A0 + t * SW
        for i in 0...10 {
            let u = Double(i) / 10, on = u >= lo - 0.05 && u <= hi + 0.0001 && hi - lo > 0.001
            g.stroke(line(pt(c, A0 + u * SW, w * 0.415), pt(c, A0 + u * SW, w * 0.49)), with: .color(on ? light : .white.opacity(0.62)), lineWidth: max(1, w * 0.016))
        }
        var skirt = Path(); for i in 0..<120 { let q = pt(c, Double(i) / 120 * TAU, i % 2 == 0 ? R : R * 0.955); if i == 0 { skirt.move(to: q) } else { skirt.addLine(to: q) } }; skirt.closeSubpath()
        shadowed(&g, w * 1.3, 0.8) { $0.fill(skirt, with: .color(Color(white: 0.09))) }
        for i in 0..<60 { let a = Double(i) / 60 * TAU; g.stroke(line(pt(c, a, cap), pt(c, a, R * 0.985)), with: .color(Color(white: 0.25)), lineWidth: max(0.6, w * 0.011)) }
        g.fill(circle(c, cap), with: .radialGradient(Gradient(colors: [Color(white: 0.98), Color(white: 0.79), Color(white: 0.55), Color(white: 0.42)]), center: CGPoint(x: c.x - cap * 0.3, y: c.y - cap * 0.4), startRadius: 0, endRadius: cap * 1.6))
        g.stroke(circle(c, cap), with: .color(.black.opacity(0.45)), lineWidth: 0.8)
        g.stroke(line(pt(c, va, cap * 0.12), pt(c, va, cap * 0.93)), with: .color(Color(white: 0.05)), style: StrokeStyle(lineWidth: max(2, w * 0.034), lineCap: .round))
    }

    // MARK: Vektur Vortex: four instrument dials
    static func interstellar(_ g: inout GC, _ w: Double, _ t: Double, _ lo: Double, _ hi: Double, _ light: Color, _ active: Bool) {
        let c = CGPoint(x: w / 2, y: w / 2), n = 15, minR = max(0.8, w * 0.011), maxR = max(2, w * 0.047), ring = w / 2 - maxR - 0.5
        for i in 0..<n {
            let u = Double(i) / Double(n - 1), p = pt(c, A0 + u * SW, ring), step = Double(n - 1)
            let reveal = lo == 0 ? min(1, max(0, hi * step - Double(i) + 1)) : min(1, max(0, min(hi - u, u - lo) * step + 1))
            g.fill(circle(p, minR * 0.8), with: .color(.white.opacity(0.2)))
            guard reveal > 0 else { continue }
            let r = minR * 0.8 + (minR + (maxR - minR) * pow(u, 1.15) - minR * 0.8) * reveal
            if active || u > 0.7 { g.fill(circle(p, r * 2.1), with: .color(light.opacity(0.10 * reveal * (active ? 1.6 : 1)))) }
            g.fill(circle(p, r), with: .color(light.opacity((0.45 + 0.55 * u) * reveal))); g.fill(circle(p, r * 0.62), with: .color(.white.opacity(u * 0.75 * reveal)))
        }
        let R = w * 0.35, cap = R - w * 0.085, body = circle(c, R)
        shadowed(&g, w * 1.5, 0.8) { $0.fill(body, with: .conicGradient(Gradient(colors: [Color(white: 0.30), Color(white: 0.11), Color(white: 0.26), Color(white: 0.09), Color(white: 0.30)]), center: c, angle: .degrees(-90))) }
        g.fill(body, with: .linearGradient(Gradient(colors: [light.opacity(0.30), light.opacity(0.05), light.opacity(0)]), startPoint: CGPoint(x: c.x, y: c.y - R), endPoint: c))
        let lw = max(1, w * 0.012); g.stroke(circle(c, R - lw / 2), with: vertical([light.opacity(0.75), light.opacity(0.1), light.opacity(0)], c, R), lineWidth: lw)
        g.fill(circle(c, cap), with: .radialGradient(Gradient(colors: [Color(white: 0.24), Color(white: 0.05)]), center: CGPoint(x: c.x, y: c.y - cap * 0.64), startRadius: 0, endRadius: w * 0.42))
        g.stroke(line(pt(c, A0 + t * SW, w * 0.17), pt(c, A0 + t * SW, w * 0.29)), with: .color(.white.opacity(0.92)), style: StrokeStyle(lineWidth: max(2, w * 0.04), lineCap: .round))
    }

    static func aqua(_ g: inout GC, _ w: Double, _ t: Double, _ lo: Double, _ hi: Double, _ light: Color, _ active: Bool) {
        let c = CGPoint(x: w / 2, y: w / 2), R0 = w * 0.375, tk = w * 0.085, va = A0 + t * SW, N = 96
        func wobble(_ a: Double) -> Double { sin(a * 3) * w * 0.0028 + sin(a * 5) * w * 0.002 + sin(a * 8) * w * 0.0013 }
        func bump(_ a: Double) -> Double { let d = atan2(sin(a - va), cos(a - va)); return exp(-d * d / 0.12) * w * 0.034 + exp(-d * d / 0.9) * w * 0.008 }
        var ring = Path()
        for pass in 0..<2 {
            for i in 0...N {
                let a = Double(i) / Double(N) * TAU, b = bump(a), v = wobble(a), r = pass == 0 ? R0 + tk / 2 + v + b : R0 - tk / 2 + v * 0.6 + b * 0.45
                if i == 0 { ring.move(to: pt(c, a, r)) } else { ring.addLine(to: pt(c, a, r)) }
            }
            ring.closeSubpath()
        }
        let hole = FillStyle(eoFill: true), liquid = ring
        shadowed(&g, w, 0.42) { $0.fill(circle(c, w * 0.27), with: .color(hex(0x0a1620, 0.92))) }
        g.stroke(circle(c, w * 0.264), with: topLight(c, w * 0.27, 0.55), lineWidth: max(1, w * 0.012))
        shadowed(&g, w, 0.32) { $0.fill(liquid, with: vertical([hex(0x96e1ff, 0.55), hex(0x3ca0d7, 0.38), hex(0x145a96, 0.45)], c, R0 + tk), style: hole) }
        g.drawLayer { l in
            l.clip(to: liquid, style: hole)
            for k in 0..<18 {
                let q = Double(k), r = R0 - tk * 0.4 + tk * 0.8 * hash(q + 1), a0 = hash(q + 20) * TAU
                l.stroke(arc(c, r, a0, a0 + 0.5 + hash(q + 60) * 1.1), with: .color(hex(0xe1faff, 0.2 + hash(q + 80) * 0.35)), lineWidth: max(0.7, w * (0.004 + hash(q + 95) * 0.006)))
            }
            l.addFilter(.shadow(color: light.opacity(0.9), radius: w * 0.05))
            l.stroke(arc(c, R0, A0 + lo * SW, A0 + hi * SW), with: .color(light.opacity(0.6)), lineWidth: tk * 1.3)
        }
        g.stroke(ring, with: vertical([.white.opacity(0.85), .white.opacity(0.12), hex(0x001e3c, 0.35)], c, R0 + tk), lineWidth: max(1, w * 0.011))
        for k in 0..<7 {
            let q = Double(k), r = w * (0.007 + hash(q + 15) * 0.01), p = pt(c, hash(q + 3) * TAU, R0 + tk * 0.7 + w * 0.012 + hash(q + 9) * w * 0.028)
            g.fill(circle(p, r), with: .color(hex(0xaae6ff, 0.45))); g.fill(circle(CGPoint(x: p.x - r * 0.3, y: p.y - r * 0.35), r * 0.38), with: .color(.white.opacity(0.75)))
        }
        let br = tk * (active ? 0.62 : 0.52), bp = pt(c, va, R0 + (active ? tk * 0.1 : 0))
        shadowed(&g, w, 0.4) { $0.fill(circle(bp, br), with: .radialGradient(Gradient(colors: [.white.opacity(0.95), light.opacity(0.85), hex(0x1464aa, 0.7)]), center: CGPoint(x: bp.x - br * 0.3, y: bp.y - br * 0.4), startRadius: br * 0.1, endRadius: br)) }
    }

    static func scientific(_ g: inout GC, _ w: Double, _ t: Double, _ lo: Double, _ hi: Double, _ light: Color) {
        let c = CGPoint(x: w / 2, y: w / 2), va = A0 + t * SW, Rk = w * 0.30
        shadowed(&g, w, 0.45) { $0.fill(circle(c, w * 0.47), with: .conicGradient(Gradient(colors: [Color(white: 0.6), Color(white: 0.29), Color(white: 0.67), Color(white: 0.24), Color(white: 0.6)]), center: c, angle: .degrees(-90))) }
        g.fill(circle(c, w * 0.47), with: topLight(c, w * 0.47, 0.45)); g.fill(circle(c, w * 0.44), with: .color(hex(0x0b1117)))
        for i in 0...50 {
            let a = A0 + Double(i) / 50 * SW, major = i % 5 == 0
            g.stroke(line(pt(c, a, w * 0.44), pt(c, a, w * (major ? 0.365 : 0.405))), with: .color(major ? Color(white: 0.92).opacity(0.9) : Color(white: 0.75).opacity(0.55)), lineWidth: max(0.8, w * (major ? 0.012 : 0.007)))
        }
        glowing(&g, light.opacity(0.9), w * 0.04) { $0.stroke(arc(c, w * 0.46, A0 + lo * SW, A0 + hi * SW), with: .color(light), style: StrokeStyle(lineWidth: max(1.8, w * 0.024), lineCap: .round)) }
        var skirt = Path(); for i in 0..<80 { let q = pt(c, Double(i) / 80 * TAU, i % 2 == 1 ? Rk * 0.955 : Rk); if i == 0 { skirt.move(to: q) } else { skirt.addLine(to: q) } }; skirt.closeSubpath()
        let knurl = skirt
        shadowed(&g, w, 0.55) { $0.fill(knurl, with: .conicGradient(Gradient(colors: [0.8, 0.36, 0.72, 0.27, 0.72, 0.36, 0.8].map { Color(white: $0) }), center: c, angle: .radians(-Double.pi / 2))) }
        g.fill(skirt, with: topLight(c, Rk, 0.5)); g.stroke(skirt, with: .color(.black.opacity(0.5)), lineWidth: 0.8)
        for r in [0.255, 0.225] { g.stroke(circle(c, w * r), with: .color(.black.opacity(0.45)), lineWidth: max(0.8, w * 0.008)); g.stroke(arc(c, w * (r + 0.008), .pi * 1.05, .pi * 1.95), with: .color(.white.opacity(0.18)), lineWidth: max(0.8, w * 0.008)) }
        g.fill(circle(c, w * 0.2), with: .radialGradient(Gradient(colors: [Color(white: 0.95), Color(white: 0.56), Color(white: 0.18)]), center: CGPoint(x: c.x, y: c.y - w * 0.08), startRadius: w * 0.01, endRadius: w * 0.24))
        g.stroke(circle(c, w * 0.2), with: .color(.black.opacity(0.55)), lineWidth: 1)
        for a in [0.0, 0.5] { g.stroke(line(pt(c, a * .pi, -w * 0.07), pt(c, a * .pi, w * 0.07)), with: .color(hex(0x141e28, 0.55)), lineWidth: 0.8) }
        glowing(&g, light.opacity(0.8), w * 0.025) { $0.stroke(line(pt(c, va, w * 0.205), pt(c, va, w * 0.285)), with: .color(light), style: StrokeStyle(lineWidth: max(2, w * 0.03), lineCap: .round)) }
        var tip = g; tip.translateBy(x: c.x, y: c.y); tip.rotate(by: .radians(va))
        var tri = Path(); tri.move(to: CGPoint(x: w * 0.345, y: 0)); tri.addLine(to: CGPoint(x: w * 0.41, y: -w * 0.03)); tri.addLine(to: CGPoint(x: w * 0.41, y: w * 0.03)); tri.closeSubpath(); tip.fill(tri, with: .color(.white))
    }

    static func holo(_ g: inout GC, _ w: Double, _ t: Double, _ lo: Double, _ hi: Double, _ light: Color) {
        let c = CGPoint(x: w / 2, y: w / 2), va = A0 + t * SW
        shadowed(&g, w, 0.4) { $0.fill(circle(c, w * 0.43), with: .radialGradient(Gradient(colors: [hex(0x081a24, 0.94), hex(0x020a10, 0.96)]), center: CGPoint(x: c.x, y: c.y - w * 0.12), startRadius: w * 0.05, endRadius: w * 0.43)) }
        g.stroke(circle(c, w * 0.43), with: topLight(c, w * 0.43, 0.5), lineWidth: max(1, w * 0.012))
        let bands: [(Double, Double, [CGFloat], Double)] = [(0.40, 0.020, [w * 0.025, w * 0.012], 0.45), (0.355, 0.034, [w * 0.012, w * 0.012], 0.30), (0.305, 0.018, [w * 0.03, w * 0.01], 0.4)]
        for (r, lw, dash, alpha) in bands { g.stroke(circle(c, w * r), with: .color(light.opacity(alpha)), style: StrokeStyle(lineWidth: w * lw, dash: dash)) }
        for r in [0.42, 0.285, 0.265] { g.stroke(circle(c, w * r), with: .color(light.opacity(0.55)), lineWidth: max(0.7, w * 0.007)) }
        glowing(&g, light.opacity(0.9), w * 0.05) { $0.stroke(arc(c, w * 0.355, A0 + lo * SW, A0 + hi * SW), with: .color(light.opacity(0.95)), style: StrokeStyle(lineWidth: w * 0.034, dash: [w * 0.012, w * 0.012])) }
        g.fill(circle(c, w * 0.25), with: vertical([.white.opacity(0.10), .black.opacity(0.3)], c, w * 0.24))
        for i in 0..<15 {
            let u = Double(i) / 14, p = pt(c, A0 + u * SW, w * 0.465), r = w * (0.012 + 0.024 * u)
            if u >= lo - 0.001, u <= hi + 0.001 {
                glowing(&g, light.opacity(0.95), w * 0.05) { $0.fill(circle(p, r), with: .color(light)) }
                g.fill(circle(CGPoint(x: p.x - r * 0.2, y: p.y - r * 0.3), r * 0.4), with: .color(.white.opacity(0.7)))
            } else { g.fill(circle(p, r * 0.85), with: .color(light.opacity(0.25))) }
        }
        g.stroke(line(pt(c, 1.5 * .pi, w * 0.375), pt(c, 1.5 * .pi, w * 0.425)), with: .color(.white.opacity(0.9)), lineWidth: w * 0.014)
        glowing(&g, light.opacity(0.95), w * 0.045) { $0.stroke(line(pt(c, va, w * 0.22), pt(c, va, w * 0.35)), with: .color(hex(0xf5fbff)), style: StrokeStyle(lineWidth: max(2, w * 0.042), lineCap: .round)) }
    }
}

// MARK: - Choosing

/// Live previews of every design, on the metal of the module being changed.
struct DialPicker: View {
    @State var module: DialModule
    @ObservedObject private var choices = DialChoices.shared
    init(module: DialModule) { _module = State(initialValue: module) }
    var body: some View {
        ScrollView {
            VStack(alignment: .leading, spacing: 16) {
                Picker("Module", selection: $module) { ForEach(DialModule.allCases) { Text($0.name).tag($0) } }.pickerStyle(.segmented)
                LazyVGrid(columns: [GridItem(.adaptive(minimum: 104, maximum: 190), spacing: 10)], spacing: 10) { ForEach(DialStyle.allCases) { tile($0) } }
                Button { choices.set(choices[module], for: DialModule.allCases) } label: { Text("Use \(choices[module].name) on every module").frame(maxWidth: .infinity, minHeight: 34) }.buttonStyle(.bordered)
                Text("Dials change how the rack looks, never how it sounds. The choice is kept on this device.").font(.footnote).foregroundStyle(.secondary)
            }.padding(16)
        }
        .navigationTitle("Dials").navigationBarTitleDisplayMode(.inline)
    }
    private func tile(_ s: DialStyle) -> some View {
        let on = choices[module] == s, look = module.style
        return Button { choices.set(s, for: [module]) } label: {
            VStack(spacing: 3) {
                DialFace(kind: s, position: 0.67, bipolar: false, size: 58, active: false).frame(width: 78, height: 78)
                Text(s.name).font(.rack(15, .bold)).foregroundStyle(.white)
                Text(s.origin).font(.rack(11.5, .medium)).foregroundStyle(.white.opacity(0.75))
            }
            .lineLimit(1).minimumScaleFactor(0.7).padding(.vertical, 9).frame(maxWidth: .infinity)
            .background(ZStack { Image(look.metal).resizable(resizingMode: .tile); LinearGradient(colors: [.white.opacity(0.08), .black.opacity(0.4)], startPoint: .top, endPoint: .bottom) }.clipShape(RoundedRectangle(cornerRadius: 9)))
            .overlay(RoundedRectangle(cornerRadius: 9).strokeBorder(on ? Color.ledGreen : .white.opacity(0.18), lineWidth: on ? 3 : 1))
            .overlay(alignment: .topTrailing) { if on { Image(systemName: "checkmark.circle.fill").foregroundStyle(.black, Color.ledGreen).padding(6) } }
            .contentShape(Rectangle())
        }
        .buttonStyle(.plain).environment(\.style, look)
        .accessibilityElement(children: .ignore).accessibilityLabel("\(s.name), from \(s.origin)").accessibilityAddTraits(on ? [.isButton, .isSelected] : .isButton)
    }
}
struct DialSheet: View {
    let module: DialModule
    @Environment(\.dismiss) private var dismiss
    var body: some View {
        NavigationStack { DialPicker(module: module).toolbar { ToolbarItem(placement: .confirmationAction) { Button("Done") { dismiss() } } } }.preferredColorScheme(.dark).tint(.green)
    }
}
