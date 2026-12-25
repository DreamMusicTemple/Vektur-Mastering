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
        VStack(spacing: 0) {
            VStack(alignment: .leading, spacing: 8) {
                Text("Vektur Mastering").font(.title2.bold())
                HStack(spacing: 12) {
                    Button(host.playing ? "Stop" : "Play") { host.toggle() }.buttonStyle(.borderedProminent).accessibilityIdentifier("play")
                    Button("Open audio file") { importing = true }.buttonStyle(.bordered)
                    Button("Test beat") { host.useTestBeat() }.buttonStyle(.bordered)
                }
                Text(host.message).font(.footnote).foregroundStyle(.secondary)
                HStack(spacing: 16) {
                    Link("Website", destination: URL(string: "https://dreammusictemple.github.io/")!)
                    Link("Privacy", destination: URL(string: "https://dreammusictemple.github.io/privacy.html")!)
                    Link("Contact", destination: URL(string: "mailto:dmtcymatics@humanoid.net")!)
                }.font(.footnote)
            }
            .frame(maxWidth: .infinity, alignment: .leading).padding()
            if let m = host.model { TestPanel(model: m, meters: m.meters) } else { Spacer() }
        }
        .background(Color(white: 0.08)).preferredColorScheme(.dark).tint(.green)
        .fileImporter(isPresented: $importing, allowedContentTypes: [.audio]) { if case .success(let url) = $0 { host.open(url) } }
        .onChange(of: phase) { _, now in host.model?.setVisible(now == .active) }
    }
}
