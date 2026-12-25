#import "VMBridge.h"
#include "Presets.hpp"
#include "Rack.hpp"
#include <cstdlib>
#include <memory>

@implementation VMParameterInfo
- (instancetype)initWithDef:(const vm::ParamDef &)d {
    if ((self = [super init])) {
        _address = (AUParameterAddress)d.address; _module = d.address / 100;
        _identifier = [NSString stringWithUTF8String:d.id.c_str()]; _name = [NSString stringWithUTF8String:d.name.c_str()]; _unit = [NSString stringWithUTF8String:d.unit.c_str()];
        _minimum = (float)d.min; _maximum = (float)d.max; _defaultValue = (float)d.def; _logarithmic = d.log;
        _labels = d.labels ? [[NSString stringWithUTF8String:d.labels] componentsSeparatedByString:@"|"] : @[];
    }
    return self;
}
@end

@implementation VMFactoryPreset
- (instancetype)initWithPreset:(const vm::FactoryPreset &)p {
    if ((self = [super init])) {
        _category = [NSString stringWithUTF8String:p.category]; _name = [NSString stringWithUTF8String:p.name]; _summary = [NSString stringWithUTF8String:p.description];
        NSMutableDictionary *d = [NSMutableDictionary dictionary]; vm::applyPreset(p, [&](int a, double v) { d[@(a)] = @(v); }); _values = [d copy];
    }
    return self;
}
@end

namespace {
struct RenderState {
    vm::Rack rack;
    AudioBufferList *input = nullptr;
    std::vector<float> inMem[2], outMem[2];
    AUAudioFrameCount maxFrames = 0;
    UInt32 inCh = 2, outCh = 2;
    std::atomic<bool> ready{false};
    RenderState() { input = (AudioBufferList *)calloc(1, sizeof(AudioBufferList) + sizeof(AudioBuffer)); input->mNumberBuffers = 2; }
    ~RenderState() { free(input); }
};
inline void applyEvent(RenderState *st, const AURenderEvent *ev) {
    if (ev->head.eventType == AURenderEventParameter || ev->head.eventType == AURenderEventParameterRamp)
        st->rack.setParameter((int)ev->parameter.parameterAddress, ev->parameter.value);   // the rack smooths every change itself
}
}  // namespace

@implementation VMBridge {
    std::unique_ptr<RenderState> _state;
    std::unique_ptr<vm::Equaliser> _uiEq;      // a second copy for drawing curves, so the display never touches the audio thread
    std::unique_ptr<vm::Vocal> _uiVocal;
}
- (instancetype)init {
    if ((self = [super init])) { _state = std::make_unique<RenderState>(); }
    return self;
}
+ (NSArray<VMParameterInfo *> *)parameters {
    static NSArray<VMParameterInfo *> *list; static dispatch_once_t once;
    dispatch_once(&once, ^{
        NSMutableArray *a = [NSMutableArray array];
        for (const auto &d : vm::paramTable()) [a addObject:[[VMParameterInfo alloc] initWithDef:d]];
        list = [a copy];
    });
    return list;
}
+ (NSArray<VMFactoryPreset *> *)factoryPresets {
    static NSArray<VMFactoryPreset *> *list; static dispatch_once_t once;
    dispatch_once(&once, ^{
        NSMutableArray *a = [NSMutableArray array];
        for (const auto &p : vm::factoryPresets()) [a addObject:[[VMFactoryPreset alloc] initWithPreset:p]];
        list = [a copy];
    });
    return list;
}
+ (NSArray<NSString *> *)reverbFamilies {
    NSMutableArray *a = [NSMutableArray array];
    for (const auto &r : vm::kRvAlgos) [a addObject:[NSString stringWithUTF8String:r.family]];
    return a;
}
+ (NSDictionary<NSNumber *, NSNumber *> *)reverbStartForAlgorithm:(NSInteger)algorithm {
    NSMutableDictionary *d = [NSMutableDictionary dictionary];
    for (const auto &p : vm::reverbDefaults((int)algorithm)) d[@(vm::mReverb * 100 + p.first)] = @(p.second);
    return d;
}
+ (NSDictionary<NSNumber *, NSNumber *> *)choirStartForMode:(NSInteger)mode {
    NSMutableDictionary *d = [NSMutableDictionary dictionary];
    for (const auto &p : vm::choirDefaults((int)mode)) d[@(vm::mChoir * 100 + p.first)] = @(p.second);
    return d;
}
+ (NSArray<NSNumber *> *)defaultModuleOrder {
    NSMutableArray *a = [NSMutableArray array];
    for (int m : vm::kDefaultOrder) [a addObject:@(m)];
    return a;
}
- (double)tailSeconds { return _state->rack.tailSeconds(); }
- (void)setParameter:(AUParameterAddress)address value:(AUValue)value { _state->rack.setParameter((int)address, value); }
- (AUValue)valueForParameter:(AUParameterAddress)address { return (AUValue)_state->rack.getParameter((int)address); }
- (NSArray<NSNumber *> *)moduleOrder {
    int o[vm::kMovable]; _state->rack.getOrder(o); NSMutableArray *a = [NSMutableArray array];
    for (int v : o) [a addObject:@(v)];
    return a;
}
- (void)setModuleOrder:(NSArray<NSNumber *> *)order {
    if (order.count != vm::kMovable) return;
    int o[vm::kMovable]; for (NSUInteger i = 0; i < order.count; i++) o[i] = order[i].intValue;
    _state->rack.setOrder(o);   // ignores anything that is not a permutation
}
- (void)setBypass:(BOOL)bypass { _bypass = bypass; _state->rack.setHostBypass(bypass); }
- (NSInteger)latencyFrames { return _state->rack.latencyFrames(); }

