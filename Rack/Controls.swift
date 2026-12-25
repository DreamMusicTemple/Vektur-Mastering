import SwiftUI
import UIKit

/// Touch tracking that wins against the surrounding scroll view from the first moment, so a knob never scrolls the rack by accident.
struct TouchSurface: UIViewRepresentable {
    var began: (CGPoint, CGSize) -> Void = { _, _ in }
    var moved: (CGPoint, CGPoint, CGSize) -> Void
    var ended: () -> Void = {}
    var doubleTap: () -> Void = {}
    func makeCoordinator() -> Coordinator { Coordinator(self) }
    func makeUIView(context: Context) -> UIView {
        let v = UIView(); v.backgroundColor = .clear; v.isAccessibilityElement = false
        let g = UILongPressGestureRecognizer(target: context.coordinator, action: #selector(Coordinator.track(_:)))
        g.minimumPressDuration = 0; g.allowableMovement = .greatestFiniteMagnitude
        v.addGestureRecognizer(g)
        return v
    }
    func updateUIView(_ v: UIView, context: Context) { context.coordinator.surface = self }
    @MainActor final class Coordinator: NSObject {
        var surface: TouchSurface
        private var start = CGPoint.zero, lastTap = Date.distantPast, travelled = false
        init(_ s: TouchSurface) { surface = s }
        @objc func track(_ g: UILongPressGestureRecognizer) {
            guard let v = g.view else { return }
            let p = g.location(in: v), size = v.bounds.size
            switch g.state {
            case .began: start = p; travelled = false; surface.began(p, size)
            case .changed: if hypot(p.x - start.x, p.y - start.y) > 4 { travelled = true }; if travelled { surface.moved(start, p, size) }
            case .ended:
                if !travelled { if Date().timeIntervalSince(lastTap) < 0.35 { surface.doubleTap(); lastTap = .distantPast } else { lastTap = Date() } }
                surface.ended()
            default: surface.ended()
            }
        }
    }
}

struct Knob: View {
    @ObservedObject var box: ParamBox
    var label: String?
    var size: CGFloat = 78
    var low: String?, high: String?
    var showValue = true
    var enabled = true
    @Environment(\.u) private var u
    @Environment(\.style) private var style
    @State private var from = 0.0
    @State private var active = false

