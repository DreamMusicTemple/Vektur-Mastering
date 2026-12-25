import AudioToolbox
import SwiftUI

/// Meter readings live in their own object, so 20 updates a second never redraw the controls.
@MainActor final class MeterModel: ObservableObject { @Published var m = VMMeters() }

@MainActor final class PanelModel: ObservableObject {
    let au: MasteringAudioUnit
    let meters = MeterModel()
    @Published var values: [AUParameterAddress: AUValue] = [:]
    @Published var order: [Int] = []
    private var token: AUParameterObserverToken?
    private var timer: Timer?

    init(audioUnit: MasteringAudioUnit) {
        au = audioUnit
        reload()
        token = au.parameterTree?.token(byAddingParameterObserver: { [weak self] address, value in
            DispatchQueue.main.async { MainActor.assumeIsolated { self?.values[address] = value } }
        })
        au.onStateRestored = { [weak self] in MainActor.assumeIsolated { self?.reload() } }
    }
    func reload() {
        values = Dictionary(uniqueKeysWithValues: MasteringAudioUnit.infos.map { ($0.address, au.dsp.value(forParameter: $0.address)) })
        order = au.dsp.moduleOrder.map(\.intValue)
    }
    func set(_ address: AUParameterAddress, _ value: AUValue) {
        values[address] = value
        guard let p = au.parameter(address) else { return }
        if let token { p.setValue(value, originator: token) } else { p.value = value }
    }
    func move(_ module: Int, by step: Int) {
        guard let i = order.firstIndex(of: module), order.indices.contains(i + step) else { return }
        order.swapAt(i, i + step)
        au.dsp.moduleOrder = order.map { NSNumber(value: $0) }
    }
    func setVisible(_ visible: Bool) {
        timer?.invalidate(); timer = nil
        guard visible else { return }
        let t = Timer(timeInterval: 0.05, repeats: true) { [weak self] _ in
            MainActor.assumeIsolated { guard let self else { return }; self.meters.m = self.au.dsp.meters() }
        }
        RunLoop.main.add(t, forMode: .common)
        timer = t
    }
}
