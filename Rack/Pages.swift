import SwiftUI

// Expanded pages: every parameter of a module, in groups, in the same hardware style.

/// A titled group of automatic controls.
struct Group_: View {
    let model: RackModel; let title: String; var power: Int?; let addresses: [Int]; var size: CGFloat = 66; var enabled: (Int) -> Bool = { _ in true }
    @Environment(\.u) private var u
    var body: some View {
        Panel(title, power: power.map { model[$0] }) { Flow(spacing: 6 * u) { ForEach(addresses, id: \.self) { a in AutoControl(box: model[a], size: size, enabled: enabled(a)) } } }
    }
}
struct PageHeader: View {
    let title: String; let model: RackModel; let style: ModuleStyle; var power: Int?
    @Environment(\.u) private var u
    var body: some View { HStack(spacing: 10 * u) { Key(text: "◀  RACK", width: 86, height: 36) { model.page = .master }; Spacer() }.environment(\.style, style) }
}

struct MasteringPage: View {
    @ObservedObject var model: RackModel
    @State private var band = 2
    @Environment(\.u) private var u
    var body: some View {
        RackUnit(title: "EQUALISER", style: .mastering, power: model[1103], chooseDials: true) {
            VStack(spacing: 8 * u) {
                GlassWindow { CurveView(model: model, module: 1, handles: Self.handles(model), selected: $band).frame(height: 230 * u) }
                HStack(spacing: 6 * u) { ForEach(0..<8, id: \.self) { b in Key(text: "\(b + 1)", lit: b == band, color: Self.hue(b), width: 40, height: 32, fill: true) { band = b } } }
                Panel { Flow(spacing: 6 * u) { ForEach(0..<9, id: \.self) { k in AutoControl(box: model[100 + band * 9 + k], label: ["BAND", "TYPE", "FREQUENCY", "GAIN", "Q", "SLOPE", "CHANNEL", "DYNAMIC", "DYN THRESH"][k], enabled: enabled(k)) } } }.id(band)
            }
        }
        RackUnit(title: "COMPRESSOR", style: .mastering, power: model[1104], meters: model.meters) { HStack(spacing: 8 * u) { Panel { Flow(spacing: 6 * u) { ForEach(200..<212, id: \.self) { AutoControl(box: model[$0]) } } }; ReductionBar(meters: model.meters, read: { $0.reduction(2) }) } }
        RackUnit(title: "VARI-MU", style: .mastering, power: model[1105]) { HStack(spacing: 8 * u) { ReductionDial(meters: model.meters).frame(width: 190 * u, height: 130 * u); Panel { Flow(spacing: 6 * u) { ForEach(300..<308, id: \.self) { AutoControl(box: model[$0]) } } } } }
        RackUnit(title: "STEREO & INPUT", style: .mastering, power: model[1111]) { Flow(spacing: 8 * u) { Vectorscope(meters: model.meters).grow(0); Group_(model: model, title: "STEREO FIELD", addresses: [900, 901, 902]); Panel { Live(width: 110, height: 90) { PhaseWindow(meters: model.meters) } }.grow(0.3); Group_(model: model, title: "INPUT", addresses: [0, 1, 2, 3]) } }
        RackUnit(title: "LIMITER & OUTPUT", style: .mastering, power: model[1112], meter: 10, meters: model.meters) { HStack(spacing: 8 * u) { Panel { Flow(spacing: 6 * u) { ForEach(Array(1000..<1007) + [1100, 1101], id: \.self) { AutoControl(box: model[$0]) } } }; ReductionBar(meters: model.meters, read: { $0.reduction(10) }) } }
        ChainUnit(model: model)
    }
    private func enabled(_ k: Int) -> Bool { let t = Int(model[101 + band * 9].value); return k == 3 || k == 7 || k == 8 ? t < 3 : k == 5 ? t == 3 || t == 4 : true }
    static func hue(_ b: Int) -> Color { Color(hue: 0.28 + 0.085 * Double(b), saturation: 0.75, brightness: 1) }
    static func handles(_ m: RackModel) -> [CurveView.Handle] { (0..<8).map { b in CurveView.Handle(freq: m[102 + b * 9], gain: m[103 + b * 9], on: m[100 + b * 9], color: hue(b), name: "\(b + 1)") } }
}
/// The vari-mu's own meter: a gain-reduction needle resting at the right.
struct ReductionDial: View {
    @ObservedObject var meters: MeterModel
    @Environment(\.u) private var u
    var body: some View {
        let gr = Double(meters.m.reduction(3)), a = 42 - 84 * min(1, gr / 20)
        ZStack {
            RoundedRectangle(cornerRadius: 6 * u).fill(RadialGradient(colors: [Color(red: 0.95, green: 0.95, blue: 0.86), Color(red: 0.72, green: 0.76, blue: 0.66)], center: .bottom, startRadius: 0, endRadius: 170 * u))
            GeometryReader { g in
                let s = g.size, o = CGPoint(x: s.width / 2, y: s.height * 1.15), r = s.height * 0.86
                Canvas { c, _ in
                    for v in [0.0, 2, 4, 6, 10, 15, 20] { let q = (42 - 84 * v / 20) * .pi / 180; var p = Path(); p.move(to: CGPoint(x: o.x + r * sin(q), y: o.y - r * cos(q))); p.addLine(to: CGPoint(x: o.x + (r + 8 * u) * sin(q), y: o.y - (r + 8 * u) * cos(q))); c.stroke(p, with: .color(.black), lineWidth: 1.5 * u); c.draw(Text("\(Int(v))").font(.rack(13 * u, .bold)).foregroundStyle(.black), at: CGPoint(x: o.x + (r + 17 * u) * sin(q), y: o.y - (r + 17 * u) * cos(q))) }
                    c.draw(Text("GAIN REDUCTION  dB").font(.rack(11 * u, .bold)).foregroundStyle(.black), at: CGPoint(x: s.width / 2, y: s.height * 0.78))
                }
                Path { p in p.move(to: o); p.addLine(to: CGPoint(x: o.x, y: o.y - r - 5 * u)) }.stroke(Color(red: 0.6, green: 0.05, blue: 0.03), lineWidth: 1.8 * u).rotationEffect(.degrees(a), anchor: UnitPoint(x: 0.5, y: 1.15)).animation(.linear(duration: 0.09), value: a)
            }
        }.clipShape(RoundedRectangle(cornerRadius: 6 * u)).padding(7 * u).background(RoundedRectangle(cornerRadius: 9 * u).fill(Color(white: 0.06)))
        .accessibilityElement().accessibilityLabel("Vari-Mu gain reduction").accessibilityValue(String(format: "%.1f decibels", gr))
    }
}
/// The real processing order. Moving a row moves the module in the signal path.
struct ChainUnit: View {
    @ObservedObject var model: RackModel
    @Environment(\.u) private var u
    var body: some View {
        RackUnit(title: "SIGNAL CHAIN", style: .chassis) {
            VStack(spacing: 5 * u) {
                Legend("INPUT  ▶  top to bottom  ▶  OUTPUT  ▶  LIMITER", 13, color: Color(white: 0.7))
                ForEach(Array(model.order.enumerated()), id: \.element) { i, m in
                    HStack(spacing: 10 * u) {
                        Legend("\(i + 1)", 15, color: Color(white: 0.55)).frame(width: 26 * u)
                        Legend(MasteringAudioUnit.moduleNames[m].uppercased(), 16).frame(maxWidth: .infinity, alignment: .leading)
                        PowerLamp(box: model[RackModel.power(m)])
                        Key(text: "▲", width: 46, height: 36) { withAnimation { model.move(m, by: -1) } }.disabled(i == 0).accessibilityLabel("Move \(MasteringAudioUnit.moduleNames[m]) earlier")
                        Key(text: "▼", width: 46, height: 36) { withAnimation { model.move(m, by: 1) } }.disabled(i == model.order.count - 1).accessibilityLabel("Move \(MasteringAudioUnit.moduleNames[m]) later")
                    }.padding(.horizontal, 10 * u).padding(.vertical, 3 * u).background(RoundedRectangle(cornerRadius: 5 * u).fill(.black.opacity(0.28)))
                }
            }
        }
    }
}

