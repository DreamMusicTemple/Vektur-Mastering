import AudioToolbox
import Combine
import SwiftUI

/// Meter readings live in their own object, so 24 updates a second never redraw the controls.
@MainActor final class MeterModel: ObservableObject {
    @Published var m = VMMeters()
    @Published var scope: [CGPoint] = []
    var wantsScope = false
}

/// One parameter. Each control watches only its own, so turning a knob redraws a knob and not the rack.
@MainActor final class ParamBox: ObservableObject, Identifiable {
    let info: VMParameterInfo
    @Published private(set) var value: Float
    private unowned let model: RackModel
    nonisolated var id: ObjectIdentifier { ObjectIdentifier(self) }

    init(_ info: VMParameterInfo, model: RackModel) { self.info = info; self.model = model; value = info.defaultValue }
    func receive(_ v: Float) { if v != value { value = v } }
    func set(_ v: Float) { let x = min(info.maximum, max(info.minimum, v)); value = x; model.send(info.address, x) }
    func reset() { set(info.defaultValue) }
    var isOn: Bool { value > 0.5 }
    func toggle() { set(isOn ? 0 : 1) }
    var text: String { MasteringAudioUnit.format(info.address, value) }
    /// 0...1 along the knob, logarithmic where the parameter is.
    var position: Double {
        get {
            let lo = Double(info.minimum), hi = Double(info.maximum), v = Double(value)
            return info.logarithmic ? log(max(v, lo) / lo) / log(hi / lo) : (v - lo) / (hi - lo)
        }
        set {
            let lo = Double(info.minimum), hi = Double(info.maximum), p = min(1, max(0, newValue))
            set(Float(info.logarithmic ? lo * pow(hi / lo, p) : lo + p * (hi - lo)))
        }
    }
    var isBipolar: Bool { info.minimum < 0 && info.maximum > 0 && info.minimum == -info.maximum }
}

enum RackPage: String, CaseIterable { case master, vocal, choir, reverb, dynamics, presets, mastering }

@MainActor final class RackModel: ObservableObject {
    let au: MasteringAudioUnit
    let meters = MeterModel()
    let presets = PresetStore()
    @Published var order: [Int] = []
    @Published var page: RackPage = .master
    @Published var dialsFor: DialModule?         // the module whose dials are being chosen
    @Published var presetName = "Init"
    @Published var presetNote = "Every module at its default setting."
    @Published var slot = 0                      // A = 0, B = 1
    private var slots: [UserPreset?] = [nil, nil]
    private(set) var boxes: [AUParameterAddress: ParamBox] = [:]
    let edited = PassthroughSubject<Int, Never>()   // module number whose parameters changed
    private var token: AUParameterObserverToken?
    private var timer: Timer?

    init(audioUnit: MasteringAudioUnit) {
        au = audioUnit
        for i in MasteringAudioUnit.infos { boxes[i.address] = ParamBox(i, model: self) }
        reload()
        token = au.parameterTree?.token(byAddingParameterObserver: { [weak self] address, value in
            DispatchQueue.main.async { MainActor.assumeIsolated { self?.boxes[address]?.receive(value); self?.edited.send(Int(address) / 100) } }
        })
        au.onStateRestored = { [weak self] in MainActor.assumeIsolated { self?.reload() } }
    }
    subscript(_ address: Int) -> ParamBox { boxes[AUParameterAddress(address)]! }
    static func power(_ module: Int) -> Int { 1102 + module }

    func reload() {
        for (address, box) in boxes { box.receive(au.dsp.value(forParameter: address)) }
        order = au.dsp.moduleOrder.map(\.intValue)
        for m in 0..<15 { edited.send(m) }
    }
    func send(_ address: AUParameterAddress, _ value: Float) {
        guard let p = au.parameter(address) else { return }
        if let token { p.setValue(value, originator: token) } else { p.value = value }
        edited.send(Int(address) / 100)
    }
    func move(_ module: Int, by step: Int) {
        guard let i = order.firstIndex(of: module), order.indices.contains(i + step) else { return }
        order.swapAt(i, i + step)
        au.dsp.moduleOrder = order.map { NSNumber(value: $0) }
    }
    func pickReverb(_ i: Int) { au.selectReverb(i); reload() }
    func pickChoir(_ i: Int) { au.selectChoirMode(i); reload() }

    // MARK: presets and snapshots
    func capture(name: String) -> UserPreset {
        UserPreset(name: name, values: Dictionary(uniqueKeysWithValues: boxes.values.map { ($0.info.identifier, Double($0.value)) }), order: order)
    }
    func apply(_ p: UserPreset) {
        for box in boxes.values { let v = p.values[box.info.identifier].map { Float($0) } ?? box.info.defaultValue; au.parameter(box.info.address)?.value = min(box.info.maximum, max(box.info.minimum, v)) }
        if p.order.count == order.count { au.dsp.moduleOrder = p.order.map { NSNumber(value: $0) } }
        reload()
    }
    func load(factory i: Int) {
        let f = VMBridge.factoryPresets[i]
        let p = AUAudioUnitPreset(); p.number = i; p.name = f.name
        au.currentPreset = p
        reload(); presetName = f.name; presetNote = f.summary
    }
    func load(user p: UserPreset) { apply(p); presetName = p.name; presetNote = "Your preset." }
    /// A/B: the other slot keeps what you leave behind. An empty slot starts as a copy.
    func switchSlot() {
        slots[slot] = capture(name: presetName); slot = 1 - slot
        if let other = slots[slot] { apply(other); presetName = other.name }
    }

