import AudioToolbox
import SwiftUI

/// Plain engineering panel for hearing and checking the engine. The hardware rack replaces it in a later milestone.
struct TestPanel: View {
    @ObservedObject var model: PanelModel
    let meters: MeterModel
    @State private var open: Int?

    var body: some View {
        ScrollView {
            VStack(spacing: 10) {
                MeterStrip(meters: meters) { model.au.dsp.resetLoudness() }
                HStack {
                    Toggle("Compare with original (level-matched)", isOn: bool(1102)).font(.footnote)
                    Menu("Presets") {
                        ForEach(VMBridge.factoryPresets.indices, id: \.self) { i in Button(VMBridge.factoryPresets[i].name) { let p = AUAudioUnitPreset(); p.number = i; p.name = VMBridge.factoryPresets[i].name; model.au.currentPreset = p } }
                    }.font(.footnote).accessibilityIdentifier("presets")
                    Button("Reset all") { model.au.resetToDefaults() }.font(.footnote)
                }
                card(11, title: "Output and quality", movable: false)
                card(0, title: "Input", movable: false)
                ForEach(model.order, id: \.self) { card($0, title: MasteringAudioUnit.moduleNames[$0], movable: true) }
                card(10, title: "Limiter", movable: false)
                Text("Test panel. The rack interface is still to come.").font(.caption).foregroundStyle(.secondary)
            }
            .padding(12)
        }
        .background(Color(white: 0.08))
        .preferredColorScheme(.dark)
        .tint(.green)
    }

    private func bool(_ a: AUParameterAddress) -> Binding<Bool> {
        Binding(get: { (model.values[a] ?? 0) > 0.5 }, set: { model.set(a, $0 ? 1 : 0) })
    }
    private func card(_ module: Int, title: String, movable: Bool) -> some View {
        VStack(alignment: .leading, spacing: 8) {
            HStack(spacing: 14) {
                Button { open = open == module ? nil : module } label: {
                    HStack { Image(systemName: open == module ? "chevron.down" : "chevron.right"); Text(title).font(.headline); Spacer() }
                        .frame(minHeight: 44).contentShape(Rectangle())
                }.buttonStyle(.plain).accessibilityIdentifier("module-\(module)")
                if module != 0 && module != 11 { Reduction(meters: meters, module: module) }
                if movable {
                    Button { model.move(module, by: -1) } label: { Image(systemName: "arrow.up").frame(width: 36, height: 44) }.accessibilityLabel("Move \(title) earlier")
                    Button { model.move(module, by: 1) } label: { Image(systemName: "arrow.down").frame(width: 36, height: 44) }.accessibilityLabel("Move \(title) later")
                }
                if module != 0 && module != 11 { Toggle(title, isOn: bool(AUParameterAddress(1102 + module))).labelsHidden() }
            }
            if open == module {
                if module == 14 { ChoirPitch(meters: meters) }
                if module == 13 { VocalActivity(meters: meters) }
                ForEach(MasteringAudioUnit.infos.filter { $0.module == module && !(module == 11 && $0.address > 1101) }, id: \.address) { info in
                    if info.address == 1200 { AlgorithmRow(names: info.labels, selected: Int(model.values[1200] ?? 5)) { model.au.selectReverb($0); model.reload() } }
                    else if info.address == 1400 { ParameterRow(info: info, value: Binding(get: { model.values[1400] ?? 0 }, set: { model.au.selectChoirMode(Int($0)); model.reload() })) } else { ParameterRow(info: info, value: Binding(get: { model.values[info.address] ?? info.defaultValue }, set: { model.set(info.address, $0) })) }
                }
            }
        }
        .padding(.horizontal, 12).padding(.vertical, 4)
        .background(RoundedRectangle(cornerRadius: 10).fill(Color(white: 0.15)))
    }
}

private struct AlgorithmRow: View {
    let names: [String], selected: Int, pick: (Int) -> Void
    private static let families = VMBridge.reverbFamilies
    var body: some View {
        HStack {
            Text("Algorithm").font(.subheadline); Spacer()
            Menu(names.indices.contains(selected) ? names[selected] : "") {
                ForEach(["Acoustic", "Classic", "Shimmer", "Granular", "Spectral", "Vektur"], id: \.self) { family in
                    Section(family) { ForEach(names.indices.filter { Self.families[$0] == family }, id: \.self) { i in Button(names[i]) { pick(i) } } }
                }
            }.accessibilityIdentifier("reverb-algorithm")
        }
    }
}

