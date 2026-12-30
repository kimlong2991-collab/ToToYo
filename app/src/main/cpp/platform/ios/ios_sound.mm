#import <AVFoundation/AVFoundation.h>

#include "platform/ios/ios_sound.h"

#include <algorithm>
#include <cstring>

#include "audio/voice.h"
#include "core/log.h"

namespace totoyo {
namespace {

constexpr AudioUnitElement kSpeaker = 0;
constexpr AudioUnitElement kMicrophone = 1;

bool works(OSStatus status, const char* what) {
    if (status == noErr) {
        return true;
    }
    LOG_ERROR("Sound: %s failed with %d", what, static_cast<int>(status));
    return false;
}

template <typename T>
bool setValue(AudioUnit unit, AudioUnitPropertyID id, AudioUnitScope scope, AudioUnitElement element, const T& value, const char* what) {
    return works(AudioUnitSetProperty(unit, id, scope, element, &value, static_cast<UInt32>(sizeof(value))), what);
}

bool useSession(bool mic) {
    AVAudioSession* session = [AVAudioSession sharedInstance];
    NSError* error = nil;
    if (mic) {
        [session setCategory:AVAudioSessionCategoryPlayAndRecord
                        mode:AVAudioSessionModeVoiceChat
                     options:static_cast<AVAudioSessionCategoryOptions>(AVAudioSessionCategoryOptionDefaultToSpeaker | AVAudioSessionCategoryOptionAllowBluetooth)
                       error:&error];
    } else {
        [session setCategory:AVAudioSessionCategoryPlayback mode:AVAudioSessionModeDefault options:static_cast<AVAudioSessionCategoryOptions>(0) error:&error];
    }
    if (error != nil) {
        LOG_ERROR("Sound: %s", error.localizedDescription.UTF8String);
        error = nil;
    }
    // Little delay between a shot and its sound.
    [session setPreferredIOBufferDuration:0.010 error:nil];
    if (![session setActive:YES error:&error]) {
        LOG_ERROR("Sound: %s", error.localizedDescription.UTF8String);
        return false;
    }
    return true;
}

}  // namespace

OSStatus IosSound::onPlay(void* self, AudioUnitRenderActionFlags*, const AudioTimeStamp*, UInt32, UInt32 frames, AudioBufferList* data) {
    auto& sound = *static_cast<IosSound*>(self);
    sound.mixer_.render(static_cast<float*>(data->mBuffers[0].mData), static_cast<int>(frames), sound.rate_);
    return noErr;
}

OSStatus IosSound::onRecord(void* self, AudioUnitRenderActionFlags* flags, const AudioTimeStamp* time, UInt32 bus, UInt32 frames, AudioBufferList*) {
    auto& sound = *static_cast<IosSound*>(self);
    if (frames > kMostFrames) {
        return noErr;
    }
    AudioBufferList list;
    list.mNumberBuffers = 1;
    list.mBuffers[0].mNumberChannels = 1;
    list.mBuffers[0].mDataByteSize = frames * static_cast<UInt32>(sizeof(int16_t));
    list.mBuffers[0].mData = sound.piece_.data();
    const OSStatus status = AudioUnitRender(sound.unit_, flags, time, bus, frames, &list);
    if (status != noErr) {
        return status;
    }
    const std::size_t at = sound.written_.load(std::memory_order_relaxed);
    const std::size_t free = kRoom - (at - sound.read_.load(std::memory_order_acquire));
    const std::size_t count = std::min<std::size_t>(free, frames);
    for (std::size_t i = 0; i < count; ++i) {
        sound.samples_[(at + i) % kRoom] = sound.piece_[i];
    }
    sound.written_.store(at + count, std::memory_order_release);
    return noErr;
}

bool IosSound::open() {
    if (!useSession(mic_)) {
        return false;
    }
    AudioComponentDescription wanted = {};
    wanted.componentType = kAudioUnitType_Output;
    wanted.componentSubType = mic_ ? kAudioUnitSubType_VoiceProcessingIO : kAudioUnitSubType_RemoteIO;
    wanted.componentManufacturer = kAudioUnitManufacturer_Apple;
    const AudioComponent component = AudioComponentFindNext(nullptr, &wanted);
    if (component == nullptr || !works(AudioComponentInstanceNew(component, &unit_), "opening")) {
        unit_ = nullptr;
        return false;
    }
    const double rate = [AVAudioSession sharedInstance].sampleRate;
    rate_ = rate >= 8000.0 ? static_cast<int>(rate) : 48000;

    AudioStreamBasicDescription out = {};
    out.mSampleRate = rate_;
    out.mFormatID = kAudioFormatLinearPCM;
    out.mFormatFlags = kAudioFormatFlagIsFloat | kAudioFormatFlagIsPacked;
    out.mBitsPerChannel = 32;
    out.mChannelsPerFrame = 2;
    out.mFramesPerPacket = 1;
    out.mBytesPerFrame = 8;
    out.mBytesPerPacket = 8;
    AURenderCallbackStruct play = {};
    play.inputProc = onPlay;
    play.inputProcRefCon = this;
    bool good = setValue(unit_, kAudioUnitProperty_StreamFormat, kAudioUnitScope_Input, kSpeaker, out, "the format of the speaker") &&
                setValue(unit_, kAudioUnitProperty_SetRenderCallback, kAudioUnitScope_Input, kSpeaker, play, "the speaker");
    if (good && mic_) {
        AudioStreamBasicDescription in = {};
        in.mSampleRate = kVoiceRate;
        in.mFormatID = kAudioFormatLinearPCM;
        in.mFormatFlags = kAudioFormatFlagIsSignedInteger | kAudioFormatFlagIsPacked;
        in.mBitsPerChannel = 16;
        in.mChannelsPerFrame = 1;
        in.mFramesPerPacket = 1;
        in.mBytesPerFrame = 2;
        in.mBytesPerPacket = 2;
        AURenderCallbackStruct record = {};
        record.inputProc = onRecord;
        record.inputProcRefCon = this;
        const UInt32 on = 1;
        good = setValue(unit_, kAudioOutputUnitProperty_EnableIO, kAudioUnitScope_Input, kMicrophone, on, "the microphone") &&
               setValue(unit_, kAudioUnitProperty_StreamFormat, kAudioUnitScope_Output, kMicrophone, in, "the format of the microphone") &&
               setValue(unit_, kAudioOutputUnitProperty_SetInputCallback, kAudioUnitScope_Global, kMicrophone, record, "recording");
    }
    if (!good || !works(AudioUnitInitialize(unit_), "preparing") || !works(AudioOutputUnitStart(unit_), "starting")) {
        close();
        return false;
    }
    return true;
}

void IosSound::close() {
    if (unit_ != nullptr) {
        AudioOutputUnitStop(unit_);
        AudioUnitUninitialize(unit_);
        AudioComponentInstanceDispose(unit_);
        unit_ = nullptr;
    }
    read_.store(written_.load());
}

void IosSound::start() {
    wanted_ = true;
    retries_ = 0;
    broken_.store(false);
    if (unit_ == nullptr) {
        open();
    }
}

void IosSound::stop() {
    wanted_ = false;
    close();
}

void IosSound::keepAlive() {
    // A broken sound device must not cost time in every frame.
    constexpr int kMostRetries = 20;
    if (wanted_ && broken_.exchange(false) && retries_ < kMostRetries) {
        ++retries_;
        close();
        open();
    }
}

bool IosSound::openMic() {
    if (micOpen()) {
        return true;
    }
    close();
    mic_ = true;
    if (open()) {
        return true;
    }
    closeMic();
    return false;
}

void IosSound::closeMic() {
    if (!mic_) {
        return;
    }
    close();
    mic_ = false;
    if (wanted_) {
        open();
    }
}

void IosSound::micTake(std::vector<int16_t>* to) {
    const std::size_t end = written_.load(std::memory_order_acquire);
    std::size_t at = read_.load(std::memory_order_relaxed);
    for (; at != end; ++at) {
        to->push_back(samples_[at % kRoom]);
    }
    read_.store(at, std::memory_order_release);
}

}  // namespace totoyo
