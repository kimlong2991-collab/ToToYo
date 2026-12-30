#include "platform/android_host.h"

#include <android/asset_manager.h>
#include <game-activity/GameActivity.h>
#include <time.h>

#include <algorithm>
#include <atomic>
#include <mutex>
#include <string>
#include <utility>

#include "core/log.h"
#include "platform/guard.h"

namespace totoyo {
namespace {

// Written by Android's main thread and the download thread, read by the game thread.
std::atomic<int> screenRate{60};
std::atomic<int> backPresses{0};
std::atomic<int> downloadState{0};
std::atomic<int64_t> downloadDone{0};
std::atomic<int64_t> downloadTotal{0};
std::atomic<int> downloadRevision{0};
std::mutex appLock;
AppUpdate appNow;
std::string appKeyNow;  // guarded by appLock too
std::atomic<int> netState{0};
std::atomic<int> netPing{0};
std::atomic<int> micAnswer{0};  // 1 yes, 2 no
std::mutex netLock;
std::vector<std::string> netMessages;

}  // namespace

AndroidHost::AndroidHost(GameActivity* activity) : activity_(activity) {
    if (activity_->vm->AttachCurrentThread(&env_, nullptr) != JNI_OK) {
        LOG_ERROR("Could not connect the game thread to Java");
        env_ = nullptr;
    }
}

AndroidHost::~AndroidHost() {
    if (env_ != nullptr) {
        activity_->vm->DetachCurrentThread();
    }
}

std::vector<uint8_t> AndroidHost::loadAsset(const char* name) {
    AAsset* asset = AAssetManager_open(activity_->assetManager, name, AASSET_MODE_BUFFER);
    if (asset == nullptr) {
        return {};
    }
    std::vector<uint8_t> bytes(static_cast<std::size_t>(AAsset_getLength64(asset)));
    std::size_t done = 0;
    while (done < bytes.size()) {
        const int count = AAsset_read(asset, bytes.data() + done, bytes.size() - done);
        if (count <= 0) {
            bytes.clear();
            break;
        }
        done += static_cast<std::size_t>(count);
    }
    AAsset_close(asset);
    return bytes;
}

std::string AndroidHost::saveFile() const {
    return std::string(activity_->internalDataPath) + "/totoyo.save";
}

std::string AndroidHost::contentFolder() const {
    return std::string(activity_->internalDataPath) + "/content";
}

DownloadStatus AndroidHost::downloadStatus() const {
    return {static_cast<DownloadStatus::State>(downloadState.load()), downloadDone.load(),
            downloadTotal.load(), downloadRevision.load()};
}

AppUpdate AndroidHost::appUpdate() const {
    const std::lock_guard<std::mutex> guard(appLock);
    return appNow;
}

std::string AndroidHost::appKey() const {
    const std::lock_guard<std::mutex> guard(appLock);
    return appKeyNow;
}

int AndroidHost::guardBits() const { return totoyo::guardBits(); }

int64_t AndroidHost::clock() const {
    timespec now{};
    clock_gettime(CLOCK_MONOTONIC, &now);
    return static_cast<int64_t>(now.tv_sec) * 1000 + now.tv_nsec / 1000000;
}

bool AndroidHost::forget() const {
    // A Java error left in place would crash the next call.
    if (env_->ExceptionCheck() == JNI_FALSE) {
        return false;
    }
    env_->ExceptionDescribe();
    env_->ExceptionClear();
    return true;
}

void AndroidHost::call(const char* method) const {
    if (env_ == nullptr) {
        return;
    }
    const jclass type = env_->GetObjectClass(activity_->javaGameActivity);
    const jmethodID id = env_->GetMethodID(type, method, "()V");
    if (!forget()) {
        env_->CallVoidMethod(activity_->javaGameActivity, id);
        forget();
    }
    env_->DeleteLocalRef(type);
}

void AndroidHost::startDownload() {
    call("startDownload");
}

void AndroidHost::pauseDownload() {
    call("pauseDownload");
}

void AndroidHost::lookForUpdate() {
    call("lookForUpdate");
}

void AndroidHost::lookForApp() {
    call("lookForApp");
}

void AndroidHost::startApp() {
    call("startApp");
}

void AndroidHost::pauseApp() {
    call("pauseApp");
}

void AndroidHost::installApp() {
    call("installApp");
}

bool AndroidHost::ask(const char* method) const {
    if (env_ == nullptr) {
        return false;
    }
    const jclass type = env_->GetObjectClass(activity_->javaGameActivity);
    const jmethodID id = env_->GetMethodID(type, method, "()Z");
    jboolean result = JNI_FALSE;
    if (!forget()) {
        result = env_->CallBooleanMethod(activity_->javaGameActivity, id);
        forget();
    }
    env_->DeleteLocalRef(type);
    return result == JNI_TRUE;
}

bool AndroidHost::connectionCostsMoney() const {
    return ask("connectionCostsMoney");
}

void AndroidHost::setMic(bool on) {
    if (!on) {
        mic_.stop();
        micState_ = MicState::kOff;
        return;
    }
    if (micState_ == MicState::kOn || micState_ == MicState::kAsking) {
        return;
    }
    micRetries_ = 0;
    if (ask("microphoneAllowed")) {
        micState_ = mic_.start() ? MicState::kOn : MicState::kBroken;
        return;
    }
    micAnswer.store(0);
    micState_ = MicState::kAsking;
    call("askForMicrophone");
}

void AndroidHost::micTake(std::vector<int16_t>* to, int* rate) {
    if (micState_ == MicState::kAsking) {
        const int answer = micAnswer.load();
        if (answer == 0 || paused_) {
            return;
        }
        micState_ = answer == 2 ? MicState::kRefused : mic_.start() ? MicState::kOn : MicState::kBroken;
    }
    if (micState_ != MicState::kOn || paused_) {
        return;
    }
    if (!mic_.running()) {
        // Headphones came or went, or the app was away.
        constexpr int kMostRetries = 20;
        if (++micRetries_ > kMostRetries || !mic_.start()) {
            micState_ = MicState::kBroken;
            return;
        }
    }
    mic_.take(to);
    *rate = mic_.rate();
}

void AndroidHost::pauseMic() {
    paused_ = true;
    mic_.stop();
}

int AndroidHost::fastestScreen() const {
    return screenRate.load();
}

void AndroidHost::useFrameRate(int framesPerSecond) const {
    if (env_ == nullptr) {
        return;
    }
    const jclass type = env_->GetObjectClass(activity_->javaGameActivity);
    const jmethodID id = env_->GetMethodID(type, "useFrameRate", "(I)V");
    if (!forget()) {
        env_->CallVoidMethod(activity_->javaGameActivity, id, static_cast<jint>(framesPerSecond));
        forget();
    }
    env_->DeleteLocalRef(type);
}

int64_t AndroidHost::today() const {
    const time_t now = time(nullptr);
    tm local{};
    localtime_r(&now, &local);
    return (static_cast<int64_t>(now) + local.tm_gmtoff) / 86400;
}

uint32_t AndroidHost::randomSeed() const {
    timespec now{};
    clock_gettime(CLOCK_REALTIME, &now);
    return static_cast<uint32_t>(now.tv_nsec) ^ static_cast<uint32_t>(now.tv_sec) * 2654435761u;
}

void AndroidHost::quit() {
    GameActivity_finish(activity_);
}

NetStatus AndroidHost::netStatus() const {
    return {static_cast<NetStatus::State>(netState.load()), netPing.load()};
}

bool AndroidHost::netSend(const std::string& message) {
    if (env_ == nullptr) {
        return false;
    }
    const auto length = static_cast<jsize>(message.size());
    const jbyteArray bytes = env_->NewByteArray(length);
    if (forget() || bytes == nullptr) {
        return false;
    }
    env_->SetByteArrayRegion(bytes, 0, length, reinterpret_cast<const jbyte*>(message.data()));
    const jclass type = env_->GetObjectClass(activity_->javaGameActivity);
    const jmethodID id = env_->GetMethodID(type, "sendNet", "([B)V");
    bool sent = false;
    if (!forget()) {
        env_->CallVoidMethod(activity_->javaGameActivity, id, bytes);
        sent = !forget();
    }
    env_->DeleteLocalRef(type);
    env_->DeleteLocalRef(bytes);
    return sent;
}

std::vector<std::string> AndroidHost::netTake() {
    const std::lock_guard<std::mutex> guard(netLock);
    return std::exchange(netMessages, {});
}

bool AndroidHost::takeBackPress() {
    int waiting = backPresses.load();
    while (waiting > 0) {
        if (backPresses.compare_exchange_weak(waiting, waiting - 1)) {
            return true;
        }
    }
    return false;
}

}  // namespace totoyo