private struct ParameterRow: View {
    let info: VMParameterInfo
    @Binding var value: AUValue
    var body: some View {
        if info.labels.count > 1 {
            HStack {
                Text(info.name).font(.subheadline); Spacer()
                Picker(info.name, selection: Binding(get: { Int((value - info.minimum).rounded()) }, set: { value = info.minimum + AUValue($0) })) {
                    ForEach(info.labels.indices, id: \.self) { Text(info.labels[$0]).tag($0) }
                }.labelsHidden()
            }
        } else {
            VStack(spacing: 0) {
                HStack { Text(info.name); Spacer(); Text(MasteringAudioUnit.format(info.address, value)).monospacedDigit().foregroundStyle(.green) }.font(.subheadline)
                Slider(value: position).accessibilityLabel(info.name).accessibilityValue(MasteringAudioUnit.format(info.address, value))
            }
            .contentShape(Rectangle())
            .onTapGesture(count: 2) { value = info.defaultValue }
        }
    }
    private var position: Binding<Float> {
        let lo = info.minimum, hi = info.maximum
        if info.logarithmic { return Binding(get: { log(max(value, lo) / lo) / log(hi / lo) }, set: { value = lo * pow(hi / lo, $0) }) }
        return Binding(get: { (value - lo) / (hi - lo) }, set: { value = lo + $0 * (hi - lo) })
    }
}

private struct ChoirPitch: View {
    @ObservedObject var meters: MeterModel
    var body: some View {
        let hz = meters.m.choirHz
        let note = hz > 0 ? Int((69 + 12 * log2(hz / 440)).rounded()) : 0
        Text(hz > 0 ? "Hearing \(["C", "C#", "D", "Eb", "E", "F", "F#", "G", "Ab", "A", "Bb", "B"][note % 12])\(note / 12 - 1)" : "Hearing no note").font(.caption).foregroundStyle(hz > 0 ? .green : .secondary)
    }
}

private struct VocalActivity: View {
    @ObservedObject var meters: MeterModel
    var body: some View {
        let v = meters.m.vocalReduction
        HStack { item("De-ess", v.0); item("Pop", v.1); item("Comp", v.2); item("Breath", v.3) }.font(.caption).monospacedDigit()
    }
    private func item(_ name: String, _ db: Float) -> some View { Text(name + String(format: " %.1f dB", db)).foregroundStyle(db > 0.5 ? .orange : .secondary).frame(maxWidth: .infinity, alignment: .leading) }
}

private struct Reduction: View {
    @ObservedObject var meters: MeterModel
    let module: Int
    var body: some View {
        let g = withUnsafeBytes(of: meters.m.gainReduction) { $0.bindMemory(to: Float.self)[module] }
        Text(g > 0.05 ? String(format: "-%.1f dB", g) : "").font(.caption).monospacedDigit().foregroundStyle(.orange).frame(width: 62, alignment: .trailing)
    }
}

private struct MeterStrip: View {
    @ObservedObject var meters: MeterModel
    let reset: () -> Void
    private func f(_ v: Double) -> String { v.isFinite ? String(format: "%.1f", v) : "--" }
    private func bar(_ label: String, _ linear: Float) -> some View {
        let db = 20 * log10(max(linear, 1e-5)), x = CGFloat(max(0, min(1, (db + 60) / 60)))
        return HStack {
            Text(label).font(.caption2).frame(width: 44, alignment: .leading)
            GeometryReader { g in
                ZStack(alignment: .leading) { Capsule().fill(Color(white: 0.2)); Capsule().fill(db > -1 ? Color.red : db > -9 ? .yellow : .green).frame(width: g.size.width * x) }
            }.frame(height: 7)
        }
    }
    var body: some View {
        let m = meters.m
        VStack(spacing: 6) {
            bar("In L", m.inPeak.0); bar("In R", m.inPeak.1); bar("Out L", m.outPeak.0); bar("Out R", m.outPeak.1)
            LazyVGrid(columns: [GridItem(.adaptive(minimum: 84))], spacing: 6) {
                cell("LUFS int", f(m.integrated)); cell("LUFS short", f(m.shortTerm)); cell("LUFS mom", f(m.momentary)); cell("True peak", f(m.truePeak))
                cell("Range LU", f(m.range)); cell("Crest dB", f(m.crest)); cell("Correlation", String(format: "%.2f", m.correlation)); cell("Match dB", String(format: "%+.1f", m.matchDb))
            }
            if m.phaseWarning != 0 { Text("Phase warning: this may lose level in mono.").font(.caption).foregroundStyle(.orange) }
            Button("Reset loudness", action: reset).font(.caption)
        }
        .padding(12).background(RoundedRectangle(cornerRadius: 10).fill(Color.black))
    }
    private func cell(_ t: String, _ v: String) -> some View { VStack { Text(v).font(.headline).monospacedDigit().foregroundStyle(.green); Text(t).font(.caption2).foregroundStyle(.secondary) } }
}
