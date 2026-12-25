import SwiftUI

private func db(_ linear: Float) -> Float { 20 * log10(max(linear, 1e-5)) }

/// Two columns of LEDs showing the peak level leaving a module.
struct StereoLeds: View {
    @ObservedObject var meters: MeterModel
    let module: Int
    var segments = 22
    @Environment(\.u) private var u
    var body: some View {
        let p = withUnsafeBytes(of: meters.m.modulePeak) { raw -> (Float, Float) in let f = raw.bindMemory(to: Float.self); return (f[module * 2], f[module * 2 + 1]) }
        Canvas { c, s in Self.draw(&c, s, [db(p.0), db(p.1)], segments) }
            .padding(6 * u).background(RoundedRectangle(cornerRadius: 5 * u).fill(Color(white: 0.02)))
            .overlay(RoundedRectangle(cornerRadius: 5 * u).strokeBorder(LinearGradient(colors: [.black, .white.opacity(0.25)], startPoint: .top, endPoint: .bottom), lineWidth: 1.5 * u))
            .frame(minHeight: 90 * u)
            .accessibilityElement().accessibilityLabel("Output level").accessibilityValue("\(Int(max(db(p.0), db(p.1)))) decibels")
    }
    static func draw(_ c: inout GraphicsContext, _ s: CGSize, _ level: [Float], _ n: Int) {
        let gap: CGFloat = 2, w = (s.width - 4) / 2, h = (s.height - gap * CGFloat(n - 1)) / CGFloat(n)
        for (k, v) in level.enumerated() { for i in 0..<n {
            let threshold = -48 + 48 * Float(i + 1) / Float(n), on = v >= threshold - 48 / Float(n), color: Color = threshold > -2 ? .ledRed : threshold > -14 ? .ledAmber : .ledGreen
            c.fill(Path(roundedRect: CGRect(x: CGFloat(k) * (w + 4), y: s.height - CGFloat(i + 1) * h - CGFloat(i) * gap, width: w, height: h), cornerRadius: 1), with: .color(color.opacity(on ? 1 : 0.13))) } }
    }
}

