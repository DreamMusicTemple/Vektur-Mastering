import AVFoundation
import XCTest

/// Drives the audio unit exactly as a host does. The sources are compiled into this bundle.
final class MasteringAUTests: XCTestCase {
    private func make(_ rate: Double = 48_000, inCh: UInt32 = 2, outCh: UInt32 = 2, max: UInt32 = 512) throws -> MasteringAudioUnit {
        let au = try MasteringAudioUnit(componentDescription: MasteringAudioUnit.pluginDescription, options: [])
        try au.inputBusses[0].setFormat(AVAudioFormat(standardFormatWithSampleRate: rate, channels: inCh)!)
        try au.outputBusses[0].setFormat(AVAudioFormat(standardFormatWithSampleRate: rate, channels: outCh)!)
        au.maximumFramesToRender = max
        return au
    }
    private func render(_ au: MasteringAudioUnit, _ input: [Float], channels: Int = 2, block: Int = 512) throws -> [[Float]] {
        if !au.renderResourcesAllocated { try au.allocateRenderResources() }
        let r = au.internalRenderBlock, list = AudioBufferList.allocate(maximumBuffers: channels); defer { free(list.unsafeMutablePointer) }
        var out = [[Float]](repeating: [Float](repeating: 0, count: input.count), count: channels), pos = 0
        let mem = (0..<channels).map { _ in UnsafeMutablePointer<Float>.allocate(capacity: block) }; defer { mem.forEach { $0.deallocate() } }
        while pos < input.count {
            let n = min(block, input.count - pos), start = pos
            for c in 0..<channels { list[c] = AudioBuffer(mNumberChannels: 1, mDataByteSize: UInt32(n * 4), mData: mem[c]) }
            var flags = AudioUnitRenderActionFlags(), ts = AudioTimeStamp(); ts.mSampleTime = Double(pos); ts.mFlags = .sampleTimeValid
            let status = r(&flags, &ts, AUAudioFrameCount(n), 0, list.unsafeMutablePointer, nil) { _, _, count, _, abl in
                for b in UnsafeMutableAudioBufferListPointer(abl) { let p = b.mData!.assumingMemoryBound(to: Float.self); for i in 0..<Int(count) { p[i] = input[start + i] } }
                return noErr
            }
            XCTAssertEqual(status, noErr)
            for c in 0..<channels { for i in 0..<n { out[c][pos + i] = mem[c][i] } }
            pos += n
        }
        return out
    }
    private func tone(_ gain: Float, seconds: Double = 2, rate: Double = 48_000) -> [Float] { (0..<Int(seconds * rate)).map { gain * Float(sin(2 * .pi * 220 * Double($0) / rate)) } }