    var body: some View {
        let p = box.position, d = size * u
        VStack(spacing: 3 * u) {
            if let label { Legend(label, 13.5) }
            ZStack {
                Ticks().stroke(.white.opacity(0.55), lineWidth: 1.3 * u).frame(width: d * 1.16, height: d * 1.16)
                Circle().trim(from: 0.125, to: 0.875).stroke(.black.opacity(0.7), style: StrokeStyle(lineWidth: 4.5 * u)).rotationEffect(.degrees(90)).frame(width: d * 1.0, height: d * 1.0)
                arc(p).stroke(style.accent, style: StrokeStyle(lineWidth: 3.2 * u, lineCap: .round)).frame(width: d * 1.0, height: d * 1.0).shadow(color: style.glow.opacity(0.9), radius: active ? 6 * u : 3 * u)
                Image(style.knob).resizable().frame(width: d * 1.12, height: d * 1.12)
                Capsule().fill(style.pointer).frame(width: 3.4 * u, height: d * 0.2).shadow(color: .black.opacity(0.5), radius: 1).offset(y: -d * 0.245).rotationEffect(.degrees(-135 + 270 * p))
            }
            .frame(width: d * 1.2, height: d * 1.14)
            .overlay(TouchSurface(began: { _, _ in from = box.position; active = true }, moved: { a, b, _ in box.position = from + Double((a.y - b.y) + 0.35 * (b.x - a.x)) / 210 }, ended: { active = false }, doubleTap: { box.reset() }))
            if let low, let high { HStack { Legend(low, 12); Spacer(minLength: 4 * u); Legend(high, 12) }.frame(width: d * 1.12) }
            if showValue { ValueBox(text: box.text, active: active) }
        }
        .opacity(enabled ? 1 : 0.32).allowsHitTesting(enabled)
        .accessibilityElement(children: .ignore)
        .accessibilityLabel(box.info.name).accessibilityValue(box.text)
        .accessibilityAdjustableAction { box.position += $0 == .increment ? 0.05 : -0.05 }
        .accessibilityHint(enabled ? "" : "Not used by the current setting")
    }
    private func arc(_ p: Double) -> some Shape { let a = box.isBipolar ? 0.5 : 0, lo = min(a, p), hi = max(a, p); return Circle().trim(from: 0.125 + 0.75 * lo, to: 0.125 + 0.75 * max(hi, lo + 0.004)).rotation(.degrees(90)) }
    private struct Ticks: Shape {
        func path(in r: CGRect) -> Path {
            var p = Path(); let c = CGPoint(x: r.midX, y: r.midY), R = r.width / 2
            for i in 0...10 { let a = (-225 + 27 * Double(i)) * .pi / 180, k = i % 5 == 0 ? 0.90 : 0.94; p.move(to: CGPoint(x: c.x + R * k * cos(a), y: c.y + R * k * sin(a))); p.addLine(to: CGPoint(x: c.x + R * cos(a), y: c.y + R * sin(a))) }
            return p
        }
    }
}
struct ValueBox: View {
    let text: String; var active = false
    @Environment(\.u) private var u
    @Environment(\.style) private var style
    var body: some View {
        Text(text).font(.rack(13.5 * u)).monospacedDigit().foregroundStyle(active ? style.accent : Color(white: 0.92)).lineLimit(1).minimumScaleFactor(0.6)
            .padding(.horizontal, 7 * u).frame(minWidth: 62 * u, minHeight: 23 * u)
            .background(RoundedRectangle(cornerRadius: 4 * u).fill(LinearGradient(colors: [Color(white: 0.03), Color(white: 0.12)], startPoint: .top, endPoint: .bottom)))
            .overlay(RoundedRectangle(cornerRadius: 4 * u).strokeBorder(LinearGradient(colors: [.black, .white.opacity(0.22)], startPoint: .top, endPoint: .bottom), lineWidth: 1))
    }
}

/// Vertical fader in a slot.
struct Fader: View {
    @ObservedObject var box: ParamBox
    var label: String?
    var height: CGFloat = 150
    var capWidth: CGFloat = 40
    var showValue = true
    @Environment(\.u) private var u
    @Environment(\.style) private var style
    @State private var from = 0.0
    var body: some View {
        let h = height * u, cap = capWidth * u * 0.68, travel = h - cap
        VStack(spacing: 5 * u) {
            if let label { Legend(label, 13) }
            ZStack(alignment: .top) {
                VStack(spacing: 0) { ForEach(0..<9) { i in Rectangle().fill(.white.opacity(i % 4 == 0 ? 0.5 : 0.25)).frame(height: 1); if i < 8 { Spacer(minLength: 0) } } }.padding(.vertical, cap / 2).frame(width: capWidth * u * 0.95, height: h)
                RoundedRectangle(cornerRadius: 4 * u).fill(.black).frame(width: 10 * u, height: h).overlay(RoundedRectangle(cornerRadius: 4 * u).strokeBorder(LinearGradient(colors: [.black, .white.opacity(0.3)], startPoint: .top, endPoint: .bottom), lineWidth: 1))
                VStack { Spacer(minLength: 0); RoundedRectangle(cornerRadius: 1).fill(style.accent.opacity(0.85)).frame(width: 2.5 * u, height: max(1, travel * box.position)).shadow(color: style.glow, radius: 3 * u) }.frame(height: h - cap / 2)
                Image(style.fader).resizable().aspectRatio(contentMode: .fit).frame(width: capWidth * u * 1.28).offset(y: travel * (1 - box.position) - cap * 0.21)
            }
            .frame(width: capWidth * u * 1.25, height: h)
            .overlay(TouchSurface(began: { _, _ in from = box.position }, moved: { a, b, _ in box.position = from + Double((a.y - b.y) / max(travel, 1)) }, doubleTap: { box.reset() }))
            if showValue { ValueBox(text: box.text) }
        }
        .accessibilityElement(children: .ignore).accessibilityLabel(box.info.name).accessibilityValue(box.text)
        .accessibilityAdjustableAction { box.position += $0 == .increment ? 0.05 : -0.05 }
    }
}
/// Horizontal slider with its value beside the label.
struct Slide: View {
    @ObservedObject var box: ParamBox
    let label: String
    var width: CGFloat = 150
    @Environment(\.u) private var u
    @Environment(\.style) private var style
    @State private var from = 0.0
    private var steps: Int? { box.info.labels.count > 2 ? box.info.labels.count - 1 : nil }
    var body: some View {
        VStack(spacing: 4 * u) {
            HStack { Legend(label, 13); Spacer(minLength: 6 * u); Text(box.text).font(.rack(15 * u)).foregroundStyle(style.accent).shadow(color: style.glow.opacity(0.7), radius: 3 * u) }
            GeometryReader { g in
                let cap = 20 * u, travel = g.size.width - cap
                ZStack(alignment: .leading) {
                    Capsule().fill(.black).frame(height: 8 * u).overlay(Capsule().strokeBorder(LinearGradient(colors: [.black, .white.opacity(0.3)], startPoint: .top, endPoint: .bottom), lineWidth: 1))
                    Capsule().fill(style.accent.opacity(0.85)).frame(width: max(2, travel * box.position), height: 2.5 * u).padding(.leading, cap / 2).shadow(color: style.glow, radius: 3 * u)
                    Image("SlideCap").resizable().frame(width: cap * 1.5, height: 26 * u * 1.4).offset(x: travel * box.position - cap * 0.25)
                }
                .frame(maxHeight: .infinity)
                .overlay(TouchSurface(began: { _, _ in from = box.position }, moved: { a, b, _ in let p = min(1, max(0, from + Double((b.x - a.x) / max(travel, 1)))); if let steps { let q = (p * Double(steps)).rounded() / Double(steps); if q != box.position { box.position = q } } else { box.position = p } }, doubleTap: { box.reset() }))
            }.frame(height: 34 * u)
        }
        .frame(minWidth: width * u)
        .accessibilityElement(children: .ignore).accessibilityLabel(box.info.name).accessibilityValue(box.text)
        .accessibilityAdjustableAction { box.position += ($0 == .increment ? 1 : -1) * (steps.map { 1 / Double($0) } ?? 0.05) }
    }
}

/// Moulded button. `lit` nil = plain, otherwise the colour of its lamp.
struct KeycapStyle: ButtonStyle {
    var lit: Color?
    @Environment(\.u) private var u
    func makeBody(configuration c: Configuration) -> some View {
        c.label
            .background(
                RoundedRectangle(cornerRadius: 5 * u)
                    .fill(lit.map { LinearGradient(colors: [$0.opacity(0.95), $0.opacity(0.62)], startPoint: .top, endPoint: .bottom) } ?? LinearGradient(colors: [Color(white: c.isPressed ? 0.10 : 0.21), Color(white: 0.075)], startPoint: .top, endPoint: .bottom))
                    .shadow(color: lit?.opacity(0.75) ?? .black.opacity(0.8), radius: lit == nil ? 2 * u : 7 * u, y: lit == nil ? 2 * u : 0))
            .overlay(RoundedRectangle(cornerRadius: 5 * u).strokeBorder(LinearGradient(colors: [.white.opacity(c.isPressed ? 0.08 : 0.34), .black.opacity(0.6)], startPoint: .top, endPoint: .bottom), lineWidth: 1.2 * u))
            .scaleEffect(c.isPressed ? 0.97 : 1)
    }
}
struct Key: View {
    let text: String; var lit = false; var color: Color?; var width: CGFloat = 62; var height: CGFloat = 38; var size: CGFloat = 13.5; var fill = false
    let action: () -> Void
    @Environment(\.u) private var u
    @Environment(\.style) private var style
    var body: some View {
        Button(action: action) {
            Text(text).font(.rack(size * u, .bold)).multilineTextAlignment(.center).foregroundStyle(lit ? Color(white: 0.05) : Color(white: 0.92)).lineLimit(2).minimumScaleFactor(0.6)
                .padding(.horizontal, 5 * u).frame(minWidth: width * u, maxWidth: fill ? .infinity : nil, minHeight: height * u).contentShape(Rectangle())
        }
        .buttonStyle(KeycapStyle(lit: lit ? (color ?? style.accent) : nil))
        .accessibilityAddTraits(lit ? .isSelected : [])
    }
}
struct ToggleKey: View { @ObservedObject var box: ParamBox; let text: String; var color: Color?; var width: CGFloat = 62; var height: CGFloat = 38
    var body: some View { Key(text: text, lit: box.isOn, color: color, width: width, height: height) { box.toggle() }.accessibilityValue(box.isOn ? "On" : "Off") } }
/// Module power switch: a rocker with a lamp.
struct PowerSwitch: View {
    @ObservedObject var box: ParamBox; let title: String
    @Environment(\.u) private var u
    @Environment(\.style) private var style
    var body: some View {
        Button { box.toggle() } label: {
            HStack(spacing: 7 * u) { Lamp(on: true, color: box.isOn ? Color.ledGreen : Color.ledAmber); Text(box.isOn ? "ON" : "BYPASSED").font(.rack(12.5 * u, .bold)).foregroundStyle(box.isOn ? Color.ledGreen : Color.ledAmber) }
                .padding(.horizontal, 11 * u).frame(height: max(30 * u, 30))
        }.buttonStyle(KeycapStyle(lit: nil)).accessibilityLabel("\(title.capitalized) power").accessibilityValue(box.isOn ? "On" : "Bypassed")
    }
}
struct PowerLamp: View { @ObservedObject var box: ParamBox; @Environment(\.u) private var u; @Environment(\.style) private var style
    var body: some View { Button { box.toggle() } label: { HStack(spacing: 5 * u) { Lamp(on: box.isOn, color: style.accent); Text(box.isOn ? "ON" : "OFF").font(.rack(12 * u, .bold)).foregroundStyle(box.isOn ? style.accent : Color(white: 0.6)) }.padding(.horizontal, 8 * u).frame(minHeight: 26 * u).contentShape(Rectangle()) }.buttonStyle(KeycapStyle(lit: nil)).accessibilityLabel(box.info.name).accessibilityValue(box.isOn ? "On" : "Off") } }
struct Lamp: View {
    let on: Bool; var color: Color = .ledGreen; var size: CGFloat = 12
    @Environment(\.u) private var u
    var body: some View {
        Circle().fill(on ? AnyShapeStyle(RadialGradient(colors: [.white, color, color.opacity(0.7)], center: UnitPoint(x: 0.4, y: 0.35), startRadius: 0, endRadius: size * u * 0.6)) : AnyShapeStyle(color.opacity(0.16)))
            .frame(width: size * u, height: size * u).overlay(Circle().strokeBorder(.black, lineWidth: 1.4 * u)).shadow(color: on ? color : .clear, radius: 5 * u)
    }
}
/// Selector with arrows and a menu, for parameters with named positions.
struct Picklist: View {
    @ObservedObject var box: ParamBox
    var label: String?
    var width: CGFloat = 150
    var pick: ((Int) -> Void)?
    @Environment(\.u) private var u
    @Environment(\.style) private var style
    private var index: Int { Int((box.value - box.info.minimum).rounded()) }
    private func choose(_ i: Int) { let n = box.info.labels.count, k = (i + n) % n; if let pick { pick(k) } else { box.set(box.info.minimum + Float(k)) } }
    var body: some View {
        VStack(spacing: 4 * u) {
            if let label { Legend(label, 13) }
            HStack(spacing: 0) {
                arrow("arrowtriangle.left.fill", -1)
                Menu { ForEach(box.info.labels.indices, id: \.self) { i in Button { choose(i) } label: { if i == index { Label(box.info.labels[i], systemImage: "checkmark") } else { Text(box.info.labels[i]) } } } } label: {
                    Text(box.info.labels.indices.contains(index) ? box.info.labels[index] : "").font(.rack(16 * u, .semibold)).foregroundStyle(style.accent).shadow(color: style.glow.opacity(0.8), radius: 4 * u).lineLimit(1).minimumScaleFactor(0.55).frame(maxWidth: .infinity, minHeight: 34 * u).contentShape(Rectangle())
                }
                arrow("arrowtriangle.right.fill", 1)
            }
            .frame(minWidth: width * u)
            .background(RoundedRectangle(cornerRadius: 5 * u).fill(Color(white: 0.03)))
            .overlay(RoundedRectangle(cornerRadius: 5 * u).strokeBorder(style.accent.opacity(0.55), lineWidth: 1.4 * u))
        }.accessibilityElement(children: .contain).accessibilityLabel(box.info.name)
    }
    private func arrow(_ name: String, _ step: Int) -> some View { Button { choose(index + step) } label: { Image(systemName: name).font(.system(size: 12 * u)).foregroundStyle(style.accent).frame(width: 32 * u, height: 34 * u).contentShape(Rectangle()) }.accessibilityLabel(step < 0 ? "Previous" : "Next") }
}
/// Picks the right control for any parameter.
struct AutoControl: View {
    @ObservedObject var box: ParamBox
    var label: String?
    var size: CGFloat = 66
    var enabled = true
    @Environment(\.u) private var u
    var body: some View {
        let l = label ?? RackNames.short(box.info)
        if box.info.labels == ["Off", "On"] { VStack(spacing: 6 * u) { Legend(l, 13); ToggleKey(box: box, text: box.isOn ? "ON" : "OFF", width: 60, height: 40) }.padding(.vertical, 12 * u) }
        else if box.info.labels.count > 1 { Picklist(box: box, label: l, width: box.info.labels.contains { $0.count > 9 } ? 168 : 132).padding(.vertical, 12 * u) }
        else { Knob(box: box, label: l, size: size, enabled: enabled) }
    }
}
enum RackNames {
    static let prefixes = ["Vocal Comp ", "Vocal EQ ", "Vocal Exciter ", "Vocal ", "Choir ", "Reverb ", "Comp ", "Vari-Mu ", "Multiband ", "Heat ", "Transient ", "Smash ", "Clip ", "Limiter ", "De-Esser ", "Doubler ", "Harmony "]
    static func short(_ i: VMParameterInfo) -> String {
        var s = i.name
        for p in prefixes where s.hasPrefix(p) && s.count > p.count { s = String(s.dropFirst(p.count)); break }
        return s.uppercased()
    }
}