    func setVisible(_ visible: Bool) {
        timer?.invalidate(); timer = nil
        guard visible else { return }
        let t = Timer(timeInterval: 1.0 / 24, repeats: true) { [weak self] _ in MainActor.assumeIsolated { self?.poll() } }
        RunLoop.main.add(t, forMode: .common)
        timer = t
    }
    private func poll() {
        meters.m = au.dsp.meters()
        guard meters.wantsScope else { return }
        var l = [Float](repeating: 0, count: 256), r = l
        au.dsp.scopeLeft(&l, right: &r, count: 256)
        meters.scope = (0..<256).map { CGPoint(x: CGFloat(r[$0] - l[$0]) * 0.7071, y: CGFloat(l[$0] + r[$0]) * 0.7071) }
    }
    func curve(module: Int, path: Int = 0, points: Int = 140) -> [Float] {
        let hz = (0..<points).map { Float(20 * pow(1000, Double($0) / Double(points - 1))) }
        var db = [Float](repeating: 0, count: points)
        au.dsp.response(ofModule: module, path: path, frequencies: hz, count: points, into: &db)
        return db
    }
}

/// Recomputes an EQ curve at most once per screen update, however many parameters move.
@MainActor final class CurveModel: ObservableObject {
    @Published var db: [Float] = []
    private var bag: AnyCancellable?
    private var pending = false
    func start(_ model: RackModel, module: Int) {
        guard bag == nil else { return }
        db = model.curve(module: module)
        bag = model.edited.filter { $0 == module }.sink { [weak self, weak model] _ in
            guard let self, !self.pending else { return }
            self.pending = true
            DispatchQueue.main.async { [weak self, weak model] in
                MainActor.assumeIsolated { guard let self, let model else { return }; self.pending = false; self.db = model.curve(module: module) }
            }
        }
    }
}

// MARK: - User presets: versioned, validated JSON files

struct UserPreset: Codable, Identifiable, Equatable {
    static let formatName = "vektur.mastering.preset", currentVersion = 1
    var format = UserPreset.formatName
    var version = UserPreset.currentVersion
    var name: String
    var values: [String: Double]
    var order: [Int]
    var id: String { name }
}
struct PresetError: LocalizedError { let errorDescription: String? }

@MainActor final class PresetStore: ObservableObject {
    @Published private(set) var user: [UserPreset] = []
    private let folder: URL = {
        let u = FileManager.default.urls(for: .applicationSupportDirectory, in: .userDomainMask)[0].appendingPathComponent("Presets", isDirectory: true)
        try? FileManager.default.createDirectory(at: u, withIntermediateDirectories: true)
        return u
    }()
    init() {
        let files = (try? FileManager.default.contentsOfDirectory(at: folder, includingPropertiesForKeys: nil)) ?? []
        user = files.compactMap { try? Self.decode(Data(contentsOf: $0)) }.sorted { $0.name.localizedStandardCompare($1.name) == .orderedAscending }
    }
    /// Refuses anything that is not a preset this version understands, and drops values it does not know.
    static func decode(_ data: Data) throws -> UserPreset {
        guard data.count < 1_000_000, var p = try? JSONDecoder().decode(UserPreset.self, from: data), p.format == UserPreset.formatName else { throw PresetError(errorDescription: "This is not a Vektur Mastering preset.") }
        guard p.version <= UserPreset.currentVersion else { throw PresetError(errorDescription: "This preset was made with a newer version of the app.") }
        let known = Set(MasteringAudioUnit.infos.map(\.identifier))
        p.values = p.values.filter { known.contains($0.key) && $0.value.isFinite }
        guard !p.values.isEmpty else { throw PresetError(errorDescription: "This preset has no usable settings.") }
        p.name = clean(p.name)
        return p
    }
    static func clean(_ s: String) -> String { let t = s.components(separatedBy: CharacterSet(charactersIn: "/\\:\n\r")).joined(separator: " ").trimmingCharacters(in: .whitespaces); return t.isEmpty ? "Untitled" : String(t.prefix(60)) }
    static func encode(_ p: UserPreset) throws -> Data { let e = JSONEncoder(); e.outputFormatting = [.prettyPrinted, .sortedKeys]; return try e.encode(p) }
    private func url(_ name: String) -> URL { folder.appendingPathComponent(name + ".json") }

    func save(_ preset: UserPreset) throws {
        var p = preset; p.name = Self.clean(p.name)
        try Self.encode(p).write(to: url(p.name), options: .atomic)
        user.removeAll { $0.name == p.name }; user.append(p)
        user.sort { $0.name.localizedStandardCompare($1.name) == .orderedAscending }
    }
    func delete(_ name: String) { try? FileManager.default.removeItem(at: url(name)); user.removeAll { $0.name == name } }
    func rename(_ old: String, to new: String) throws {
        guard var p = user.first(where: { $0.name == old }) else { return }
        let n = Self.clean(new); guard n != old else { return }
        guard !user.contains(where: { $0.name == n }) else { throw PresetError(errorDescription: "You already have a preset called \(n).") }
        p.name = n; try save(p); delete(old)
    }
    func importFile(_ u: URL) throws -> UserPreset {
        let scoped = u.startAccessingSecurityScopedResource(); defer { if scoped { u.stopAccessingSecurityScopedResource() } }
        var p = try Self.decode(Data(contentsOf: u)); let base = p.name; var n = 2
        while user.contains(where: { $0.name == p.name }) { p.name = "\(base) \(n)"; n += 1 }
        try save(p); return p
    }
}
