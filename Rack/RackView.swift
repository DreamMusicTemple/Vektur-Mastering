import SwiftUI

/// The rack. Purely vertical: it scrolls when the window is shorter than the hardware, and never squeezes controls to fit.
struct RackView: View {
    @ObservedObject var model: RackModel
    var top: AnyView?
    @State private var settings = false
    @ObservedObject private var dials = DialChoices.shared

    static func scale(_ w: CGFloat) -> CGFloat { w >= 700 ? min(1.3, max(0.74, w / 1024)) : min(1.0, max(0.82, w / 430)) }

    var body: some View {
        GeometryReader { g in
            let u = Self.scale(g.size.width)
            VStack(spacing: 0) {
                HeaderUnit(model: model, narrow: g.size.width < 700) { settings = true }.padding(.horizontal, 5 * u).padding(.top, 5 * u).zIndex(1)
                ScrollView {
                    VStack(spacing: 8 * u) {
                        if let top { top }
                        switch model.page {
                        case .master: MasteringUnit(model: model); VocalUnit(model: model); ChoirUnit(model: model); ReverbUnit(model: model); DynamicsUnit(model: model); PresetsUnit(model: model) { settings = true }
                        case .mastering: PageHeader(title: "", model: model, style: .mastering); MasteringPage(model: model)
                        case .vocal: VocalPage(model: model)
                        case .choir: ChoirPage(model: model)
                        case .reverb: ReverbPage(model: model)
                        case .dynamics: DynamicsPage(model: model)
                        case .presets: PresetsUnit(model: model) { settings = true }; ChainUnit(model: model)
                        }
                        FooterUnit()
                    }
                    .padding(.horizontal, 5 * u).padding(.vertical, 8 * u)
                }
                .id(model.page)
            }
            .environment(\.u, u).environment(\.dials, dials.map).environment(\.openDials, { [weak model = self.model] module in model?.dialsFor = module })
            .background(LinearGradient(colors: [Color(white: 0.05), Color(white: 0.02)], startPoint: .leading, endPoint: .trailing).ignoresSafeArea())
        }
        .preferredColorScheme(.dark)
        .sheet(isPresented: $settings) { SettingsSheet(model: model) }
        .sheet(item: $model.dialsFor) { DialSheet(module: $0) }
    }
}

struct HeaderUnit: View {
    @ObservedObject var model: RackModel
    let narrow: Bool
    let info: () -> Void
    @Environment(\.u) private var u
    private let pages: [(RackPage, String)] = [(.master, "MASTER"), (.vocal, "VOCAL"), (.choir, "CHOIR"), (.reverb, "REVERB"), (.dynamics, "DYNAMICS"), (.presets, "PRESETS")]
    var body: some View {
        Group {
            if narrow { VStack(spacing: 8 * u) { HStack { logo; Spacer(); infoKey }; LazyVGrid(columns: Array(repeating: GridItem(.flexible(), spacing: 6 * u), count: 3), spacing: 6 * u) { nav(34) } } }
            else { HStack(spacing: 14 * u) { logo; HStack(spacing: 7 * u) { nav(54) }.padding(7 * u).background(RoundedRectangle(cornerRadius: 8 * u).fill(.black.opacity(0.55))).frame(maxWidth: .infinity); infoKey } }
        }
        .padding(.horizontal, 30 * u).padding(.vertical, 11 * u)
        .background(Front(style: .chassis)).environment(\.style, .chassis)
    }
    private var logo: some View {
        HStack(spacing: 13 * u) {
            Mark().frame(width: 50 * u, height: 46 * u)
            VStack(alignment: .leading, spacing: -1 * u) { Text("VEKTUR").font(.system(size: 33 * u, weight: .medium)).tracking(1.5 * u); Text("MASTERING").font(.system(size: 14.5 * u, weight: .medium)).tracking(5.2 * u) }
                .foregroundStyle(LinearGradient(colors: [.white, Color(white: 0.66)], startPoint: .top, endPoint: .bottom)).fixedSize()
        }.accessibilityElement(children: .ignore).accessibilityLabel("Vektur Mastering")
    }
    private func nav(_ h: CGFloat) -> some View { ForEach(pages, id: \.0) { p, t in Key(text: t, lit: model.page == p || (p == .master && model.page == .mastering), color: .ledGreen, width: 60, height: h, size: 15, fill: true) { model.page = p }.accessibilityIdentifier("nav-\(p.rawValue)") } }
    private var infoKey: some View { Button(action: info) { Image(systemName: "info.circle").font(.system(size: 25 * u)).foregroundStyle(Color(white: 0.9)).frame(width: 52 * u, height: 52 * u) }.buttonStyle(KeycapStyle(lit: nil)).accessibilityLabel("Settings and About") }
    struct Mark: View {
        var body: some View {
            Canvas { c, s in
                func poly(_ p: [(CGFloat, CGFloat)], _ color: Color) { var q = Path(); for (i, v) in p.enumerated() { let z = CGPoint(x: v.0 * s.width, y: v.1 * s.height); if i == 0 { q.move(to: z) } else { q.addLine(to: z) } }; q.closeSubpath(); c.fill(q, with: .color(color)) }
                poly([(0, 0), (0.28, 0), (0.5, 0.49), (0.5, 1)], Color(red: 0.24, green: 0.86, blue: 0.31)); poly([(1, 0), (0.72, 0), (0.5, 0.49), (0.5, 1)], Color(red: 0.11, green: 0.59, blue: 0.2)); poly([(0.36, 0), (0.64, 0), (0.5, 0.31)], Color(red: 0.6, green: 1, blue: 0.6))
            }.shadow(color: Color.ledGreen.opacity(0.7), radius: 7)
        }
    }
}
struct FooterUnit: View {
    @Environment(\.u) private var u
    var body: some View {
        HStack { Text("VEKTUR MASTERING   v\(Bundle.main.infoDictionary?["CFBundleShortVersionString"] as? String ?? "")"); Spacer(minLength: 8 * u); Text("DreamMusicTemple") }
            .font(.rack(15 * u, .medium)).foregroundStyle(Color(white: 0.85)).lineLimit(1).minimumScaleFactor(0.6).padding(.horizontal, 42 * u).frame(height: 54 * u).background(Front(style: .chassis))
    }
}
