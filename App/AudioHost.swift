import AVFoundation
import SwiftUI

/// Standalone audio: a looping file or a generated beat, through the same audio unit class the plug-in uses.
@MainActor final class AudioHost: ObservableObject {
    @Published var model: PanelModel?
    @Published var playing = false
    @Published var message = "Starting..."
    private let engine = AVAudioEngine()
    private let player = AVAudioPlayerNode()
    private var effect: AVAudioUnit?
    private var buffer: AVAudioPCMBuffer?

    init() {
        // A private code, so the app's own copy never collides with the installed plug-in.
        var local = MasteringAudioUnit.pluginDescription; local.componentSubType = fourCC("vMsA")
        AUAudioUnit.registerSubclass(MasteringAudioUnit.self, as: local, name: "Vektur Mastering (in app)", version: 1)
        AVAudioUnit.instantiate(with: local, options: []) { [weak self] unit, error in
            DispatchQueue.main.async { MainActor.assumeIsolated { self?.attach(unit, error) } }
        }
        let nc = NotificationCenter.default
        nc.addObserver(forName: AVAudioSession.interruptionNotification, object: nil, queue: .main) { [weak self] n in
            let raw = n.userInfo?[AVAudioSessionInterruptionTypeKey] as? UInt, opt = n.userInfo?[AVAudioSessionInterruptionOptionKey] as? UInt ?? 0
            MainActor.assumeIsolated {
                guard let self else { return }
                if raw == AVAudioSession.InterruptionType.began.rawValue { self.wasPlaying = self.playing; self.stop() }
                else if self.wasPlaying, AVAudioSession.InterruptionOptions(rawValue: opt).contains(.shouldResume) { self.start() }
            }
        }
        nc.addObserver(forName: .AVAudioEngineConfigurationChange, object: engine, queue: .main) { [weak self] _ in   // headphones, sample-rate change
            MainActor.assumeIsolated { guard let self, self.playing else { return }; self.stop(); self.start() }
        }
    }
    private var wasPlaying = false

    private func attach(_ unit: AVAudioUnit?, _ error: Error?) {
        guard let unit, let au = unit.auAudioUnit as? MasteringAudioUnit else { message = "The audio engine could not start: \(error?.localizedDescription ?? "unknown error")"; return }
        effect = unit; engine.attach(player); engine.attach(unit)
        model = PanelModel(audioUnit: au); model?.setVisible(true)
        useTestBeat()
    }
    func useTestBeat() { load(Self.testBeat(), "Built-in test beat") }
    func open(_ url: URL) {
        let scoped = url.startAccessingSecurityScopedResource(); defer { if scoped { url.stopAccessingSecurityScopedResource() } }
        do {
            let file = try AVAudioFile(forReading: url)
            guard file.length > 0, Double(file.length) < 900 * file.processingFormat.sampleRate else { message = "Choose a file shorter than 15 minutes."; return }
            guard file.processingFormat.channelCount <= 2, let b = AVAudioPCMBuffer(pcmFormat: file.processingFormat, frameCapacity: AVAudioFrameCount(file.length)) else { message = "Only mono and stereo files are supported."; return }
            try file.read(into: b)
            load(b, url.lastPathComponent)
        } catch { message = "Could not open that file: \(error.localizedDescription)" }
    }
    private func load(_ b: AVAudioPCMBuffer, _ name: String) {
        guard let effect else { return }
        let resume = playing; stop()
        engine.disconnectNodeOutput(player); engine.disconnectNodeOutput(effect)
        let stereo = AVAudioFormat(standardFormatWithSampleRate: b.format.sampleRate, channels: 2)!
        engine.connect(player, to: effect, format: b.format)
        engine.connect(effect, to: engine.mainMixerNode, format: stereo)
        buffer = b; message = name
        model?.au.dsp.resetLoudness()
        if resume { start() }
    }
    func toggle() { playing ? stop() : start() }
    private func start() {
        guard let buffer else { return }
        do {
            try AVAudioSession.sharedInstance().setCategory(.playback); try AVAudioSession.sharedInstance().setActive(true)
            try engine.start()
            player.scheduleBuffer(buffer, at: nil, options: .loops); player.play(); playing = true
        } catch { message = "Playback could not start: \(error.localizedDescription)" }
    }
    private func stop() { player.stop(); engine.stop(); playing = false }

    /// Four seconds of generated kick, snare, hats, bass and chord: no samples involved.
    static func testBeat() -> AVAudioPCMBuffer {
        let sr = 48_000.0, n = 192_000, f = AVAudioFormat(standardFormatWithSampleRate: sr, channels: 2)!
        let b = AVAudioPCMBuffer(pcmFormat: f, frameCapacity: AVAudioFrameCount(n))!; b.frameLength = AVAudioFrameCount(n)
        let l = b.floatChannelData![0], r = b.floatChannelData![1]; var seed: UInt32 = 1, lp = 0.0
        func noise() -> Double { seed = seed &* 1_664_525 &+ 1_013_904_223; return Double(seed) / 2_147_483_648 - 1 }
        for i in 0..<n {
            let t = Double(i) / sr, k = t.truncatingRemainder(dividingBy: 0.5), s = (t + 0.5).truncatingRemainder(dividingBy: 1), h = t.truncatingRemainder(dividingBy: 0.125)
            let kick = exp(-k * 9) * sin(2 * .pi * (48 * k + 9 * (1 - exp(-k * 45))))
            let snare = exp(-s * 18) * (0.5 * noise() + 0.4 * sin(2 * .pi * 190 * s))
            let w = noise(); lp += (w - lp) * 0.3; let hat = exp(-h * 70) * (w - lp) * 0.2
            let bass = 0.3 * sin(2 * .pi * 55 * t)
            let mid = 0.8 * kick + 0.5 * snare + bass, pad = 0.08 * sin(2 * .pi * 330 * t), pad2 = 0.08 * sin(2 * .pi * 415.25 * t)
            l[i] = Float(0.4 * (mid + hat + pad)); r[i] = Float(0.4 * (mid - 0.6 * hat + pad2))
        }
        return b
    }
}