    func testBypassIsExactAndLatencyIsTrue() throws {
        let au = try make(); au.shouldBypassEffect = true
        let x = tone(0.4), y = try render(au, x)[0], lat = Int((au.latency * 48_000).rounded())
        XCTAssertGreaterThan(lat, 0)
        let wrong = (lat + 4000..<x.count).first { y[$0] != x[$0 - lat] }
        XCTAssertNil(wrong, "first differing sample")
    }
    func testLimiterHoldsCeiling() throws {
        let au = try make(); au.parameter(0)?.value = 18
        let y = try render(au, tone(0.7)), peak = y[0].dropFirst(4800).map(abs).max()!
        XCTAssertLessThanOrEqual(peak, pow(10, -1.0 / 20)); XCTAssertGreaterThan(peak, 0.7)
    }
    func testStateRoundTrip() throws {
        let a = try make(); a.parameter(501)?.value = 13; a.parameter(1101)?.value = 2; a.dsp.moduleOrder = [12, 9, 8, 14, 13, 7, 6, 5, 4, 3, 2, 1]
        let data = try PropertyListSerialization.data(fromPropertyList: a.fullState!, format: .binary, options: 0)
        let b = try make(); b.fullState = try PropertyListSerialization.propertyList(from: data, format: nil) as? [String: Any]
        XCTAssertEqual(b.dsp.value(forParameter: 501), 13); XCTAssertEqual(b.dsp.value(forParameter: 1101), 2)
        XCTAssertEqual(b.dsp.moduleOrder, [12, 9, 8, 14, 13, 7, 6, 5, 4, 3, 2, 1]); XCTAssertEqual(a.latency, b.latency)
    }
    func testDamagedStateIsHarmless() throws {
        let au = try make()
        au.fullState = [MasteringAudioUnit.stateKey: ["heat.drive": NSNumber(value: Double.nan), "unknown": 5, "limit.ceiling": 900], MasteringAudioUnit.orderKey: [1, 1, 1]]
        XCTAssertEqual(au.dsp.value(forParameter: 501), 6); XCTAssertEqual(au.dsp.value(forParameter: 1002), 0); XCTAssertEqual(Set(au.dsp.moduleOrder).count, 12)
    }
    func testFormatsAndBufferSizes() throws {
        for rate in [44_100.0, 48_000, 96_000] { for (i, o) in [(1, 1), (1, 2), (2, 2)] { for block in [64, 333, 512] {
            let au = try make(rate, inCh: UInt32(i), outCh: UInt32(o)); let y = try render(au, tone(0.3, seconds: 0.5, rate: rate), channels: o, block: block)
            XCTAssertTrue(y.allSatisfy { $0.allSatisfy(\.isFinite) }); XCTAssertGreaterThan(y[0].map(abs).max()!, 0.1); au.deallocateRenderResources()
        } } }
    }
    func testFourInstancesCPU() throws {
        let units = try (0..<4).map { _ -> MasteringAudioUnit in let u = try make(); for m in [1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 12, 13, 14] { u.parameter(AUParameterAddress(1102 + m))?.value = 1 }; return u }
        func cpu() -> Double { var t = timespec(); clock_gettime(CLOCK_THREAD_CPUTIME_ID, &t); return Double(t.tv_sec) + Double(t.tv_nsec) / 1e9 }   // ignores other work on the shared test machine
        let x = tone(0.3, seconds: 5), t0 = cpu(); for u in units { _ = try render(u, x, block: 256) }
        print(String(format: "VM-RESULT 4 instances, every module on: %.1f %% of real time in total", (cpu() - t0) / 5 * 100))
    }
    func testEveryReverbAlgorithm() throws {
        let au = try make(); au.parameter(1114)?.value = 1; au.parameter(1203)?.value = 1
        let x = tone(0.3, seconds: 2) + [Float](repeating: 0, count: 24_000); var worst = (0.0, "")
        for (i, name) in MasteringAudioUnit.infoByAddress[1200]!.labels.enumerated() {
            au.selectReverb(i); XCTAssertGreaterThan(au.tailTime, 0.3)
            var t = timespec(); clock_gettime(CLOCK_THREAD_CPUTIME_ID, &t); let t0 = Double(t.tv_sec) + Double(t.tv_nsec) / 1e9
            let y = try render(au, x); clock_gettime(CLOCK_THREAD_CPUTIME_ID, &t); let cpu = (Double(t.tv_sec) + Double(t.tv_nsec) / 1e9 - t0) / 2.5 * 100
            if cpu > worst.0 { worst = (cpu, name) }
            XCTAssertTrue(y[0].allSatisfy(\.isFinite), name); XCTAssertGreaterThan(y[0][72_000...].map(abs).max()!, 0.005, name)
        }
        print(String(format: "VM-RESULT 41 reverbs rendered; costliest with EQ, stereo and limiter on: %@ %.1f %%", worst.1, worst.0))
    }
    func testOlderProjectGainsNewModules() throws {
        let au = try make(); var s = au.fullState!; s[MasteringAudioUnit.orderKey] = [2, 1, 3, 4, 5, 6, 7, 8, 9] as [NSNumber]; au.fullState = s
        XCTAssertEqual(au.dsp.moduleOrder, [13, 14, 2, 1, 3, 4, 5, 6, 7, 8, 9, 12])
    }
    func testFactoryPresets() throws {
        let au = try make(); let list = au.factoryPresets!; XCTAssertEqual(list.count, 45); au.parameter(401)?.value = 500      // no factory preset sets crossover 1, so each must return it to its default
        for p in list {
            au.currentPreset = p; XCTAssertEqual(au.currentPreset?.name, p.name); XCTAssertEqual(au.dsp.value(forParameter: 401), 160, "presets are complete states"); au.parameter(401)?.value = 500
            let y = try render(au, tone(0.25, seconds: 1)); XCTAssertTrue(y[0].allSatisfy(\.isFinite)); XCTAssertGreaterThan(y[0][24_000...].map(abs).max()!, 0.05, p.name); XCTAssertLessThan(y[0].map(abs).max()!, 0.9, p.name)
        }
    }
    func testEveryParameterHasTextAndUniqueName() {
        XCTAssertEqual(Set(MasteringAudioUnit.infos.map(\.identifier)).count, MasteringAudioUnit.infos.count)
        for i in MasteringAudioUnit.infos { for v in [i.minimum, i.defaultValue, i.maximum] { XCTAssertFalse(MasteringAudioUnit.format(i.address, v).isEmpty, i.identifier) } }
    }
}