/// Moving-coil VU meter. 0 VU is -18 dBFS; it reads the output.
struct VUMeter: View {
    @ObservedObject var meters: MeterModel
    @Environment(\.u) private var u
    /// The level that reads 0 VU, in dBFS (sine reference). Tap the meter to change it: quiet mixes suit -18, loud masters -10 or -8.
    @AppStorage("vuReference") private var reference = -14
    static let references = [-18, -14, -12, -10, -8]
    static func fraction(_ vu: Double) -> Double { let lo = pow(10, -20.0 / 20), hi = pow(10, 3.0 / 20); return min(1.04, max(-0.03, (pow(10, vu / 20) - lo) / (hi - lo))) }
    var body: some View {
        let f = Self.fraction(Double(meters.m.vu) - Double(reference))
        ZStack {
            RoundedRectangle(cornerRadius: 6 * u).fill(RadialGradient(colors: [Color(red: 1, green: 0.90, blue: 0.60), Color(red: 0.98, green: 0.74, blue: 0.32), Color(red: 0.80, green: 0.50, blue: 0.14)], center: UnitPoint(x: 0.5, y: 0.75), startRadius: 0, endRadius: 190 * u))
            GeometryReader { g in
                let s = g.size, pivot = CGPoint(x: s.width / 2, y: s.height * 1.22), r = s.height * 0.93
                Canvas { c, _ in
                    func at(_ v: Double, _ rad: CGFloat) -> CGPoint { let a = (-48 + 96 * Self.fraction(v)) * .pi / 180; return CGPoint(x: pivot.x + rad * sin(a), y: pivot.y - rad * cos(a)) }
                    func arc(_ a: Double, _ b: Double, _ color: Color, _ w: CGFloat) { var p = Path(); for i in 0...30 { let q = at(a + (b - a) * Double(i) / 30, r); if i == 0 { p.move(to: q) } else { p.addLine(to: q) } }; c.stroke(p, with: .color(color), lineWidth: w) }
                    let ink = Color(red: 0.13, green: 0.07, blue: 0.03), red = Color(red: 0.82, green: 0.1, blue: 0.05)
                    arc(-20, 0, ink, 1.6 * u); arc(0, 3, red, 5 * u)
                    for v in [-20.0, -10, -7, -5, -3, -2, -1, 0, 1, 2, 3] {
                        var p = Path(); p.move(to: at(v, r)); p.addLine(to: at(v, r + 8 * u)); c.stroke(p, with: .color(v > 0 ? red : ink), lineWidth: 1.6 * u)
                        if v != -2 && v != 2 { c.draw(Text(v > 0 ? "+\(Int(v))" : "\(Int(v))").font(.rack(14 * u, .bold)).foregroundStyle(v > 0 ? red : ink), at: at(v, r + 18 * u)) }
                    }
                    c.draw(Text("VU").font(.rack(23 * u, .heavy)).foregroundStyle(ink), at: CGPoint(x: s.width / 2, y: s.height * 0.66))
                    c.draw(Text("0 VU = \(reference) dBFS").font(.rack(10.5 * u, .bold)).foregroundStyle(ink.opacity(0.8)), at: CGPoint(x: s.width / 2, y: s.height * 0.87))
                }
                Path { p in p.move(to: CGPoint(x: pivot.x, y: pivot.y)); p.addLine(to: CGPoint(x: pivot.x, y: pivot.y - r - 7 * u)) }
                    .stroke(Color(red: 0.1, green: 0.05, blue: 0.02), lineWidth: 2 * u).shadow(color: .black.opacity(0.35), radius: 2 * u, x: 3 * u, y: 3 * u)
                    .rotationEffect(.degrees(-48 + 96 * f), anchor: UnitPoint(x: 0.5, y: 1.22)).animation(.linear(duration: 0.09), value: f)
            }
            RoundedRectangle(cornerRadius: 6 * u).fill(LinearGradient(stops: [.init(color: .white.opacity(0.34), location: 0), .init(color: .white.opacity(0.08), location: 0.3), .init(color: .clear, location: 0.31)], startPoint: .topLeading, endPoint: .bottomTrailing))
            RoundedRectangle(cornerRadius: 6 * u).strokeBorder(.black.opacity(0.5), lineWidth: 5 * u).blur(radius: 3 * u)
        }
        .clipShape(RoundedRectangle(cornerRadius: 6 * u))
        .padding(8 * u).background(RoundedRectangle(cornerRadius: 9 * u).fill(LinearGradient(colors: [Color(white: 0.16), Color(white: 0.03)], startPoint: .top, endPoint: .bottom)).shadow(color: .black.opacity(0.7), radius: 4 * u, y: 2 * u))
        .overlay(RoundedRectangle(cornerRadius: 9 * u).strokeBorder(LinearGradient(colors: [.white.opacity(0.3), .black], startPoint: .top, endPoint: .bottom), lineWidth: 1.5 * u))
        .contentShape(Rectangle())
        .onTapGesture { let i = Self.references.firstIndex(of: reference) ?? 0; reference = Self.references[(i + 1) % Self.references.count] }
        .accessibilityElement().accessibilityLabel("VU meter").accessibilityValue("\(Int(max(-60, meters.m.vu)) - reference) VU, zero at \(reference) decibels").accessibilityHint("Double tap to change the zero level").accessibilityAddTraits(.isButton)
    }
}

