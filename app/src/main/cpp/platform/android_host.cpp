#include "platform/android_host.h"

#include <android/asset_manager.h>
#include <game-activity/GameActivity.h>
#include <time.h>

#include <atomic>

#include "core/log.h"

namespace totoyo {
namespace {

// Written by Android's main thread and the download thread, read by the game thread.
std::atomic<int> screenRate{60};
std::atomic<int> backPresses{0};
std::atomic<int> downloadState{0};
std::atomic<int64_t> downloadDone{0};
std::atomic<int64_t> downloadTotal{0};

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

std::string AndroidHost::dataFile() const {
    // Empty until the file is complete and checked.
    if (downloadStatus().state != DownloadStatus::State::kReady) {
        return "";
    }
    return std::string(activity_->internalDataPath) + "/gamedata/totoyo-data.pak";
}

DownloadStatus AndroidHost::downloadStatus() const {
    return {static_cast<DownloadStatus::State>(downloadState.load()), downloadDone.load(),
            downloadTotal.load()};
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

bool AndroidHost::connectionCostsMoney() const {
    if (env_ == nullptr) {
        return false;
    }
    const jclass type = env_->GetObjectClass(activity_->javaGameActivity);
    const jmethodID id = env_->GetMethodID(type, "connectionCostsMoney", "()Z");
    jboolean result = JNI_FALSE;
    if (!forget()) {
        result = env_->CallBooleanMethod(activity_->javaGameActivity, id);
        forget();
    }
    env_->DeleteLocalRef(type);
    return result == JNI_TRUE;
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
    JNIEnv*, jobject, jint state, jlong done, jlong total) {
    totoyo::downloadDone.store(done);
    totoyo::downloadTotal.store(total);
    totoyo::downloadState.store(state);
}