- (void)allocateWithSampleRate:(double)sampleRate inputChannels:(AVAudioChannelCount)inputs outputChannels:(AVAudioChannelCount)outputs maxFrames:(AUAudioFrameCount)maxFrames {
    RenderState *st = _state.get();
    st->ready.store(false, std::memory_order_release);
    st->maxFrames = maxFrames; st->inCh = inputs >= 2 ? 2 : 1; st->outCh = outputs >= 2 ? 2 : 1;
    for (int i = 0; i < 2; i++) { st->inMem[i].assign(maxFrames, 0.f); st->outMem[i].assign(maxFrames, 0.f); }
    st->rack.prepare(sampleRate);
    st->ready.store(true, std::memory_order_release);
}
- (void)releaseResources { _state->ready.store(false, std::memory_order_release); }

- (AUInternalRenderBlock)makeRenderBlock {
    RenderState *st = _state.get();   // raw pointer: the block must not retain or message self
    return ^AUAudioUnitStatus(AudioUnitRenderActionFlags *flags, const AudioTimeStamp *timestamp, AUAudioFrameCount frames, NSInteger bus, AudioBufferList *output, const AURenderEvent *events, AURenderPullInputBlock __unsafe_unretained pull) {
        if (!st->ready.load(std::memory_order_acquire)) return kAudioUnitErr_Uninitialized;
        if (frames > st->maxFrames) return kAudioUnitErr_TooManyFramesToProcess;
        if (pull == nil) return kAudioUnitErr_NoConnection;
        AudioBufferList *in = st->input; in->mNumberBuffers = st->inCh;
        for (UInt32 i = 0; i < st->inCh; ++i) { in->mBuffers[i].mNumberChannels = 1; in->mBuffers[i].mDataByteSize = frames * (UInt32)sizeof(float); in->mBuffers[i].mData = st->inMem[i].data(); }
        AudioUnitRenderActionFlags pullFlags = 0;
        const AUAudioUnitStatus err = pull(&pullFlags, timestamp, frames, 0, in);
        if (err != noErr) return err;
        const UInt32 outN = output->mNumberBuffers;
        for (UInt32 i = 0; i < outN; ++i) {   // hosts may pass null buffers and expect ours
            if (output->mBuffers[i].mData == nullptr) output->mBuffers[i].mData = st->outMem[i < 2 ? i : 1].data();
            output->mBuffers[i].mDataByteSize = frames * (UInt32)sizeof(float);
        }
        const float *inL = (const float *)in->mBuffers[0].mData, *inR = st->inCh > 1 ? (const float *)in->mBuffers[1].mData : nullptr;
        float *outL = (float *)output->mBuffers[0].mData, *outR = outN > 1 ? (float *)output->mBuffers[1].mData : nullptr;
        // split at each automation event
        const AUEventSampleTime now = (AUEventSampleTime)timestamp->mSampleTime; const AURenderEvent *ev = events; AUAudioFrameCount done = 0;
        while (done < frames) {
            while (ev && (ev->head.eventSampleTime - now) <= (AUEventSampleTime)done) { applyEvent(st, ev); ev = ev->head.next; }
            AUAudioFrameCount end = frames;
            if (ev) { const AUEventSampleTime t = ev->head.eventSampleTime - now; if (t > (AUEventSampleTime)done && t < (AUEventSampleTime)frames) end = (AUAudioFrameCount)t; }
            st->rack.process(inL + done, inR ? inR + done : nullptr, outL + done, outR ? outR + done : nullptr, (int)(end - done));
            done = end;
        }
        while (ev) { applyEvent(st, ev); ev = ev->head.next; }
        return noErr;
    };
}
- (VMMeters)meters {
    VMMeters m = {}; vm::Telemetry &t = _state->rack.telemetry; const auto r = std::memory_order_relaxed;
    for (int c = 0; c < 2; c++) { m.inPeak[c] = t.inPeak[c].load(r); m.outPeak[c] = t.outPeak[c].load(r); }
    m.vu = t.vu.load(r); m.correlation = t.correlation.load(r); m.matchDb = t.matchDb.load(r);
    for (int i = 0; i < vm::kModuleCount; i++) m.gainReduction[i] = t.gr[i].load(r);
    for (int i = 0; i < 4; i++) m.bandReduction[i] = t.bandGr[i].load(r);
    vm::LoudnessMeter &l = _state->rack.outputLoudness();
    m.momentary = l.momentary.load(r); m.shortTerm = l.shortTerm.load(r); m.integrated = l.integrated.load(r); m.range = l.range.load(r); m.truePeak = l.truePeakDb.load(r); m.samplePeak = l.samplePeakDb.load(r); m.crest = l.crestDb.load(r);
    for (int i = 0; i < 4; i++) m.vocalReduction[i] = t.vocalGr[i].load(r);
    for (int i = 0; i < vm::kModuleCount; i++) for (int c = 0; c < 2; c++) m.modulePeak[i][c] = t.modPeak[i][c].load(r);
    m.choirHz = t.choirHz.load(r);
    m.phaseWarning = t.phaseWarning.load(r); m.recoveries = (int)t.recoveries.load(r);
    return m;
}
- (void)responseOfModule:(NSInteger)module path:(NSInteger)path frequencies:(const float *)hz count:(NSInteger)count into:(float *)db {
    double p[80] = {}, l[4] = {}, r[4] = {};
    for (int k = 0; k < 80; k++) p[k] = _state->rack.getParameter((int)module * 100 + k);
    if (module == vm::mVocal) {
        if (!_uiVocal) { _uiVocal = std::make_unique<vm::Vocal>(); _uiVocal->prepare(48000); }
        _uiVocal->reset(); _uiVocal->update(p, 0); _uiVocal->process(l, r, 4);
        for (NSInteger i = 0; i < count; i++) db[i] = (float)_uiVocal->responseDb(hz[i]);
    } else {
        if (!_uiEq) { _uiEq = std::make_unique<vm::Equaliser>(); _uiEq->prepare(48000); }
        _uiEq->reset(); _uiEq->update(p, 0); _uiEq->process(l, r, 4);
        for (NSInteger i = 0; i < count; i++) db[i] = (float)_uiEq->responseDb(hz[i], (int)path);
    }
}
- (void)scopeLeft:(float *)left right:(float *)right count:(NSInteger)count {
    vm::Telemetry &t = _state->rack.telemetry; const uint32_t end = t.scopePos.load(std::memory_order_relaxed); const uint32_t m = vm::Telemetry::kScope - 1;
    for (NSInteger i = 0; i < count; i++) { const uint32_t k = (end - (uint32_t)count + (uint32_t)i) & m; left[i] = t.scope[0][k].load(std::memory_order_relaxed); right[i] = t.scope[1][k].load(std::memory_order_relaxed); }
}
- (void)resetLoudness { _state->rack.outputLoudness().requestReset(); }
@end
