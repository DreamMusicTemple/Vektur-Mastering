import SwiftUI

/// The hardware personality of a module.
struct ModuleStyle {
    var dial: DialModule? = nil
    var metal: String, knob: String, accent: Color, fader: String, pointer: Color, corner: CGFloat, glow: Color
    static let mastering = ModuleStyle(dial: .mastering, metal: "MetalBlue", knob: "KnobStudio", accent: .ledGreen, fader: "FaderCap", pointer: .white, corner: 8, glow: .ledGreen)
    static let vocal = ModuleStyle(dial: .vocal, metal: "MetalGreen", knob: "KnobSilver", accent: .ledGreen, fader: "FaderCap", pointer: Color(white: 0.08), corner: 8, glow: .ledGreen)
    static let choir = ModuleStyle(dial: .choir, metal: "MetalTeal", knob: "KnobTeal", accent: Color(red: 0.25, green: 0.95, blue: 0.9), fader: "FaderCapBlack", pointer: Color(red: 0.75, green: 1, blue: 1), corner: 14, glow: Color(red: 0.25, green: 0.95, blue: 0.9))
    static let reverb = ModuleStyle(dial: .reverb, metal: "MetalPurple", knob: "KnobViolet", accent: Color(red: 0.76, green: 0.58, blue: 1), fader: "FaderCap", pointer: .white, corner: 10, glow: Color(red: 0.7, green: 0.45, blue: 1))
    static let dynamics = ModuleStyle(dial: .dynamics, metal: "MetalBronze", knob: "KnobBrass", accent: Color(red: 1, green: 0.8, blue: 0.15), fader: "FaderCapBlack", pointer: Color(white: 0.06), corner: 4, glow: Color(red: 1, green: 0.7, blue: 0.1))
    static let presets = ModuleStyle(metal: "MetalSlate", knob: "KnobStudio", accent: .ledGreen, fader: "FaderCap", pointer: .white, corner: 6, glow: .ledGreen)
    static let chassis = ModuleStyle(metal: "MetalGraphite", knob: "KnobStudio", accent: .ledGreen, fader: "FaderCap", pointer: .white, corner: 6, glow: .ledGreen)
}
extension Color {
    static let ledGreen = Color(red: 0.42, green: 1, blue: 0.22)
    static let ledAmber = Color(red: 1, green: 0.68, blue: 0.08)
    static let ledRed = Color(red: 1, green: 0.22, blue: 0.14)
}
private struct ScaleKey: EnvironmentKey { static let defaultValue: CGFloat = 1 }
private struct StyleKey: EnvironmentKey { static let defaultValue = ModuleStyle.mastering }
extension EnvironmentValues {
    /// Size of one design unit. 1 on a large iPad; everything on the rack is measured in it.
    var u: CGFloat { get { self[ScaleKey.self] } set { self[ScaleKey.self] = newValue } }
    var style: ModuleStyle { get { self[StyleKey.self] } set { self[StyleKey.self] = newValue } }
}
extension Font { static func rack(_ size: CGFloat, _ weight: Font.Weight = .semibold) -> Font { .system(size: size, weight: weight).width(.condensed) } }

/// Screen-printed legend.
struct Legend: View {
    let text: String; var size: CGFloat = 14; var color = Color(white: 0.95)
    @Environment(\.u) private var u
    init(_ t: String, _ s: CGFloat = 14, color: Color = Color(white: 0.95)) { text = t; size = s; self.color = color }
    var body: some View { Text(text).font(.rack(size * u)).foregroundStyle(color).shadow(color: .black.opacity(0.8), radius: 0.5, y: 1).lineLimit(1).minimumScaleFactor(0.6) }
}