struct LoudnessWindow: View {
    @ObservedObject var meters: MeterModel
    let reset: () -> Void
    @Environment(\.u) private var u
    private func f(_ v: Double, _ d: Int = 1) -> String { v.isFinite ? String(format: "%.\(d)f", v) : "--" }
    var body: some View {
        let m = meters.m
        GlassWindow {
            VStack(spacing: 7 * u) {
                HStack(spacing: 4 * u) { big("LUFS INT", f(m.integrated)); big("LUFS ST", f(m.shortTerm)); big("TPeak", f(m.truePeak), hot: m.truePeak > -0.1) }
                HStack(spacing: 4 * u) { small("LRA", f(m.range)); small("Crest", f(m.crest)); small("Mom", f(m.momentary)) }
                Canvas { c, s in
                    let v = m.momentary.isFinite ? (m.momentary + 41) / 36 : 0, n = 30, w = s.width / CGFloat(n)
                    for i in 0..<n { let t = Double(i) / Double(n), color: Color = t > 0.88 ? .ledRed : t > 0.62 ? .ledAmber : .ledGreen; c.fill(Path(CGRect(x: CGFloat(i) * w, y: 0, width: w - 2, height: s.height)), with: .color(color.opacity(t < v ? 1 : 0.14))) }
                }.frame(height: 20 * u)
            }
        }
        .contentShape(Rectangle()).onTapGesture(perform: reset)
        .accessibilityElement(children: .combine).accessibilityHint("Double tap to restart the measurement").accessibilityAddTraits(.isButton)
    }
    private func big(_ t: String, _ v: String, hot: Bool = false) -> some View { VStack(spacing: 2 * u) { Text(t).font(.rack(12.5 * u)); Text(v).font(.rack(27 * u, .bold)).monospacedDigit().minimumScaleFactor(0.6).lineLimit(1) }.foregroundStyle(hot ? Color.ledRed : .ledGreen).shadow(color: (hot ? Color.ledRed : .ledGreen).opacity(0.55), radius: 4 * u).frame(maxWidth: .infinity) }
    private func small(_ t: String, _ v: String) -> some View { HStack(spacing: 4 * u) { Text(t); Text(v).monospacedDigit() }.font(.rack(13.5 * u)).foregroundStyle(Color.ledGreen.opacity(0.9)).lineLimit(1).minimumScaleFactor(0.6).frame(maxWidth: .infinity) }
}

struct PhaseWindow: View {
    @ObservedObject var meters: MeterModel
    @Environment(\.u) private var u
    var body: some View {
        let c = meters.m.correlation, warn = meters.m.phaseWarning != 0
        VStack(spacing: 5 * u) {
            Legend("PHASE CORR.", 12.5)
            HStack(spacing: 10 * u) { Lamp(on: true, color: warn ? .ledRed : c < 0.15 ? .ledAmber : .ledGreen, size: 17); Text(String(format: "%.2f", c)).font(.rack(16 * u, .bold)).monospacedDigit().foregroundStyle(warn ? Color.ledRed : .ledGreen).frame(minWidth: 42 * u) }
                .padding(.horizontal, 12 * u).padding(.vertical, 7 * u).background(RoundedRectangle(cornerRadius: 5 * u).fill(Color(white: 0.03))).overlay(RoundedRectangle(cornerRadius: 5 * u).strokeBorder(.white.opacity(0.18), lineWidth: 1))
            if warn { Text("LOSES LEVEL IN MONO").font(.rack(11 * u, .bold)).foregroundStyle(Color.ledRed) }
        }.accessibilityElement(children: .combine)
    }
}

struct Vectorscope: View {
    @ObservedObject var meters: MeterModel
    @Environment(\.u) private var u
    var body: some View {
        GlassWindow {
            Canvas { c, s in
                let o = CGPoint(x: s.width / 2, y: s.height / 2), r = min(s.width, s.height) / 2
                for a in [0.0, 45, 90, 135] { let q = a * .pi / 180; var p = Path(); p.move(to: CGPoint(x: o.x - r * cos(q), y: o.y - r * sin(q))); p.addLine(to: CGPoint(x: o.x + r * cos(q), y: o.y + r * sin(q))); c.stroke(p, with: .color(.white.opacity(0.13)), lineWidth: 1) }
                c.stroke(Path(ellipseIn: CGRect(x: o.x - r, y: o.y - r, width: 2 * r, height: 2 * r)), with: .color(.white.opacity(0.13)), lineWidth: 1)
                let peak = max(0.05, meters.scope.reduce(CGFloat(0)) { max($0, max(abs($1.x), abs($1.y))) }), k = r * 0.92 / peak
                for (i, p) in meters.scope.enumerated() { c.fill(Path(ellipseIn: CGRect(x: o.x + p.x * k - 1.4 * u, y: o.y - p.y * k - 1.4 * u, width: 2.8 * u, height: 2.8 * u)), with: .color(Color.ledGreen.opacity(0.15 + 0.7 * Double(i) / 256))) }
                for (t, x, y) in [("L", -0.78, -0.78), ("R", 0.78, -0.78), ("M", 0.0, -0.9), ("S", 0.92, 0.0)] { c.draw(Text(t).font(.rack(12 * u)).foregroundStyle(Color(white: 0.7)), at: CGPoint(x: o.x + r * x, y: o.y + r * y)) }
            }.frame(width: 190 * u, height: 190 * u)
        }
        .onAppear { meters.wantsScope = true }.onDisappear { meters.wantsScope = false }
        .accessibilityElement().accessibilityLabel("Vectorscope").accessibilityValue(String(format: "Correlation %.2f", meters.m.correlation))
    }
}

