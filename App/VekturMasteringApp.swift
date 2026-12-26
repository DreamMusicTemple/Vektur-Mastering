import SwiftUI
import UniformTypeIdentifiers

@main struct VekturMasteringApp: App {
    @StateObject private var host = AudioHost()
    var body: some Scene { WindowGroup { ContentView(host: host) } }
}

struct ContentView: View {
    @ObservedObject var host: AudioHost
    @State private var importing = false
    @Environment(\.scenePhase) private var phase
    var body: some View {
        Group {
            if let m = host.model { RackView(model: m, top: AnyView(TransportUnit(host: host) { importing = true })) }
            else { Text(host.message).foregroundStyle(.secondary).frame(maxWidth: .infinity, maxHeight: .infinity).background(Color.black.ignoresSafeArea()) }
        }
        .preferredColorScheme(.dark).statusBarHidden(true)
        .fileImporter(isPresented: $importing, allowedContentTypes: [.audio]) { if case .success(let url) = $0 { host.open(url) } }
        .onChange(of: phase) { _, now in host.model?.setVisible(now == .active) }
        .onReceive(host.$model) { m in
            // used by the screenshot workflow: -page vocal -preset "Pop Vocal" -play 1
            guard let m else { return }
            let d = UserDefaults.standard
            if let n = d.string(forKey: "preset"), let i = VMBridge.factoryPresets.firstIndex(where: { $0.name == n }) { m.load(factory: i) }
            if let p = d.string(forKey: "page").flatMap(RackPage.init) { m.page = p }
            if let k = d.string(forKey: "choose").flatMap(DialModule.init(rawValue:)) { m.dialsFor = k }
            if d.bool(forKey: "play") { DispatchQueue.main.asyncAfter(deadline: .now() + 1) { if !host.playing { host.toggle() } } }
        }
    }
}

/// The standalone app's tape deck: what the rack is listening to.
struct TransportUnit: View {
    @ObservedObject var host: AudioHost
    let open: () -> Void
    @Environment(\.u) private var u
    var body: some View {
        HStack(spacing: 10 * u) {
            Key(text: host.playing ? "■  STOP" : "▶  PLAY", lit: host.playing, color: .ledGreen, width: 88, height: 36) { host.toggle() }.accessibilityIdentifier("play")
            Key(text: "OPEN FILE", width: 88, height: 36) { open() }
            Key(text: "TEST BEAT", width: 88, height: 36) { host.useTestBeat() }
            Text(host.message).font(.rack(15 * u)).foregroundStyle(Color.ledGreen).lineLimit(1).minimumScaleFactor(0.6).padding(.horizontal, 10 * u).frame(maxWidth: .infinity, minHeight: 34 * u, alignment: .leading).background(RoundedRectangle(cornerRadius: 5 * u).fill(Color(white: 0.03)))
        }
        .padding(.horizontal, 30 * u).padding(.vertical, 9 * u).background(Front(style: .chassis)).environment(\.style, .chassis)
    }
}
