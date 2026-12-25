// Objective-C face of the C++ rack, imported into Swift through the bridging header.
// Everything real-time lives in C++; no Swift or Objective-C runs on the audio thread.
#import <AVFoundation/AVFoundation.h>
#import <AudioToolbox/AudioToolbox.h>
#import <Foundation/Foundation.h>

NS_ASSUME_NONNULL_BEGIN

/// One row of the parameter table in Core/Parameters.hpp.
@interface VMParameterInfo : NSObject
@property (nonatomic, readonly) AUParameterAddress address;
@property (nonatomic, readonly) NSInteger module;
@property (nonatomic, readonly, copy) NSString *identifier;
@property (nonatomic, readonly, copy) NSString *name;
@property (nonatomic, readonly, copy) NSString *unit;
@property (nonatomic, readonly) float minimum, maximum, defaultValue;
@property (nonatomic, readonly, copy) NSArray<NSString *> *labels;   // empty for continuous parameters
@property (nonatomic, readonly) BOOL logarithmic;
@end

typedef struct {
    float inPeak[2], outPeak[2];        // linear
    float vu, correlation, matchDb;
    float gainReduction[15], bandReduction[4], vocalReduction[4], choirHz;
    float modulePeak[15][2];   // vocal: de-esser, plosive, compressor, breath
    double momentary, shortTerm, integrated, range, truePeak, samplePeak, crest;   // -infinity when nothing measured yet
    int phaseWarning, recoveries;
} VMMeters;

@interface VMFactoryPreset : NSObject
@property (nonatomic, readonly, copy) NSString *category, *name, *summary;
/// Parameter address to value, complete.
@property (nonatomic, readonly, copy) NSDictionary<NSNumber *, NSNumber *> *values;
@end

@interface VMBridge : NSObject
@property (class, nonatomic, readonly) NSArray<VMFactoryPreset *> *factoryPresets;
@property (class, nonatomic, readonly) NSArray<VMParameterInfo *> *parameters;

- (void)setParameter:(AUParameterAddress)address value:(AUValue)value;
- (AUValue)valueForParameter:(AUParameterAddress)address;
/// Reverb family of each algorithm, in algorithm order.
@property (class, nonatomic, readonly) NSArray<NSString *> *reverbFamilies;
/// Settings an algorithm starts from: parameter address to value.
+ (NSDictionary<NSNumber *, NSNumber *> *)choirStartForMode:(NSInteger)mode;
+ (NSDictionary<NSNumber *, NSNumber *> *)reverbStartForAlgorithm:(NSInteger)algorithm;
@property (class, nonatomic, readonly) NSArray<NSNumber *> *defaultModuleOrder;
@property (nonatomic, readonly) double tailSeconds;
/// Module numbers in processing order: every module except input, limiter and global.
@property (nonatomic, copy) NSArray<NSNumber *> *moduleOrder;
@property (nonatomic) BOOL bypass;
@property (nonatomic, readonly) NSInteger latencyFrames;

- (void)allocateWithSampleRate:(double)sampleRate inputChannels:(AVAudioChannelCount)inputs outputChannels:(AVAudioChannelCount)outputs maxFrames:(AUAudioFrameCount)maxFrames;
- (void)releaseResources;
- (AUInternalRenderBlock)makeRenderBlock;

- (VMMeters)meters;
- (void)resetLoudness;
/// Exact response in dB of the mastering EQ (module 1; path 0 stereo, 1 mid, 2 side) or the vocal EQ (module 13) for the current settings. Main thread.
- (void)responseOfModule:(NSInteger)module path:(NSInteger)path frequencies:(const float *)hz count:(NSInteger)count into:(float *)db;
/// The newest `count` output samples (at most 512) for the vectorscope.
- (void)scopeLeft:(float *)left right:(float *)right count:(NSInteger)count;
@end

NS_ASSUME_NONNULL_END
