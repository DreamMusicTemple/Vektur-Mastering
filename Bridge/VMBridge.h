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
    float gainReduction[12], bandReduction[4];
    double momentary, shortTerm, integrated, range, truePeak, samplePeak, crest;   // -infinity when nothing measured yet
    int phaseWarning, recoveries;
} VMMeters;

@interface VMBridge : NSObject
@property (class, nonatomic, readonly) NSArray<VMParameterInfo *> *parameters;

- (void)setParameter:(AUParameterAddress)address value:(AUValue)value;
- (AUValue)valueForParameter:(AUParameterAddress)address;
/// Module numbers (1...9) in processing order.
@property (nonatomic, copy) NSArray<NSNumber *> *moduleOrder;
@property (nonatomic) BOOL bypass;
@property (nonatomic, readonly) NSInteger latencyFrames;

- (void)allocateWithSampleRate:(double)sampleRate inputChannels:(AVAudioChannelCount)inputs outputChannels:(AVAudioChannelCount)outputs maxFrames:(AUAudioFrameCount)maxFrames;
- (void)releaseResources;
- (AUInternalRenderBlock)makeRenderBlock;

- (VMMeters)meters;
- (void)resetLoudness;
@end

NS_ASSUME_NONNULL_END
