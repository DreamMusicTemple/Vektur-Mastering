import CoreAudioKit
import SwiftUI
import UIKit

/// Principal class of the AUv3 extension: creates the audio unit and hosts the panel.
public class AudioUnitViewController: AUViewController, AUAudioUnitFactory {
    private var audioUnit: MasteringAudioUnit?
    private var hosting: UIHostingController<TestPanel>?
    private var model: PanelModel?

    public override func viewDidLoad() {
        super.viewDidLoad()
        view.backgroundColor = .black
        preferredContentSize = CGSize(width: 720, height: 900)
        installPanel()
    }
    /// Called by the host, often off the main thread.
    nonisolated public func createAudioUnit(with componentDescription: AudioComponentDescription) throws -> AUAudioUnit {
        let make: () throws -> MasteringAudioUnit = {
            try MainActor.assumeIsolated { () throws -> MasteringAudioUnit in
                let au = try MasteringAudioUnit(componentDescription: componentDescription, options: [])
                self.audioUnit = au
                if self.isViewLoaded { self.installPanel() }
                return au
            }
        }
        if Thread.isMainThread { return try make() }
        return try DispatchQueue.main.sync(execute: make)
    }
    public override func viewWillAppear(_ animated: Bool) { super.viewWillAppear(animated); model?.setVisible(true) }
    public override func viewDidDisappear(_ animated: Bool) { super.viewDidDisappear(animated); model?.setVisible(false) }

    private func installPanel() {
        guard let au = audioUnit, hosting == nil else { return }
        let m = PanelModel(audioUnit: au)
        let host = UIHostingController(rootView: TestPanel(model: m, meters: m.meters))
        host.view.backgroundColor = .black
        addChild(host)
        host.view.frame = view.bounds
        host.view.autoresizingMask = [.flexibleWidth, .flexibleHeight]
        view.addSubview(host.view)
        host.didMove(toParent: self)
        hosting = host
        model = m
        m.setVisible(true)
    }
}
