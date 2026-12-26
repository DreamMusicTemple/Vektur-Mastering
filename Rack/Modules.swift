import SwiftUI

// The units of the MASTER page: the main controls of every module, as on the front of the hardware.

struct MasteringUnit: View {
    let model: RackModel
    @Environment(\.u) private var u
    var body: some View {
        RackUnit(title: "MASTERING", style: .mastering, meter: 10, expand: { model.page = .mastering }, meters: model.meters, chooseDials: true) {
            Flow(spacing: 8 * u) {
                Panel { HStack(spacing: 10 * u) { Knob(box: model[0], label: "INPUT", size: 88); Live(width: 206, height: 122) { LoudnessWindow(meters: model.meters) { model.au.dsp.resetLoudness() } } } }.grow(1.2)
                VStack(spacing: 8 * u) {
                    Live(width: 262, height: 150) { VUMeter(meters: model.meters) }
                    HStack(spacing: 6 * u) {
                        ToggleKey(box: model[1103], text: "EQ", width: 44); ToggleKey(box: model[1104], text: "COMP", width: 44); ToggleKey(box: model[1105], text: "VARI-MU", width: 44)
                        ToggleKey(box: model[1107], text: "HEAT", color: .ledAmber, width: 44); ToggleKey(box: model[1109], text: "SMASH", color: .ledAmber, width: 44); ToggleKey(box: model[1112], text: "LIMIT", width: 44)
                    }
                }.grow(1)
                Panel { HStack(alignment: .top, spacing: 8 * u) { VStack(spacing: 8 * u) { Knob(box: model[900], label: "WIDTH", size: 70); Live(width: 100, height: 72) { PhaseWindow(meters: model.meters) } }; VStack(spacing: 10 * u) { Knob(box: model[1100], label: "OUTPUT", size: 84); Live(width: 100, height: 46) { CompareKey(box: model[1102], meters: model.meters) } } } }.grow(0.5)
            }
        }
    }
}
/// Original against processed at the same loudness.
struct CompareKey: View {
    @ObservedObject var box: ParamBox
    @ObservedObject var meters: MeterModel
    var body: some View { ToggleKey(box: box, text: box.isOn ? String(format: "ORIGINAL\n%+.1f dB", meters.m.matchDb) : "MATCHED\nCOMPARE", color: .ledAmber, width: 92, height: 42) }
}

struct VocalUnit: View {
    let model: RackModel
    @Environment(\.u) private var u
    var body: some View {
        RackUnit(title: "VOCAL", style: .vocal, power: model[1115], meter: 13, expand: { model.page = .vocal }, meters: model.meters, chooseDials: true) {
            Flow(spacing: 8 * u) {
                Panel { HStack(spacing: 6 * u) { Knob(box: model[1351], label: "EQ FOCUS", low: "Warm", high: "Clear", showValue: false); Knob(box: model[1309], label: "DE-ESSER", low: "Soft", high: "Hard", showValue: false); Knob(box: model[1330], label: "PRESENCE", low: "0", high: "+12", showValue: false); Knob(box: model[1331], label: "AIR", low: "0", high: "+12", showValue: false) } }.grow(1)
                VocalWindow(model: model, meters: model.meters).frame(minWidth: 262 * u).grow(1.4)
                Panel { HStack(spacing: 8 * u) { VStack(spacing: 6 * u) { Knob(box: model[1332], label: "CLARITY", size: 52, showValue: false); Knob(box: model[1344], label: "DOUBLER", size: 52, showValue: false) }; Fader(box: model[1350], label: "OUTPUT", height: 132) } }.grow(0.3)
            }
        }
    }
}
/// The vocal display: its keys choose what it shows and edits.
struct VocalWindow: View {
    let model: RackModel
    let meters: MeterModel
    @State private var tab = 1
    @State private var band = 1
    @Environment(\.u) private var u
    var body: some View {
        VStack(spacing: 7 * u) {
            GlassWindow {
                Group {
                    if tab < 2 {
                        CurveView(model: model, module: 13, handles: tab == 0 ? [.init(freq: model[1301], gain: nil, on: nil, color: .ledGreen, name: "")] : (0..<3).map { .init(freq: model[1313 + 5 * $0], gain: model[1314 + 5 * $0], on: nil, color: BandWindow.colors[$0], name: "\($0 + 1)") }, range: 15, selected: tab == 0 ? .constant(0) : $band)
                    } else if tab == 2 {
                        HStack(spacing: 12 * u) { ReductionBar(meters: meters, read: { $0.vocalReduction.0 }, label: "ESS"); ReductionBar(meters: meters, read: { $0.vocalReduction.1 }, label: "POP"); ReductionBar(meters: meters, read: { $0.vocalReduction.2 }, label: "COMP"); Knob(box: model[1334], label: "THRESHOLD", size: 50); Knob(box: model[1335], label: "RATIO", size: 50) }
                    } else {
                        HStack(spacing: 8 * u) { Knob(box: model[1340], label: "DRIVE", size: 52); Knob(box: model[1341], label: "EXCITER", size: 52); Knob(box: model[1342], label: "FREQ", size: 52); Knob(box: model[1343], label: "SPARKLE", size: 52) }
                    }
                }.frame(maxWidth: .infinity, minHeight: 118 * u)
            }
            HStack(spacing: 6 * u) { ForEach(Array(["HPF", "EQ", "DYN", "EXCITE"].enumerated()), id: \.offset) { i, t in Key(text: t, lit: tab == i, color: .ledAmber, width: 50, height: 30, fill: true) { tab = i } } }
        }
    }
}