// Called by MainActivity.kt.
extern "C" JNIEXPORT void JNICALL Java_com_totoyo_game_MainActivity_onBackPress(JNIEnv*, jobject) {
    totoyo::backPresses.fetch_add(1);
}

extern "C" JNIEXPORT void JNICALL Java_com_totoyo_game_MainActivity_onScreenRate(JNIEnv*, jobject,
                                                                                 jint rate) {
    totoyo::screenRate.store(rate);
}

extern "C" JNIEXPORT void JNICALL Java_com_totoyo_game_MainActivity_onDownloadStatus(
    JNIEnv*, jobject, jint state, jlong done, jlong total, jint revision) {
    totoyo::downloadRevision.store(revision);
    totoyo::downloadDone.store(done);
    totoyo::downloadTotal.store(total);
    totoyo::downloadState.store(state);
}

extern "C" JNIEXPORT void JNICALL Java_com_totoyo_game_MainActivity_onAppKey(JNIEnv* env, jobject, jbyteArray key) {
    std::string text(static_cast<std::size_t>(env->GetArrayLength(key)), '\0');
    env->GetByteArrayRegion(key, 0, static_cast<jsize>(text.size()), reinterpret_cast<jbyte*>(text.data()));
    totoyo::startGuard();
    const std::lock_guard<std::mutex> guard(totoyo::appLock);
    totoyo::appKeyNow = std::move(text);
}