/// Reduction as a falling LED bar, 0 at the top.
struct ReductionBar: View {
    let meters: MeterModel
    let read: (VMMeters) -> Float
    var label = "GR"
    @Environment(\.u) private var u
    var body: some View { Live(width: 40, height: 134) { ReductionLeds(meters: meters, read: read, label: label) }.frame(width: 40 * u) }
}
private struct ReductionLeds: View {
    @ObservedObject var meters: MeterModel
    let read: (VMMeters) -> Float
    let label: String
    @Environment(\.u) private var u
    var body: some View {
        let v = read(meters.m)
        VStack(spacing: 4 * u) {
            Legend(label, 12)
            Canvas { c, s in let n = 14, h = s.height / CGFloat(n); for i in 0..<n { c.fill(Path(CGRect(x: 0, y: CGFloat(i) * h, width: s.width, height: h - 2)), with: .color(Color.ledAmber.opacity(v > 18 * Float(i * i) / Float(n * n) + 0.15 ? 1 : 0.13))) } }
                .padding(4 * u).frame(width: 24 * u, height: 92 * u).background(RoundedRectangle(cornerRadius: 4 * u).fill(Color(white: 0.02)))
            Text(String(format: "%.1f", v)).font(.rack(12 * u)).monospacedDigit().foregroundStyle(Color.ledAmber)
        }.accessibilityElement().accessibilityLabel("Gain reduction").accessibilityValue(String(format: "%.1f decibels", v))
    }
}
extension VMMeters { func reduction(_ module: Int) -> Float { withUnsafeBytes(of: gainReduction) { $0.bindMemory(to: Float.self)[module] } } }