struct ChoirUnit: View {
    let model: RackModel
    var expandable = true
    @Environment(\.u) private var u
    var body: some View {
        RackUnit(title: "CHOIR", style: .choir, power: model[1116], meter: 14, expand: expandable ? { model.page = .choir } : nil, meters: model.meters, chooseDials: true) {
            Flow(spacing: 8 * u) {
                Panel { VStack(spacing: 7 * u) { Picklist(box: model[1400], label: "CHOIR MODE", width: 190) { model.pickChoir($0) }; Slide(box: model[1401], label: "VOICES", width: 190); Picklist(box: model[1408], label: "CHARACTER", width: 190) } }.grow(0.6)
                ChoirStage(model: model, meters: model.meters, voices: model[1401], width: model[1421], harmony: model[1410]).grow(1.4)
                Panel { VStack(spacing: 7 * u) { Picklist(box: model[1410], label: "HARMONY", width: 190); HStack(spacing: 6 * u) { Picklist(box: model[1416], label: "KEY", width: 84); Picklist(box: model[1415], label: "SCALE", width: 128) }; Slide(box: model[1417], label: "INTENSITY", width: 190) } }.grow(0.6)
                Panel { HStack(spacing: 4 * u) { Fader(box: model[1422], label: "LEAD", height: 124, capWidth: 36); Fader(box: model[1423], label: "CHOIR", height: 124, capWidth: 36) } }.grow(0.2)
            }
        }
    }
}

struct ReverbUnit: View {
    let model: RackModel
    @Environment(\.u) private var u
    var body: some View {
        RackUnit(title: "REVERB", style: .reverb, power: model[1114], meter: 12, expand: { model.page = .reverb }, meters: model.meters, chooseDials: true) {
            Flow(spacing: 8 * u) {
                AlgorithmList(model: model, box: model[1200]).frame(minWidth: 186 * u, idealWidth: 186 * u, maxWidth: .infinity).grow(0.4)
                Panel { HStack(spacing: 2 * u) { Knob(box: model[1204], label: "PRE-DELAY", size: 66); Knob(box: model[1205], label: "DECAY", size: 66); Knob(box: model[1206], label: "SIZE", size: 66); Knob(box: model[1209], label: "DAMPING", size: 66); Knob(box: model[1214], label: "MODULATION", size: 66) } }.grow(1)
                Panel("QUALITY") { QualityKeys(box: model[1201]) }.grow(0.1)
                Panel { HStack(spacing: 8 * u) { Knob(box: model[1222], label: "SHIMMER", size: 66); Fader(box: model[1203], label: "WET / DRY", height: 132) } }.grow(0.2)
            }
        }
    }
}
struct QualityKeys: View { @ObservedObject var box: ParamBox; @Environment(\.u) private var u
    var body: some View { VStack(spacing: 6 * u) { ForEach(Array(["Eco", "Studio", "Ultra", "Max"].enumerated()), id: \.offset) { i, t in Key(text: t, lit: Int(box.value) == i, color: .ledGreen, width: 66, height: 31) { box.set(Float(i)) } } } } }

struct DynamicsUnit: View {
    let model: RackModel
    @State private var band = 0
    @Environment(\.u) private var u
    var body: some View {
        RackUnit(title: "DYNAMICS", style: .dynamics, meter: 8, expand: { model.page = .dynamics }, meters: model.meters, chooseDials: true) {
            Flow(spacing: 8 * u) {
                Panel("TRANSIENT", power: model[1108]) { HStack(spacing: 4 * u) { Knob(box: model[600], label: "ATTACK", size: 64); Knob(box: model[601], label: "SUSTAIN", size: 64) } }.grow(0.5)
                Panel("MULTIBAND COMPRESSOR", power: model[1106]) { BandWindow(model: model, meters: model.meters, bands: model[400], selected: $band).frame(minWidth: 258 * u) }.grow(1.5)
                Panel("SATURATION / HEAT", power: model[1107]) { VStack(spacing: 5 * u) { Knob(box: model[501], size: 84); Picklist(box: model[500], width: 126) } }.grow(0.4)
                Panel("CLIPPER", power: model[1110]) { Knob(box: model[800], label: "DRIVE", size: 64) }.grow(0.3)
                Panel("SMASH", power: model[1109]) { Knob(box: model[700], label: "AMOUNT", size: 64) }.grow(0.3)
            }
        }
    }
}