extern "C" JNIEXPORT void JNICALL Java_com_totoyo_game_MainActivity_onAppUpdate(
    JNIEnv* env, jobject, jint state, jlong done, jlong total, jbyteArray text) {
    std::string all(static_cast<std::size_t>(env->GetArrayLength(text)), '\0');
    env->GetByteArrayRegion(text, 0, static_cast<jsize>(all.size()), reinterpret_cast<jbyte*>(all.data()));
    std::vector<std::string> lines;
    std::size_t from = 0;
    while (from < all.size()) {
        const std::size_t end = std::min(all.find('\n', from), all.size());
        lines.push_back(all.substr(from, end - from));
        from = end + 1;
    }
    lines.resize(std::max<std::size_t>(lines.size(), 4));
    totoyo::AppUpdate now;
    now.state = static_cast<totoyo::AppUpdate::State>(state);
    now.done = done;
    now.total = total;
    now.version = lines[0];
    now.must = lines[1] == "1";
    now.store = lines[2] == "1";
    now.problem = lines[3];
    now.news.assign(lines.begin() + 4, lines.end());
    const std::lock_guard<std::mutex> guard(totoyo::appLock);
    totoyo::appNow = std::move(now);
}

extern "C" JNIEXPORT void JNICALL Java_com_totoyo_game_MainActivity_onMicrophoneAnswer(JNIEnv*, jobject, jboolean allowed) {
    totoyo::micAnswer.store(allowed == JNI_TRUE ? 1 : 2);
}

extern "C" JNIEXPORT void JNICALL Java_com_totoyo_game_MainActivity_onNetState(JNIEnv*, jobject, jint state, jint ping) {
    totoyo::netPing.store(ping);
    totoyo::netState.store(state);
}

extern "C" JNIEXPORT void JNICALL Java_com_totoyo_game_MainActivity_onNetMessage(JNIEnv* env, jobject, jbyteArray message) {
    std::string text(static_cast<std::size_t>(env->GetArrayLength(message)), '\0');
    env->GetByteArrayRegion(message, 0, static_cast<jsize>(text.size()), reinterpret_cast<jbyte*>(text.data()));
    const std::lock_guard<std::mutex> guard(totoyo::netLock);
    // While the game does not run nobody reads them.
    if (totoyo::netMessages.size() < 2000) {
        totoyo::netMessages.push_back(std::move(text));
    }
}