/// Rows of panels that wrap to the width available; leftover width is shared by the panels that ask for it.
struct Flow: Layout {
    struct Grow: LayoutValueKey { static let defaultValue: CGFloat = 1 }
    var spacing: CGFloat = 8
    /// Natural sizes and finished rows are remembered until the contents change, so nested panels are measured once.
    struct Cache { fileprivate var ideal: [CGFloat] = []; fileprivate var rows: [CGFloat: [Row]] = [:] }
    func makeCache(subviews: Subviews) -> Cache { Cache() }
    func updateCache(_ cache: inout Cache, subviews: Subviews) { cache = Cache() }
    fileprivate struct Row { var items: [Int] = []; var widths: [CGFloat] = []; var height: CGFloat = 0 }
    /// Breaks into rows on natural widths, shares what is left over, then measures heights at the widths really used.
    private func rows(_ width: CGFloat, _ s: Subviews, _ cache: inout Cache) -> [Row] {
        if let known = cache.rows[width] { return known }
        if cache.ideal.count != s.count { cache.ideal = s.map { $0.sizeThatFits(.unspecified).width } }
        var out: [Row] = [], row = Row(), used: CGFloat = 0
        for i in s.indices {
            let w = min(cache.ideal[i], width)
            if !row.items.isEmpty, used + spacing + w > width + 0.5 { out.append(row); row = Row(); used = 0 }
            used += (row.items.isEmpty ? 0 : spacing) + w; row.items.append(i); row.widths.append(w)
        }
        if !row.items.isEmpty { out.append(row) }
        for r in out.indices {
            let extra = max(0, width - out[r].widths.reduce(0, +) - spacing * CGFloat(out[r].items.count - 1)), total = out[r].items.reduce(0) { $0 + s[$1][Grow.self] }
            for k in out[r].items.indices {
                if total > 0 { out[r].widths[k] += extra * s[out[r].items[k]][Grow.self] / total }
                out[r].height = max(out[r].height, s[out[r].items[k]].sizeThatFits(ProposedViewSize(width: out[r].widths[k], height: nil)).height)
            }
        }
        cache.rows[width] = out
        return out
    }
    private func natural(_ s: Subviews, _ cache: inout Cache) -> CGFloat {
        if cache.ideal.count != s.count { cache.ideal = s.map { $0.sizeThatFits(.unspecified).width } }
        return cache.ideal.reduce(0, +) + spacing * CGFloat(max(0, s.count - 1))
    }
    func sizeThatFits(proposal: ProposedViewSize, subviews: Subviews, cache: inout Cache) -> CGSize {
        let w: CGFloat
        if let p = proposal.width, p.isFinite { w = p } else { w = natural(subviews, &cache) }
        let r = rows(w, subviews, &cache)
        return CGSize(width: w, height: r.reduce(0) { $0 + $1.height } + spacing * CGFloat(max(0, r.count - 1)))
    }
    func placeSubviews(in b: CGRect, proposal: ProposedViewSize, subviews: Subviews, cache: inout Cache) {
        var y = b.minY
        for row in rows(b.width, subviews, &cache) {
            var x = b.minX
            for (k, i) in row.items.enumerated() {
                subviews[i].place(at: CGPoint(x: x + row.widths[k] / 2, y: y + row.height / 2), anchor: .center, proposal: ProposedViewSize(width: row.widths[k], height: row.height))
                x += row.widths[k] + spacing
            }
            y += row.height + spacing
        }
    }
}
/// Live readouts sit in a fixed space, so a changing number redraws itself and never disturbs the layout around it.
struct Live<Content: View>: View {
    var width: CGFloat; var height: CGFloat
    @Environment(\.u) private var u
    @ViewBuilder var content: Content
    var body: some View { Color.clear.frame(minWidth: width * u, idealWidth: width * u, maxWidth: .infinity, minHeight: height * u, idealHeight: height * u, maxHeight: height * u).overlay { content } }
}
extension View { func grow(_ g: CGFloat) -> some View { layoutValue(key: Flow.Grow.self, value: g) } }

/// Recessed glass window for displays.
struct GlassWindow<Content: View>: View {
    @Environment(\.u) private var u
    @ViewBuilder var content: Content
    var body: some View {
        content.padding(8 * u)
            .background(
                ZStack {
                    RoundedRectangle(cornerRadius: 7 * u).fill(LinearGradient(colors: [Color(red: 0.03, green: 0.045, blue: 0.045), Color(red: 0.055, green: 0.075, blue: 0.07)], startPoint: .top, endPoint: .bottom))
                    RoundedRectangle(cornerRadius: 7 * u).fill(LinearGradient(stops: [.init(color: .white.opacity(0.10), location: 0), .init(color: .white.opacity(0.03), location: 0.34), .init(color: .clear, location: 0.345)], startPoint: .topLeading, endPoint: .bottomTrailing))
                })
            .overlay(RoundedRectangle(cornerRadius: 7 * u).strokeBorder(LinearGradient(colors: [.black, Color(white: 0.32)], startPoint: .top, endPoint: .bottom), lineWidth: 2 * u))
    }
}

