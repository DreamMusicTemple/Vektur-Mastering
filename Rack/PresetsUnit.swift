import SwiftUI
import UniformTypeIdentifiers

struct PresetFile: FileDocument {
    static let readableContentTypes: [UTType] = [.json]
    var data: Data
    init(_ d: Data) { data = d }
    init(configuration: ReadConfiguration) throws { data = configuration.file.regularFileContents ?? Data() }
    func fileWrapper(configuration: WriteConfiguration) throws -> FileWrapper { FileWrapper(regularFileWithContents: data) }
}

struct PresetsUnit: View {
    @ObservedObject var model: RackModel
    @ObservedObject var store: PresetStore
    let settings: () -> Void
    @State private var category = "Mastering"
    @State private var pickedUser: String?
    @State private var naming: Naming?
    @State private var text = ""
    @State private var importing = false
    @State private var exporting = false
    @State private var file = PresetFile(Data())
    @State private var problem: String?
    @State private var confirmDelete = false
    @Environment(\.u) private var u
    private enum Naming { case save, rename }
    static let categories = ["Mastering", "Electronic", "Drums", "Vocals", "Choir", "Reverb", "User"]
    static func title(_ c: String) -> String { (["Vocals": "Vocal", "Drums": "Drum"][c] ?? c) + " Presets" }
    init(model: RackModel, settings: @escaping () -> Void) { self.model = model; store = model.presets; self.settings = settings }

    var body: some View {
        RackUnit(title: "PRESETS & SETTINGS", style: .presets) {
            Flow(spacing: 8 * u) {
                list { ForEach(Self.categories, id: \.self) { c in row(Self.title(c), c == category) { category = c } } }.frame(minWidth: 170 * u, idealWidth: 170 * u, maxWidth: .infinity).grow(0.3)
                list {
                    if category == "User" {
                        if store.user.isEmpty { Text("Nothing saved yet. SAVE keeps the whole rack.").font(.rack(14 * u)).foregroundStyle(Color(white: 0.6)).padding(8 * u) }
                        ForEach(store.user) { p in row(p.name, model.presetName == p.name) { model.load(user: p); pickedUser = p.name } }
                    } else { ForEach(VMBridge.factoryPresets.indices.filter { VMBridge.factoryPresets[$0].category == category }, id: \.self) { i in row(VMBridge.factoryPresets[i].name, model.presetName == VMBridge.factoryPresets[i].name) { model.load(factory: i); pickedUser = nil } } }
                }.frame(minWidth: 200 * u, idealWidth: 200 * u, maxWidth: .infinity).grow(0.5)
                GlassWindow { VStack(alignment: .leading, spacing: 6 * u) { Text(model.presetName).font(.rack(20 * u, .bold)).foregroundStyle(Color.ledGreen).lineLimit(1).minimumScaleFactor(0.6); Text(model.presetNote).font(.rack(14.5 * u, .regular)).foregroundStyle(Color(white: 0.9)).fixedSize(horizontal: false, vertical: true); Spacer(minLength: 0); Text("SNAPSHOT \(model.slot == 0 ? "A" : "B")").font(.rack(13 * u)).foregroundStyle(Color.ledAmber) }.frame(minWidth: 170 * u, maxWidth: .infinity, minHeight: 150 * u, alignment: .topLeading) }.grow(1)
                Panel { VStack(spacing: 8 * u) {
                    HStack(spacing: 8 * u) { Key(text: "Save") { text = pickedUser ?? "My \(model.presetName)"; naming = .save }; Key(text: "Rename") { text = pickedUser ?? ""; naming = .rename }.disabled(pickedUser == nil).opacity(pickedUser == nil ? 0.4 : 1); Key(text: "Delete") { confirmDelete = true }.disabled(pickedUser == nil).opacity(pickedUser == nil ? 0.4 : 1) }
                    HStack(spacing: 8 * u) { Key(text: "Import") { importing = true }; Key(text: "Export") { do { file = PresetFile(try PresetStore.encode(model.capture(name: model.presetName))); exporting = true } catch { problem = error.localizedDescription } }; Key(text: model.slot == 0 ? "Slot A" : "Slot B", lit: model.slot == 1, color: .ledAmber) { model.switchSlot() }.accessibilityLabel("Compare snapshots. Now on \(model.slot == 0 ? "A" : "B")") }
                    HStack(spacing: 8 * u) { Key(text: "Settings & About", width: 134) { settings() }; Key(text: "Reset") { model.au.resetToDefaults(); model.reload(); model.presetName = "Init"; model.presetNote = "Every module at its default setting."; pickedUser = nil } }
                } }.grow(0.2)
            }
        }
        .alert(naming == .rename ? "Rename preset" : "Save preset", isPresented: Binding(get: { naming != nil }, set: { if !$0 { naming = nil } })) {
            TextField("Name", text: $text)
            Button("Cancel", role: .cancel) {}
            Button(naming == .rename ? "Rename" : "Save") { [naming] in attempt { if naming == .rename, let old = pickedUser { try store.rename(old, to: text); pickedUser = PresetStore.clean(text) } else { try store.save(model.capture(name: text)); pickedUser = PresetStore.clean(text) }; model.presetName = PresetStore.clean(text); model.presetNote = "Your preset."; category = "User" } }
        } message: { Text(naming == .rename ? "Factory presets cannot be renamed." : "Saves every module, its order and its settings.") }
        .confirmationDialog("Delete \(pickedUser ?? "")? This cannot be undone.", isPresented: $confirmDelete, titleVisibility: .visible) { Button("Delete", role: .destructive) { if let n = pickedUser { store.delete(n); pickedUser = nil } } }
        .fileImporter(isPresented: $importing, allowedContentTypes: [.json]) { r in attempt { let p = try store.importFile(try r.get()); model.load(user: p); pickedUser = p.name; category = "User" } }
        .fileExporter(isPresented: $exporting, document: file, contentType: .json, defaultFilename: model.presetName) { if case .failure(let e) = $0 { problem = e.localizedDescription } }
        .alert("That did not work", isPresented: Binding(get: { problem != nil }, set: { if !$0 { problem = nil } })) { Button("OK", role: .cancel) {} } message: { Text(problem ?? "") }
    }
    private func attempt(_ work: () throws -> Void) { do { try work() } catch { problem = error.localizedDescription } }
    private func list<C: View>(@ViewBuilder _ c: () -> C) -> some View {
        ScrollView(showsIndicators: false) { LazyVStack(alignment: .leading, spacing: 2 * u) { c() } }.frame(height: 166 * u).padding(6 * u)
            .background(RoundedRectangle(cornerRadius: 6 * u).fill(Color(red: 0.02, green: 0.045, blue: 0.04))).overlay(RoundedRectangle(cornerRadius: 6 * u).strokeBorder(LinearGradient(colors: [.black, .white.opacity(0.28)], startPoint: .top, endPoint: .bottom), lineWidth: 2 * u))
    }
    private func row(_ t: String, _ on: Bool, _ act: @escaping () -> Void) -> some View {
        Button(action: act) { Text(t).font(.rack(15 * u)).foregroundStyle(on ? Color(white: 0.04) : Color(white: 0.9)).lineLimit(1).minimumScaleFactor(0.7).frame(maxWidth: .infinity, minHeight: max(26 * u, 26), alignment: .leading).padding(.horizontal, 8 * u).background(RoundedRectangle(cornerRadius: 3 * u).fill(on ? Color.ledGreen : .clear)).contentShape(Rectangle()) }.buttonStyle(.plain).accessibilityAddTraits(on ? .isSelected : [])
    }
}

