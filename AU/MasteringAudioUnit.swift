import AVFoundation
import AudioToolbox
import CoreAudioKit

func fourCC(_ s: String) -> FourCharCode { s.utf8.reduce(0) { ($0 << 8) | FourCharCode($1) } }

/// Vektur Mastering audio unit (aufx / vMst / Dmtp). The DSP lives in C++ behind `VMBridge`;
/// this class describes busses, parameters, latency and saved state. The app and the plug-in both use it.
public final class MasteringAudioUnit: AUAudioUnit, @unchecked Sendable {
    static let pluginDescription = AudioComponentDescription(componentType: kAudioUnitType_Effect, componentSubType: fourCC("vMst"),
                                                             componentManufacturer: fourCC("Dmtp"), componentFlags: 0, componentFlagsMask: 0)
    static let qualityAddress: AUParameterAddress = 1101
    static let stateKey = "vm.params", orderKey = "vm.order", versionKey = "vm.version", stateVersion = 1

    let dsp = VMBridge()
    private let inputBus: AUAudioUnitBus
    private let outputBus: AUAudioUnitBus
    private var _inputBusses: AUAudioUnitBusArray!
    private var _outputBusses: AUAudioUnitBusArray!
    private var _tree: AUParameterTree
    private var _currentPreset: AUAudioUnitPreset?
    /// Called on the main thread after a host restores a project or preset.
    var onStateRestored: (() -> Void)?

    public override init(componentDescription: AudioComponentDescription, options: AudioComponentInstantiationOptions = []) throws {
        guard let format = AVAudioFormat(standardFormatWithSampleRate: 48_000, channels: 2) else {
            throw NSError(domain: NSOSStatusErrorDomain, code: Int(kAudioUnitErr_FormatNotSupported))
        }
        inputBus = try AUAudioUnitBus(format: format)
        outputBus = try AUAudioUnitBus(format: format)
        _tree = Self.makeTree()
        try super.init(componentDescription: componentDescription, options: options)
        inputBus.maximumChannelCount = 2
        outputBus.maximumChannelCount = 2
        _inputBusses = AUAudioUnitBusArray(audioUnit: self, busType: .input, busses: [inputBus])
        _outputBusses = AUAudioUnitBusArray(audioUnit: self, busType: .output, busses: [outputBus])

        let bridge = dsp   // capture the bridge, never self, except weakly for the latency notice
        _tree.implementorValueObserver = { [weak self] param, value in
            bridge.setParameter(param.address, value: value)
            if param.address == Self.qualityAddress {
                DispatchQueue.main.async { self?.willChangeValue(forKey: "latency"); self?.didChangeValue(forKey: "latency") }
            }
        }
        _tree.implementorValueProvider = { bridge.value(forParameter: $0.address) }
        _tree.implementorStringFromValueCallback = { param, pointer in
            Self.format(param.address, pointer?.pointee ?? param.value)
        }
        maximumFramesToRender = 4096
    }

    // MARK: Parameters

    static let infos: [VMParameterInfo] = VMBridge.parameters
    static let infoByAddress = Dictionary(uniqueKeysWithValues: infos.map { ($0.address, $0) })
    static let moduleNames = ["Input", "EQ", "Compressor", "Vari-Mu", "Multiband", "Heat", "Transient", "Smash", "Clip", "Stereo", "Limiter", "Global", "Reverb", "Vocal", "Choir"]

    private static func makeTree() -> AUParameterTree {
        let groups: [AUParameterGroup] = moduleNames.indices.map { m in
            let params: [AUParameter] = infos.filter { $0.module == m }.map { i in
                var flags: AudioUnitParameterOptions = [.flag_IsReadable, .flag_IsWritable]
                if i.logarithmic { flags.insert(.flag_DisplayLogarithmic) }
                let unit: AudioUnitParameterUnit = !i.labels.isEmpty ? (i.labels == ["Off", "On"] ? .boolean : .indexed)
                    : i.unit == "Hz" ? .hertz : i.unit == "ms" ? .milliseconds : i.unit.hasPrefix("dB") ? .decibels : .generic
                let p = AUParameterTree.createParameter(withIdentifier: i.identifier.replacingOccurrences(of: ".", with: "_"), name: i.name, address: i.address,
                                                        min: i.minimum, max: i.maximum, unit: unit, unitName: nil, flags: flags,
                                                        valueStrings: i.labels.isEmpty ? nil : i.labels, dependentParameters: nil)
                p.value = i.defaultValue
                return p
            }
            return AUParameterTree.createGroup(withIdentifier: "module\(m)", name: moduleNames[m], children: params)
        }
        return AUParameterTree.createTree(withChildren: groups)
    }

    static func format(_ address: AUParameterAddress, _ v: AUValue) -> String {
        guard let i = infoByAddress[address] else { return "" }
        if !i.labels.isEmpty { return i.labels[min(i.labels.count - 1, max(0, Int((v - (i.identifier == "mb.bands" ? 3 : i.minimum)).rounded())))] }
        if i.unit == "Hz" { return abs(v) < 10 ? String(format: "%.2f Hz", v) : abs(v) >= 1000 ? String(format: "%.2f kHz", v / 1000) : String(format: "%.0f Hz", v) }
        if i.unit == "s" { return String(format: v < 10 ? "%.2f s" : "%.0f s", v) }
        if i.unit == "st" { return String(format: "%+.1f st", v) }
        if i.unit == "ct" { return String(format: "%.0f cents", v) }
        if i.unit == "ms" { return String(format: v < 10 ? "%.2f ms" : "%.0f ms", v) }
        if i.unit.hasPrefix("dB") { return String(format: "%.1f ", v) + i.unit }
        if i.unit == ":1" { return String(format: "%.1f:1", v) }
        if i.unit == "x" { return String(format: "%.2fx", v) }
        if (i.identifier.hasPrefix("eq.q") || i.identifier.hasPrefix("vocal.q")) { return String(format: "%.2f", v) }
        return String(format: "%.0f %%", v * 100)
    }