struct VocalPage: View {
    let model: RackModel
    @State private var band = 0
    @Environment(\.u) private var u
    var body: some View {
        RackUnit(title: "VOCAL TONE", style: .vocal, power: model[1115], meter: 13, meters: model.meters, chooseDials: true) {
            VStack(spacing: 8 * u) {
                GlassWindow { CurveView(model: model, module: 13, handles: (0..<3).map { CurveView.Handle(freq: model[1313 + 5 * $0], gain: model[1314 + 5 * $0], on: nil, color: BandWindow.colors[$0], name: "\($0 + 1)") }, range: 15, selected: $band).frame(height: 200 * u) }
                Flow(spacing: 8 * u) {
                    Panel("EQ BAND \(band + 1)") { VStack(spacing: 6 * u) { HStack(spacing: 6 * u) { ForEach(0..<3, id: \.self) { b in Key(text: "\(b + 1)", lit: b == band, color: BandWindow.colors[b], width: 44, height: 30) { band = b } } }; HStack(spacing: 4 * u) { ForEach(0..<5, id: \.self) { k in AutoControl(box: model[1313 + band * 5 + k], label: ["FREQ", "GAIN", "Q", "DYNAMIC", "DYN THRESH"][k], size: 60) } } }.id(band) }
                    Group_(model: model, title: "HIGH-PASS", addresses: [1301, 1302])
                    Group_(model: model, title: "TONE", addresses: [1351, 1328, 1329, 1330, 1331, 1332, 1333])
                }
            }
        }
        RackUnit(title: "VOCAL DYNAMICS", style: .vocal) {
            Flow(spacing: 8 * u) {
                Panel("DE-ESSER") { HStack(spacing: 6 * u) { Flow(spacing: 6 * u) { ForEach(1304..<1313, id: \.self) { AutoControl(box: model[$0], size: 60) } }; ReductionBar(meters: model.meters, read: { $0.vocalReduction.0 }) } }.grow(2)
                Panel("DE-PLOSIVE") { HStack(spacing: 6 * u) { Knob(box: model[1303], label: "AMOUNT", size: 60); ReductionBar(meters: model.meters, read: { $0.vocalReduction.1 }) } }.grow(0.4)
                Panel("COMPRESSOR") { HStack(spacing: 6 * u) { Flow(spacing: 6 * u) { ForEach(1334..<1340, id: \.self) { AutoControl(box: model[$0], size: 60) } }; ReductionBar(meters: model.meters, read: { $0.vocalReduction.2 }) } }.grow(1.6)
            }
        }
        RackUnit(title: "VOCAL COLOUR & SPACE", style: .vocal) { Flow(spacing: 8 * u) { Group_(model: model, title: "HARMONICS", addresses: Array(1340..<1344), size: 60); Group_(model: model, title: "DOUBLER", addresses: Array(1344..<1349), size: 60); Group_(model: model, title: "LEVEL & SENDS", addresses: [1300, 1349, 1352, 1350], size: 60) } }
    }
}