/// A sub-panel milled into the front plate.
struct Panel<Content: View>: View {
    var title: String?
    var power: ParamBox?
    @Environment(\.u) private var u
    @Environment(\.style) private var style
    @ViewBuilder var content: Content
    init(_ title: String? = nil, power: ParamBox? = nil, @ViewBuilder content: () -> Content) { self.title = title; self.power = power; self.content = content() }
    var body: some View {
        VStack(spacing: 8 * u) {
            if let title {
                HStack(spacing: 8 * u) { Legend(title, 14).fixedSize(); if let power { PowerLamp(box: power) } }
                    .frame(maxWidth: .infinity).padding(.vertical, 5 * u)
                    .background(RoundedRectangle(cornerRadius: 4 * u).fill(.black.opacity(0.22)))
            }
            content.frame(maxHeight: .infinity)
        }
        .padding(8 * u)
        .frame(maxWidth: .infinity, maxHeight: .infinity)
        .background(RoundedRectangle(cornerRadius: style.corner * u).fill(.black.opacity(0.13)))
        .overlay(RoundedRectangle(cornerRadius: style.corner * u).strokeBorder(LinearGradient(colors: [.black.opacity(0.65), .white.opacity(0.22)], startPoint: .top, endPoint: .bottom), lineWidth: 1.5 * u))
    }
}

struct Screw: View { let n: Int; @Environment(\.u) private var u; var body: some View { Image("Screw\(n % 3)").resizable().frame(width: 21 * u, height: 21 * u) } }

/// A complete rack unit: metal front, bevel, screws, name plate, power switch and an opening to the expanded page.
struct RackUnit<Content: View>: View {
    let title: String
    let style: ModuleStyle
    var power: ParamBox?
    var meter: Int?
    var expand: (() -> Void)?
    var meters: MeterModel?
    var chooseDials = false
    @Environment(\.u) private var u
    @ViewBuilder var content: Content

    var body: some View {
        VStack(alignment: .leading, spacing: 8 * u) {
            HStack(spacing: 12 * u) {
                Text(title).font(.rack(21 * u, .semibold)).tracking(0.8 * u).foregroundStyle(Color(white: 0.96)).lineLimit(1).minimumScaleFactor(0.6)
                    .padding(.horizontal, 26 * u).frame(height: 32 * u)
                    .background(RoundedRectangle(cornerRadius: 5 * u).fill(LinearGradient(colors: [Color(white: 0.04), Color(white: 0.11)], startPoint: .top, endPoint: .bottom)))
                    .overlay(RoundedRectangle(cornerRadius: 5 * u).strokeBorder(LinearGradient(colors: [.black, .white.opacity(0.25)], startPoint: .top, endPoint: .bottom), lineWidth: 1.5 * u))
                if let power { PowerSwitch(box: power, title: title) }
                Spacer(minLength: 0)
                if chooseDials, let dial = style.dial { DialKey(module: dial) }
                if let expand {
                    Button(action: expand) {
                        HStack(spacing: 5 * u) { Text("ALL CONTROLS").font(.rack(12 * u)); Image(systemName: "chevron.right").font(.system(size: 10 * u, weight: .bold)) }
                            .foregroundStyle(Color(white: 0.85)).padding(.horizontal, 12 * u).frame(height: max(30 * u, 30))
                    }.buttonStyle(KeycapStyle(lit: nil))
                    .accessibilityLabel("All \(title.capitalized) controls")
                }
            }
            .padding(.horizontal, 24 * u)
            HStack(alignment: .top, spacing: 8 * u) {
                content.frame(maxWidth: .infinity)
                if let meter, let meters { StereoLeds(meters: meters, module: meter).frame(width: 46 * u).frame(maxHeight: .infinity) }
            }
        }
        .padding(EdgeInsets(top: 9 * u, leading: 13 * u, bottom: 23 * u, trailing: 13 * u))
        .background(Front(style: style))
        .environment(\.style, style)
    }
}
struct Front: View {
    let style: ModuleStyle
    @Environment(\.u) private var u
    var body: some View {
        ZStack {
            Image(style.metal).resizable(resizingMode: .tile)
            LinearGradient(stops: [.init(color: .white.opacity(0.20), location: 0), .init(color: .white.opacity(0.03), location: 0.16), .init(color: .black.opacity(0.10), location: 0.7), .init(color: .black.opacity(0.34), location: 1)], startPoint: .top, endPoint: .bottom)
            RadialGradient(colors: [.white.opacity(0.10), .clear], center: UnitPoint(x: 0.3, y: 0), startRadius: 0, endRadius: 520 * u)
        }
        .clipShape(RoundedRectangle(cornerRadius: 9 * u))
        .overlay(RoundedRectangle(cornerRadius: 9 * u).strokeBorder(LinearGradient(colors: [.white.opacity(0.55), .white.opacity(0.08), .black.opacity(0.7)], startPoint: .top, endPoint: .bottom), lineWidth: 1.6 * u))
        .overlay(VStack { HStack { Screw(n: 0); Spacer(); Screw(n: 1) }; Spacer(); HStack { Screw(n: 2); Spacer(); Screw(n: 0) } }.padding(5 * u))
        .shadow(color: .black.opacity(0.9), radius: 5 * u, y: 4 * u)
        .accessibilityHidden(true)
    }
}