/// Frequency response with handles. Drag a handle for frequency and gain; the curve is the filter's exact response.
struct CurveView: View {
    struct Handle { var freq: ParamBox, gain: ParamBox?, on: ParamBox?, color: Color, name: String }
    let model: RackModel
    let module: Int
    let handles: [Handle]
    var range: Double = 18
    @Binding var selected: Int
    @StateObject private var curve = CurveModel()
    @Environment(\.u) private var u
    @Environment(\.style) private var style
    @State private var startF = 0.0
    @State private var startG = 0.0
    private func x(_ hz: Double, _ w: CGFloat) -> CGFloat { w * CGFloat(log(hz / 20) / log(1000)) }
    private func y(_ d: Double, _ h: CGFloat) -> CGFloat { h / 2 - CGFloat(d / range) * h / 2 }
    var body: some View {
        GeometryReader { g in
            let s = g.size
            Canvas { c, s in
                for f in [20.0, 50, 100, 200, 500, 1000, 2000, 5000, 10000, 20000] { var p = Path(); p.move(to: CGPoint(x: x(f, s.width), y: 0)); p.addLine(to: CGPoint(x: x(f, s.width), y: s.height)); c.stroke(p, with: .color(.white.opacity(0.09)), lineWidth: 1); if [100, 1000, 10000].contains(f) { c.draw(Text(f < 1000 ? "100" : "\(Int(f / 1000))k").font(.rack(11 * u)).foregroundStyle(Color(white: 0.55)), at: CGPoint(x: x(f, s.width) + 11 * u, y: s.height - 7 * u)) } }
                for d in stride(from: -range, through: range, by: 6) { var p = Path(); p.move(to: CGPoint(x: 0, y: y(d, s.height))); p.addLine(to: CGPoint(x: s.width, y: y(d, s.height))); c.stroke(p, with: .color(.white.opacity(d == 0 ? 0.25 : 0.08)), lineWidth: 1) }
                guard curve.db.count > 1 else { return }
                var line = Path(); for (i, v) in curve.db.enumerated() { let q = CGPoint(x: s.width * CGFloat(i) / CGFloat(curve.db.count - 1), y: min(s.height + 4, max(-4, y(Double(v), s.height)))); if i == 0 { line.move(to: q) } else { line.addLine(to: q) } }
                var fill = line; fill.addLine(to: CGPoint(x: s.width, y: s.height)); fill.addLine(to: CGPoint(x: 0, y: s.height)); fill.closeSubpath()
                let hues = Gradient(colors: [.ledGreen, .ledAmber, Color(red: 0.15, green: 0.75, blue: 1)]), a = CGPoint.zero, b = CGPoint(x: s.width, y: 0)
                c.opacity = 0.16; c.fill(fill, with: .linearGradient(hues, startPoint: a, endPoint: b)); c.opacity = 0.35; c.stroke(line, with: .linearGradient(hues, startPoint: a, endPoint: b), lineWidth: 6 * u); c.opacity = 1; c.stroke(line, with: .linearGradient(hues, startPoint: a, endPoint: b), lineWidth: 2.2 * u)
            }
            ForEach(handles.indices, id: \.self) { i in Dot(handle: handles[i], selected: i == selected, place: { hz, d in CGPoint(x: x(hz, s.width), y: y(d, s.height)) }) }
            TouchSurface(began: { p, _ in
                let near = handles.indices.min { distance(handles[$0], p, s) < distance(handles[$1], p, s) } ?? 0
                selected = near; startF = handles[near].freq.position; startG = Double(handles[near].gain?.value ?? 0)
            }, moved: { a, b, _ in
                guard handles.indices.contains(selected) else { return }
                let h = handles[selected], i = h.freq.info, hz = Double(i.minimum) * pow(Double(i.maximum / i.minimum), startF) * pow(1000, Double((b.x - a.x) / s.width))
                h.freq.set(Float(hz)); h.gain?.set(Float(startG - Double((b.y - a.y) / s.height) * 2 * range))
                if let on = h.on, !on.isOn { on.set(1) }
            }, doubleTap: { if handles.indices.contains(selected) { handles[selected].gain?.reset(); if handles[selected].gain == nil { handles[selected].on?.toggle() } } })
        }
        .onAppear { curve.start(model, module: module) }
        .accessibilityElement().accessibilityLabel("Equaliser curve").accessibilityHint("Use the knobs below to change each band")
    }
    private func distance(_ h: Handle, _ p: CGPoint, _ s: CGSize) -> CGFloat { hypot(x(Double(h.freq.value), s.width) - p.x, y(Double(h.gain?.value ?? 0), s.height) - p.y) }
    private struct Dot: View {
        let handle: Handle; let selected: Bool; let place: (Double, Double) -> CGPoint
        @ObservedObject private var freq: ParamBox
        @ObservedObject private var gain: ParamBox
        @ObservedObject private var on: ParamBox
        @Environment(\.u) private var u
        init(handle: Handle, selected: Bool, place: @escaping (Double, Double) -> CGPoint) { self.handle = handle; self.selected = selected; self.place = place; freq = handle.freq; gain = handle.gain ?? handle.freq; on = handle.on ?? handle.freq }
        var body: some View {
            let live = handle.on == nil || on.value > 0.5
            Circle().fill(handle.color.opacity(live ? 1 : 0.25)).frame(width: (selected ? 21 : 16) * u, height: (selected ? 21 : 16) * u)
                .overlay(Text(handle.name).font(.rack(10.5 * u, .heavy)).foregroundStyle(.black))
                .overlay(Circle().strokeBorder(.white.opacity(selected ? 0.95 : 0.3), lineWidth: 1.5 * u)).shadow(color: handle.color.opacity(live ? 0.9 : 0), radius: 6 * u)
                .position(place(Double(freq.value), handle.gain == nil ? 0 : Double(gain.value)))
        }
    }
}