struct SettingsSheet: View {
    @ObservedObject var model: RackModel
    @ObservedObject var quality: ParamBox
    @Environment(\.dismiss) private var dismiss
    init(model: RackModel) { self.model = model; quality = model[1101] }
    private var version: String { (Bundle.main.infoDictionary?["CFBundleShortVersionString"] as? String ?? "") + " (" + (Bundle.main.infoDictionary?["CFBundleVersion"] as? String ?? "") + ")" }
    var body: some View {
        NavigationStack {
            Form {
                Section {
                    Picker("Processing quality", selection: Binding(get: { Int(quality.value) }, set: { quality.set(Float($0)) })) { Text("Eco").tag(0); Text("Studio").tag(1); Text("Ultra").tag(2) }.pickerStyle(.segmented)
                    LabeledContent("Delay at this quality", value: String(format: "%.1f ms", model.au.latency * 1000))
                } header: { Text("Processing") } footer: { Text("Eco uses the least power and has the shortest delay. Ultra keeps heavy saturation cleanest. The reverb and choir have their own quality settings.") }
                Section { NavigationLink("Dials") { DialPicker(module: .mastering) } } header: { Text("Appearance") } footer: { Text("Choose a dial design for each module. The dial key on a module's front opens the same choices.") }
                Section { Button("Restart loudness measurement") { model.au.dsp.resetLoudness() } } header: { Text("Metering") } footer: { Text("Loudness follows ITU-R BS.1770 and EBU R 128. Tap the VU meter to change the level that reads 0 VU.") }
                Section("About") {
                    LabeledContent("Version", value: version)
                    Link("Website", destination: URL(string: "https://dreammusictemple.github.io/")!)
                    Link("Privacy Policy", destination: URL(string: "https://dreammusictemple.github.io/privacy.html")!)
                    Link("Contact", destination: URL(string: "mailto:dmtcymatics@humanoid.net")!)
                }
                Section("Intellectual property") {
                    Text("Vektur Mastering, its interface, artwork, presets and signal processing are original work. Words such as tape, valve, transistor, plate, spring and vari-mu describe types of sound or circuit principle. They do not mean that any particular product is reproduced.\n\nThis app is not affiliated with, endorsed by or sponsored by any maker of audio equipment. Any trademark mentioned by users or hosts belongs to its owner.\n\nYou are responsible for having the rights to recordings and voices you process.").font(.footnote)
                }
            }
            .navigationTitle("Settings & About").navigationBarTitleDisplayMode(.inline)
            .toolbar { ToolbarItem(placement: .confirmationAction) { Button("Done") { dismiss() } } }
        }.preferredColorScheme(.dark).tint(.green)
    }
}