struct ChoirPage: View {
    let model: RackModel
    @Environment(\.u) private var u
    var body: some View {
        ChoirUnit(model: model, expandable: false)
        RackUnit(title: "SINGERS", style: .choir) { Flow(spacing: 8 * u) { Group_(model: model, title: "VARIATION", addresses: [1402, 1403, 1404, 1405, 1406], size: 60); Group_(model: model, title: "VOICE", addresses: [1407, 1409, 1418, 1419], size: 60); Group_(model: model, title: "SPACE", addresses: [1420, 1421, 1424, 1426, 1425], size: 60) } }
        RackUnit(title: "CUSTOM HARMONY", style: .choir) { VStack(spacing: 6 * u) { CustomNote(harmony: model[1410]); Flow(spacing: 8 * u) { ForEach(1411..<1415, id: \.self) { a in Picklist(box: model[a], label: "PART \(a - 1410)", width: 130) { model[a].set(Float($0 - 14)); model[1410].set(10) } } } } }
        RackUnit(title: "SINGER LEVELS & POSITIONS", style: .choir) {
            VStack(spacing: 6 * u) { ForEach([0, 8], id: \.self) { first in Flow(spacing: 6 * u) { ForEach(first..<(first + 8), id: \.self) { i in VStack(spacing: 6 * u) { Fader(box: model[1427 + i], label: "\(i + 1)", height: 110, capWidth: 34); Knob(box: model[1443 + i], size: 38, showValue: false) }.padding(4 * u) } } } }
        }
    }
}
struct CustomNote: View { @ObservedObject var harmony: ParamBox; var body: some View { Legend(harmony.value > 9.5 ? "CUSTOM HARMONY IS ACTIVE. STEPS FOLLOW THE SCALE; WITH CHROMATIC THEY ARE SEMITONES." : "SETTING A PART SWITCHES HARMONY TO CUSTOM.", 12.5, color: Color(white: 0.75)) } }