/// Multiband compressor window: transfer curve per band, live reduction, crossovers you can drag.
struct BandWindow: View {
    let model: RackModel
    let meters: MeterModel
    @ObservedObject var bands: ParamBox
    @Binding var selected: Int
    @State private var from: Float = 0
    @Environment(\.u) private var u
    static let names4 = ["Low", "Low Mid", "High Mid", "High"], names3 = ["Low", "Mid", "High"], colors: [Color] = [.ledGreen, .ledAmber, Color(red: 0.15, green: 0.75, blue: 1), Color(red: 0.85, green: 0.45, blue: 1)]
    var count: Int { bands.value > 3.5 ? 4 : 3 }
    var body: some View {
        VStack(spacing: 6 * u) {
            HStack(spacing: 2 * u) { ForEach(0..<count, id: \.self) { b in Cell(threshold: model[406 + b * 5], ratio: model[407 + b * 5], gain: model[410 + b * 5], color: Self.colors[count == 3 && b == 2 ? 2 : b], selected: b == selected, meters: meters, band: b).overlay(TouchSurface(began: { _, _ in selected = b; from = model[406 + b * 5].value }, moved: { a, p, s in model[406 + b * 5].set(from + Float((a.y - p.y) / s.height) * 60) }, doubleTap: { model[406 + b * 5].reset() })) } }
                .frame(minHeight: 108 * u).clipShape(RoundedRectangle(cornerRadius: 4 * u))
            HStack(spacing: 8 * u) { ForEach(0..<count, id: \.self) { b in Key(text: count == 4 ? Self.names4[b] : Self.names3[b], lit: b == selected, color: Self.colors[count == 3 && b == 2 ? 2 : b], width: 50, height: 28, fill: true) { selected = b } } }
        }
    }
    private struct Cell: View {
        @ObservedObject var threshold: ParamBox; @ObservedObject var ratio: ParamBox; @ObservedObject var gain: ParamBox
        let color: Color; let selected: Bool; @ObservedObject var meters: MeterModel; let band: Int
        @Environment(\.u) private var u
        var body: some View {
            let gr = withUnsafeBytes(of: meters.m.bandReduction) { $0.bindMemory(to: Float.self)[band] }
            let th = threshold.value, ra = ratio.value, gn = gain.value
            Canvas { c, s in
                for i in 1..<6 { var p = Path(); p.move(to: CGPoint(x: 0, y: s.height * CGFloat(i) / 6)); p.addLine(to: CGPoint(x: s.width, y: s.height * CGFloat(i) / 6)); p.move(to: CGPoint(x: s.width * CGFloat(i) / 6, y: 0)); p.addLine(to: CGPoint(x: s.width * CGFloat(i) / 6, y: s.height)); c.stroke(p, with: .color(.white.opacity(0.07)), lineWidth: 1) }
                func out(_ x: Float) -> Float { let o = x - th; return x - (o > 0 ? o * (1 - 1 / ra) : 0) + gn }
                func pt(_ x: Float) -> CGPoint { CGPoint(x: s.width * CGFloat((x + 60) / 60), y: s.height * CGFloat(1 - (out(x) + 60) / 66)) }
                var line = Path(); for i in 0...40 { let q = pt(-60 + 1.5 * Float(i)); if i == 0 { line.move(to: q) } else { line.addLine(to: q) } }
                var fill = line; fill.addLine(to: CGPoint(x: s.width, y: s.height)); fill.addLine(to: CGPoint(x: 0, y: s.height)); c.fill(fill, with: .color(color.opacity(selected ? 0.24 : 0.10))); c.stroke(line, with: .color(color), lineWidth: 2.2 * u)
                let k = pt(th); c.fill(Path(ellipseIn: CGRect(x: k.x - 7 * u, y: k.y - 7 * u, width: 14 * u, height: 14 * u)), with: .color(color))
                c.fill(Path(CGRect(x: s.width - 6 * u, y: 0, width: 4 * u, height: s.height * CGFloat(min(1, gr / 18)))), with: .color(.ledAmber))
                c.draw(Text(gr < 0.05 ? "0.0" : String(format: "-%.1f", gr)).font(.rack(12 * u)).foregroundStyle(gr > 0.1 ? Color.ledAmber : Color(white: 0.4)), at: CGPoint(x: 18 * u, y: 10 * u))
            }.background(Color(white: 0.03)).overlay(Rectangle().strokeBorder(color.opacity(selected ? 0.9 : 0.2), lineWidth: 1))
        }
    }
}