    public override var parameterTree: AUParameterTree? { get { _tree } set { if let t = newValue { _tree = t } } }
    func parameter(_ address: AUParameterAddress) -> AUParameter? { _tree.parameter(withAddress: address) }

    // MARK: Busses, latency, rendering

    public override var inputBusses: AUAudioUnitBusArray { _inputBusses }
    public override var outputBusses: AUAudioUnitBusArray { _outputBusses }
    public override var channelCapabilities: [NSNumber]? { [1, 1, 1, 2, 2, 2] }
    public override var canProcessInPlace: Bool { true }
    public override var latency: TimeInterval { Double(dsp.latencyFrames) / outputBus.format.sampleRate }
    public override var tailTime: TimeInterval { dsp.tailSeconds }     // 60 s stands for an endless tail (Freeze, Infinite)
    public override var shouldBypassEffect: Bool { didSet { dsp.bypass = shouldBypassEffect } }

    public override func allocateRenderResources() throws {
        try super.allocateRenderResources()
        guard inputBus.format.sampleRate == outputBus.format.sampleRate else {
            super.deallocateRenderResources()
            throw NSError(domain: NSOSStatusErrorDomain, code: Int(kAudioUnitErr_FormatNotSupported))
        }
        dsp.allocate(withSampleRate: outputBus.format.sampleRate, inputChannels: inputBus.format.channelCount,
                     outputChannels: outputBus.format.channelCount, maxFrames: maximumFramesToRender)
    }
    public override func deallocateRenderResources() { dsp.releaseResources(); super.deallocateRenderResources() }
    public override var internalRenderBlock: AUInternalRenderBlock { dsp.makeRenderBlock() }

    public override func supportedViewConfigurations(_ available: [AUAudioUnitViewConfiguration]) -> IndexSet { IndexSet(integersIn: 0..<available.count) }

    // MARK: State

    public override var supportsUserPresets: Bool { true }
    public override var factoryPresets: [AUAudioUnitPreset]? {
        VMBridge.factoryPresets.enumerated().map { let p = AUAudioUnitPreset(); p.number = $0.offset; p.name = $0.element.name; return p }
    }
    func applyFactoryPreset(_ index: Int) {
        for (address, value) in VMBridge.factoryPresets[index].values { parameter(address.uint64Value)?.value = value.floatValue }
        dsp.moduleOrder = VMBridge.defaultModuleOrder
        if let callback = onStateRestored { DispatchQueue.main.async(execute: callback) }
    }
    public override var currentPreset: AUAudioUnitPreset? {
        get { _currentPreset }
        set {
            guard let preset = newValue else { _currentPreset = nil; return }
            if preset.number >= 0, VMBridge.factoryPresets.indices.contains(preset.number) { applyFactoryPreset(preset.number); _currentPreset = preset }
            else if preset.number < 0, let state = try? presetState(for: preset) { fullState = state; _currentPreset = preset }
        }
    }
    public override var fullState: [String: Any]? {
        get {
            var state = super.fullState ?? [:]
            state[Self.stateKey] = Dictionary(uniqueKeysWithValues: Self.infos.map { ($0.identifier, NSNumber(value: dsp.value(forParameter: $0.address))) })
            state[Self.orderKey] = dsp.moduleOrder
            state[Self.versionKey] = Self.stateVersion
            return state
        }
        set {
            guard let state = newValue else { return }
            guard let values = state[Self.stateKey] as? [String: Any] else { super.fullState = state; return }
            for i in Self.infos {   // values missing from an older state return to their defaults
                let v = (values[i.identifier] as? NSNumber)?.floatValue ?? i.defaultValue
                parameter(i.address)?.value = v.isFinite ? min(i.maximum, max(i.minimum, v)) : i.defaultValue
            }
            if var order = state[Self.orderKey] as? [NSNumber] {   // modules newer than the saved project: voice modules go first, others last
                let missing = VMBridge.defaultModuleOrder.filter { !order.contains($0) }
                order = missing.filter { $0.intValue >= 13 } + order + missing.filter { $0.intValue < 13 }
                dsp.moduleOrder = order
            }
            _currentPreset = nil
            if let callback = onStateRestored { DispatchQueue.main.async(execute: callback) }
        }
    }
    /// Picks a reverb algorithm and its starting settings, as a hardware unit's program knob would.
    func selectReverb(_ algorithm: Int) {
        parameter(1200)?.value = AUValue(algorithm)
        for (address, value) in VMBridge.reverbStart(forAlgorithm: algorithm) { parameter(address.uint64Value)?.value = value.floatValue }
    }
    func selectChoirMode(_ mode: Int) {
        parameter(1400)?.value = AUValue(mode)
        for (address, value) in VMBridge.choirStart(forMode: mode) { parameter(address.uint64Value)?.value = value.floatValue }
    }
    func resetToDefaults() {
        for i in Self.infos { parameter(i.address)?.value = i.defaultValue }
        dsp.moduleOrder = VMBridge.defaultModuleOrder
        onStateRestored?()
    }
}