struct ReverbPage: View {
    let model: RackModel
    @ObservedObject var algorithm: ParamBox
    @ObservedObject var shimmer: ParamBox
    @Environment(\.u) private var u
    init(model: RackModel) { self.model = model; algorithm = model[1200]; shimmer = model[1222] }
    var body: some View {
        let use: (Int) -> Bool = { ReverbUse.active($0 - 1200, algorithm: Int(algorithm.value), shimmer: shimmer.value) }
        RackUnit(title: "REVERB", style: .reverb, power: model[1114], meter: 12, meters: model.meters, chooseDials: true) {
            Flow(spacing: 8 * u) {
                AlgorithmList(model: model, box: algorithm, height: 470).frame(minWidth: 210 * u, idealWidth: 210 * u, maxWidth: .infinity).grow(0.3)
                VStack(spacing: 8 * u) {
                    Group_(model: model, title: "TIME & SPACE", addresses: [1204, 1205, 1206, 1207, 1208], enabled: use)
                    Group_(model: model, title: "TONE", addresses: [1209, 1210, 1217, 1218, 1224], enabled: use)
                    Group_(model: model, title: "MOTION", addresses: [1214, 1215, 1216, 1220], enabled: use)
                }.grow(1)
                VStack(spacing: 8 * u) { Panel("QUALITY") { QualityKeys(box: model[1201]) }; Panel { Fader(box: model[1203], label: "WET / DRY", height: 170) } }.grow(0.1)
            }
        }
        RackUnit(title: "REFLECTIONS, SHIMMER & ROUTING", style: .reverb) { Flow(spacing: 8 * u) { Group_(model: model, title: "EARLY / LATE", addresses: [1211, 1212, 1213], enabled: use); Group_(model: model, title: "SHIMMER & FEEDBACK", addresses: [1222, 1221, 1223, 1219], enabled: use); Group_(model: model, title: "ROUTING", addresses: [1202, 1225]) } }
    }
}

struct DynamicsPage: View {
    let model: RackModel
    @ObservedObject var bands: ParamBox
    @State private var band = 0
    @Environment(\.u) private var u
    init(model: RackModel) { self.model = model; bands = model[400] }
    var body: some View {
        RackUnit(title: "MULTIBAND COMPRESSOR", style: .dynamics, power: model[1106], meter: 4, meters: model.meters, chooseDials: true) {
            VStack(spacing: 8 * u) {
                BandWindow(model: model, meters: model.meters, bands: bands, selected: $band).frame(minHeight: 200 * u)
                Flow(spacing: 8 * u) {
                    Panel("BAND \(min(band, bands.value > 3.5 ? 3 : 2) + 1)") { HStack(spacing: 4 * u) { ForEach(0..<5, id: \.self) { k in AutoControl(box: model[406 + min(band, 3) * 5 + k], label: ["THRESHOLD", "RATIO", "ATTACK", "RELEASE", "GAIN"][k], size: 62) } }.id(band) }
                    Group_(model: model, title: "CROSSOVERS", addresses: [400, 401, 402, 403, 404, 405], size: 58, enabled: { $0 != 403 || bands.value > 3.5 })
                }
            }
        }
        RackUnit(title: "TRANSIENT & HEAT", style: .dynamics, meter: 5, meters: model.meters) { Flow(spacing: 8 * u) { Group_(model: model, title: "TRANSIENT", power: 1108, addresses: Array(600..<604)); Group_(model: model, title: "HEAT", power: 1107, addresses: Array(500..<507)) } }
        RackUnit(title: "SMASH & CLIPPER", style: .dynamics, meter: 8, meters: model.meters) {
            Flow(spacing: 8 * u) {
                Panel("SMASH", power: model[1109]) { HStack(spacing: 6 * u) { Flow(spacing: 6 * u) { ForEach(700..<706, id: \.self) { AutoControl(box: model[$0]) } }; ReductionBar(meters: model.meters, read: { $0.reduction(7) }) } }
                Panel("CLIPPER", power: model[1110]) { HStack(spacing: 6 * u) { Flow(spacing: 6 * u) { ForEach(800..<806, id: \.self) { AutoControl(box: model[$0]) } }; ReductionBar(meters: model.meters, read: { $0.reduction(8) }, label: "CLIP") } }
            }
        }
    }
}