/// The singers, seen from the audience: left to right is position, height is the interval, size is level.
struct ChoirStage: View {
    let model: RackModel
    @ObservedObject var meters: MeterModel
    @ObservedObject var voices: ParamBox
    @ObservedObject var width: ParamBox
    @ObservedObject var harmony: ParamBox
    @Environment(\.u) private var u
    @Environment(\.style) private var style
    private static let notes = ["C", "C#", "D", "Eb", "E", "F", "F#", "G", "Ab", "A", "Bb", "B"]
    private var parts: Int { [1, 2, 2, 2, 2, 2, 3, 3, 4, 5, 1][min(10, max(0, Int(harmony.value)))] + (harmony.value > 9.5 ? (0..<4).filter { model[1411 + $0].value != 0 }.count : 0) }
    var body: some View {
        let hz = meters.m.choirHz, level = withUnsafeBytes(of: meters.m.modulePeak) { $0.bindMemory(to: Float.self)[28] }
        GlassWindow {
            Canvas { c, s in
                let n = max(1, Int(voices.value)), p = parts, glow = Double(min(1, max(0.25, (20 * log10(max(level, 1e-4)) + 50) / 44)))
                for r in 0..<3 { let y = s.height * (0.40 + 0.21 * CGFloat(r)); var a = Path(); a.move(to: CGPoint(x: s.width * 0.04, y: y + 14 * u)); a.addQuadCurve(to: CGPoint(x: s.width * 0.96, y: y + 14 * u), control: CGPoint(x: s.width / 2, y: y - 8 * u)); c.stroke(a, with: .color(.white.opacity(0.12)), lineWidth: 1) }
                for i in stride(from: n - 1, through: 0, by: -1) {
                    let spot = n < 2 ? 0 : (i % 2 == 1 ? 1.0 : -1.0) * (0.4 + 0.6 * Double(i / 2 + 1) / Double(max(1, (n + 1) / 2))), pan = min(1, max(-1, spot * Double(width.value) + Double(model[1443 + i].value)))
                    let part = i % p, x = s.width * CGFloat(0.5 + 0.44 * pan), y = s.height * (0.78 - 0.13 * CGFloat(part)) + CGFloat(i / 2 % 2) * 5 * u, k = CGFloat(max(0.25, (model[1427 + i].value + 40) / 40))
                    let tint = [style.accent, .ledGreen, .ledAmber, Color(red: 0.75, green: 0.6, blue: 1), Color(red: 1, green: 0.55, blue: 0.6)][part % 5].opacity(hz > 0 ? glow : 0.4)
                    c.fill(Path(ellipseIn: CGRect(x: x - 6 * u * k, y: y - 25 * u * k, width: 12 * u * k, height: 13 * u * k)), with: .color(tint)); var b = Path(); b.move(to: CGPoint(x: x - 12 * u * k, y: y + 9 * u * k)); b.addQuadCurve(to: CGPoint(x: x + 12 * u * k, y: y + 9 * u * k), control: CGPoint(x: x, y: y - 29 * u * k)); b.closeSubpath(); c.fill(b, with: .color(tint.opacity(0.8)))
                }
                do { let x = s.width / 2, y = s.height * 0.86; c.fill(Path(ellipseIn: CGRect(x: x - 7 * u, y: y - 29 * u, width: 14 * u, height: 15 * u)), with: .color(.white.opacity(hz > 0 ? 0.95 : 0.55))); var b = Path(); b.move(to: CGPoint(x: x - 14 * u, y: y + 10 * u)); b.addQuadCurve(to: CGPoint(x: x + 14 * u, y: y + 10 * u), control: CGPoint(x: x, y: y - 33 * u)); b.closeSubpath(); c.fill(b, with: .color(.white.opacity(hz > 0 ? 0.8 : 0.4))) }      // the lead singer
                let m = hz > 0 ? Int((69 + 12 * log2(hz / 440)).rounded()) : 0
                c.draw(Text(hz > 0 ? "HEARING  \(Self.notes[m % 12])\(m / 12 - 1)" : "SING ONE NOTE AT A TIME").font(.rack(13 * u)).foregroundStyle(hz > 0 ? style.accent : Color(white: 0.55)), at: CGPoint(x: s.width / 2, y: 9 * u))
            }.frame(minWidth: 230 * u, minHeight: 128 * u)
        }.accessibilityElement().accessibilityLabel("Choir stage").accessibilityValue("\(Int(voices.value)) singers")
    }
}

/// Scrolling program list on the reverb.
struct AlgorithmList: View {
    let model: RackModel
    @ObservedObject var box: ParamBox
    var height: CGFloat = 176
    @Environment(\.u) private var u
    private static let families = VMBridge.reverbFamilies
    var body: some View {
        let current = Int(box.value)
        ScrollViewReader { proxy in
            ScrollView(showsIndicators: false) {
                LazyVStack(alignment: .leading, spacing: 1 * u) {
                    ForEach(box.info.labels.indices, id: \.self) { i in
                        if i == 0 || Self.families[i] != Self.families[i - 1] { Text(Self.families[i].uppercased()).font(.rack(11 * u, .bold)).foregroundStyle(Color(red: 0.76, green: 0.6, blue: 1)).padding(.top, 5 * u).padding(.leading, 9 * u) }
                        Button { model.pickReverb(i) } label: {
                            Text(box.info.labels[i]).font(.rack(16 * u)).foregroundStyle(i == current ? Color(white: 0.04) : .ledGreen).lineLimit(1).frame(maxWidth: .infinity, minHeight: max(27 * u, 27), alignment: .leading).padding(.horizontal, 9 * u)
                                .background(RoundedRectangle(cornerRadius: 3 * u).fill(i == current ? AnyShapeStyle(LinearGradient(colors: [.ledGreen, .ledGreen.opacity(0.7)], startPoint: .top, endPoint: .bottom)) : AnyShapeStyle(Color.clear))).contentShape(Rectangle())
                        }.buttonStyle(.plain).id(i).accessibilityAddTraits(i == current ? .isSelected : [])
                    }
                }
            }
            .onAppear { proxy.scrollTo(current, anchor: .center) }.onChange(of: current) { _, n in withAnimation { proxy.scrollTo(n, anchor: .center) } }
        }
        .frame(height: height * u).padding(6 * u)
        .background(RoundedRectangle(cornerRadius: 6 * u).fill(Color(red: 0.02, green: 0.045, blue: 0.03))).overlay(RoundedRectangle(cornerRadius: 6 * u).strokeBorder(LinearGradient(colors: [.black, .white.opacity(0.28)], startPoint: .top, endPoint: .bottom), lineWidth: 2 * u))
    }
}
/// Which reverb controls act on the current algorithm. The rest are greyed out: nothing on this rack is for show.
enum ReverbUse {
    static func active(_ index: Int, algorithm a: Int, shimmer: Float) -> Bool {
        let names = MasteringAudioUnit.infoByAddress[1200]!.labels, families = VMBridge.reverbFamilies
        guard names.indices.contains(a) else { return true }
        let burst = names[a] == "Gated" || names[a] == "Reverse"
        switch index {
        case 17, 18, 10: return !burst
        case 23: return names[a] == "Frequency Shifting"
        case 21:
            if ["Octave Shimmer", "Fifth Shimmer", "Frequency Shifting"].contains(names[a]) { return false }
            return families[a] == "Granular" || ["Harmonic Shimmer", "Spectral Feedback", "Interstellar"].contains(names[a]) || shimmer > 0.001
        default: return true
        }
    }
}
