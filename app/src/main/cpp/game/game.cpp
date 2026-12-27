#include "game/game.h"

#include <algorithm>
#include <cmath>
#include <cstring>

#include "core/log.h"

namespace totoyo {
namespace {

constexpr float kFadeSeconds = 0.22f;
constexpr float kLeastLoadSeconds = 2.4f;
constexpr float kMatchLoadSeconds = 3.0f;
constexpr int kLoadSteps = 3;

}  // namespace

Game::Game(Host& host) : host_(host), save_(readSave(host.saveFile())) {
    if (save_.playerNumber == 0) {
        save_.playerNumber = 1000 + static_cast<int>(host_.randomSeed() % 9000);
        store();
    }
    if (!font_.parse(host_.loadAsset("ui.font"))) {
        LOG_ERROR("assets/ui.font is missing or damaged");
    }
}

bool Game::createGpu() {
    gpu_ = std::make_unique<Gpu>();
    worldBuilt_ = false;
    if (!gpu_->ui.create(font_) || !gpu_->scene.create() || !gpu_->target.create()) {
        LOG_ERROR("Could not prepare drawing");
        gpu_.reset();
        ui_.reset();
        return false;
    }
    ui_ = std::make_unique<Ui>(gpu_->ui, font_);
    gpu_->title.build();
    applyLook();
    if (screen_ != Screen::kLoading) {
        // The context was replaced in the middle of the game: load everything again at once.
        gpu_->lobby.build();
        applySky();
        if (screen_ == Screen::kMatch) {
            gpu_->match.build();
            worldBuilt_ = gpu_->match.world.buildSome(world_, WorldMap::kCells * WorldMap::kCells);
        }
    } else {
        loadStep_ = 0;
    }
    return true;
}

void Game::releaseGpu() {
    if (!gpu_) {
        return;
    }
    if (gpu_->sky != 0) {
        glDeleteTextures(1, &gpu_->sky);
    }
    gpu_->ui.destroy();
    gpu_->scene.destroy();
    gpu_->target.destroy();
    gpu_->match.world.destroy();
    ui_.reset();
    gpu_.reset();
}

void Game::store() {
    if (!writeSave(host_.saveFile(), save_)) {
        LOG_ERROR("Could not write the save file");
    }
}

void Game::toast(std::string text) {
    toast_ = std::move(text);
    toastLeft_ = 2.2f;
}

void Game::go(Screen next) {
    nextScreen_ = next;
}

void Game::paused() {
    store();
    if (screen_ == Screen::kMatch && popup_ == Popup::kNone) {
        openPopup(Popup::kPause);
    }
}

std::size_t Game::skyInUse() const {
    std::size_t sky = save_.wornOn(Shelf::kSky);
    if (wardrobe_ != Wardrobe::kClosed && preview_.shelf == Shelf::kSky) {
        sky = preview_.item;
    }
    return kSkies[sky].needsGameData && !pack_.isOpen() ? 0 : sky;
}

void Game::applyLook() {
    if (!gpu_) {
        return;
    }
    std::size_t look[kShelfCount];
    std::copy(save_.worn.begin(), save_.worn.end(), look);
    if (wardrobe_ != Wardrobe::kClosed) {
        look[static_cast<std::size_t>(preview_.shelf)] = preview_.item;
    }
    gpu_->hero.build(kOutfits[look[0]], kBlades[look[1]]);
    gpu_->pet.build(look[2]);
}

void Game::applySky() {
    if (!gpu_) {
        return;
    }
    if (gpu_->sky != 0) {
        glDeleteTextures(1, &gpu_->sky);
        gpu_->sky = 0;
    }
    const Item& item = kSkies[skyInUse()];
    if (!item.needsGameData) {
        return;
    }
    const std::vector<uint8_t> picture = pack_.load(std::string("sky/") + item.id);
    uint16_t size[2] = {0, 0};
    if (picture.size() >= sizeof(size)) {
        std::memcpy(size, picture.data(), sizeof(size));
    }
    if (size[0] == 0 || size[1] == 0 ||
        picture.size() != sizeof(size) + std::size_t{size[0]} * size[1] * 3) {
        LOG_ERROR("Sky %s is damaged", item.id);
        return;
    }
    glGenTextures(1, &gpu_->sky);
    glBindTexture(GL_TEXTURE_2D, gpu_->sky);
    glPixelStorei(GL_UNPACK_ALIGNMENT, 1);
    glTexImage2D(GL_TEXTURE_2D, 0, GL_RGB8, size[0], size[1], 0, GL_RGB, GL_UNSIGNED_BYTE,
                 picture.data() + sizeof(size));
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_REPEAT);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
}

void Game::stepLoading(float stepSeconds) {
    // One piece of work per frame, so the bar keeps moving.
    if (loadStep_ == 0) {
        gpu_->lobby.build();
    } else if (loadStep_ == 1) {
        pack_.open(host_.dataFile());
    } else if (loadStep_ == 2) {
        applySky();
    }
    loadStep_ = std::min(loadStep_ + 1, kLoadSteps);
    const float ready = static_cast<float>(loadStep_) / kLoadSteps;
    loadShown_ = std::min(ready, loadShown_ + stepSeconds / kLeastLoadSeconds);
    if (loadShown_ >= 1.0f && nextScreen_ == Screen::kLoading) {
        go(Screen::kTitle);
    }
}

void Game::stepMatchLoading(float stepSeconds) {
    // The island is made once and kept. Later matches only wait for the short bar.
    if (!world_.ready()) {
        world_.generate();
    } else if (!worldBuilt_) {
        if (gpu_->match.world.progress() <= 0.0f) {
            gpu_->match.build();
        }
        worldBuilt_ = gpu_->match.world.buildSome(world_, 4);
    }
    const float ready = worldBuilt_ ? 1.0f : 0.95f * gpu_->match.world.progress();
    matchLoad_ = std::min(ready, matchLoad_ + stepSeconds / kMatchLoadSeconds);
    if (matchLoad_ >= 1.0f && nextScreen_ == Screen::kMatchLoading) {
        go(Screen::kMatch);
    }
}

void Game::stepDownload() {
    using State = DownloadStatus::State;
    const DownloadStatus status = host_.downloadStatus();
    if (status.state != lastDownload_) {
        if (status.state == State::kReady && !pack_.isOpen()) {
            if (pack_.open(host_.dataFile())) {
                if (save_.wornOn(Shelf::kSky) == 0) {
                    save_.wear(Shelf::kSky, 1);
                    store();
                }
                toast("Game data installed");
                applySky();
            } else {
                toast("The game data could not be opened");
            }
        }
        bytesPerSecond_ = 0.0f;
        speedTime_ = 0.0f;
        speedBytes_ = status.done;
        lastDownload_ = status.state;
    }
    if (status.state == State::kRunning && speedTime_ >= 0.5f) {
        const float now = static_cast<float>(status.done - speedBytes_) / speedTime_;
        bytesPerSecond_ = bytesPerSecond_ > 0.0f ? bytesPerSecond_ * 0.6f + now * 0.4f : now;
        speedTime_ = 0.0f;
        speedBytes_ = status.done;
    }
}

void Game::handleBack() {
    if (!backPressed_) {
        return;
    }
    backPressed_ = false;
    if (popup_ != Popup::kNone) {
        // Settings inside a match go back to the pause menu.
        popup_ = screen_ == Screen::kMatch && popup_ == Popup::kSettings ? Popup::kPause : Popup::kNone;
    } else if (screen_ == Screen::kMatch) {
        openPopup(Popup::kPause);
    } else if (screen_ == Screen::kTitle) {
        openPopup(Popup::kQuit);
    } else if (screen_ == Screen::kLobby) {
        if (wardrobe_ != Wardrobe::kClosed) {
            openWardrobe(Wardrobe::kClosed);
        } else if (matchmaking_.searching()) {
            matchmaking_.cancel();
        } else {
            go(Screen::kTitle);
        }
    }
}

void Game::step(float stepSeconds) {
    seconds_ += stepSeconds;
    speedTime_ += stepSeconds;
    toastLeft_ = std::max(0.0f, toastLeft_ - stepSeconds);

    if (nextScreen_ != screen_) {
        fade_ = std::min(1.0f, fade_ + stepSeconds / kFadeSeconds);
        if (fade_ >= 1.0f) {
            screen_ = nextScreen_;
            if (screen_ == Screen::kMatchLoading) {
                matchLoad_ = 0.0f;
            } else if (screen_ == Screen::kTitle && !save_.dataOffered && !pack_.isOpen()) {
                save_.dataOffered = true;
                store();
                openPopup(Popup::kGameData);
            } else if (screen_ == Screen::kMatch) {
                match_.start(host_.randomSeed());
            }
        }
    } else {
        fade_ = std::max(0.0f, fade_ - stepSeconds / kFadeSeconds);
    }

    handleBack();
    if (screen_ == Screen::kLoading) {
        stepLoading(stepSeconds);
    } else {
        stepDownload();
    }
    if (matchmaking_.update(stepSeconds)) {
        go(Screen::kMatchLoading);
    }
    if (screen_ == Screen::kMatchLoading) {
        stepMatchLoading(stepSeconds);
    }
    const float open = wardrobe_ != Wardrobe::kClosed ? 1.0f : 0.0f;
    panelOpen_ += (open - panelOpen_) * std::min(1.0f, stepSeconds * 11.0f);
}

void Game::drawWorld(float aspect) {
    const std::size_t sky = skyInUse();
    if (screen_ == Screen::kLobby) {
        gpu_->lobby.draw(gpu_->scene, gpu_->hero, gpu_->pet, aspect, seconds_, panelOpen_ * -0.34f,
                         heroTurn_, sky, gpu_->sky);
    } else if (screen_ == Screen::kMatch) {
        match_.draw(gpu_->scene, gpu_->match, gpu_->hero, aspect, seconds_, sky, gpu_->sky);
    } else {
        const float closeUp = screen_ == Screen::kMatchLoading ? 0.9f + matchLoad_ * 0.1f : 0.0f;
        gpu_->title.draw(gpu_->scene, gpu_->hero, aspect, seconds_, closeUp, sky, gpu_->sky);
    }
}

void Game::frame(float stepSeconds, const ScreenSize& screen,
                 const std::vector<PointerEvent>& events, GLuint framebuffer) {
    if (!gpu_ || screen.width <= 0 || screen.height <= 0) {
        return;
    }
    step(stepSeconds);

    fpsTime_ += stepSeconds;
    ++fpsFrames_;
    if (fpsTime_ >= 0.5f) {
        fpsShown_ = static_cast<int>(static_cast<float>(fpsFrames_) / fpsTime_ + 0.5f);
        fpsTime_ = 0.0f;
        fpsFrames_ = 0;
    }

    Ui& ui = *ui_;
    ui.begin(screen, events, stepSeconds);
    bool still = nextScreen_ == screen_ && fade_ < 0.5f;
    if (screen_ == Screen::kMatch) {
        constexpr float kLookSpeeds[] = {0.65f, 1.0f, 1.5f};
        match_.update(ui, events, ui.unitsPerPixel(), still && popup_ == Popup::kNone,
                      kLookSpeeds[save_.lookSpeed], stepSeconds);
        if (match_.wantsPause()) {
            openPopup(Popup::kPause);
        } else if (match_.wantsMap()) {
            openPopup(Popup::kMap);
        }
        // The touch that opened a menu must not press something in it.
        still = still && !match_.wantsPause() && !match_.wantsMap();
    }

    constexpr float kScales[] = {0.60f, 0.80f, 1.0f};
    constexpr int kSamples[] = {0, 2, 4};
    gpu_->target.begin(screen.width, screen.height, kScales[save_.quality],
                       kSamples[save_.quality]);
    drawWorld(static_cast<float>(screen.width) / static_cast<float>(screen.height));
    gpu_->target.end(framebuffer);

    const auto cover = [&ui](Color color) {
        ui.draw().panel({-10.0f, -10.0f, ui.width() + 20.0f, ui.height() + 20.0f}, {color, color});
    };
    ui.setEnabled(still && popup_ == Popup::kNone);
    if (save_.effects && screen_ != Screen::kMatchLoading && screen_ != Screen::kMatch) {
        drawPetals(ui);
    }
    switch (screen_) {
        case Screen::kLoading: drawLoading(ui, "Loading...", loadShown_); break;
        case Screen::kTitle: drawTitle(ui); break;
        case Screen::kLobby: drawLobby(ui); break;
        case Screen::kMatchLoading: drawLoading(ui, "Building the island...", matchLoad_); break;
        case Screen::kMatch: match_.drawControls(ui, gpu_->match.world.mapPicture()); break;
    }
    ui.setEnabled(still);
    if (popup_ != Popup::kNone) {
        cover(Color{4, 7, 20, 140});
        drawPopup(ui);
    }
    drawToast(ui);
    if (save_.showFps) {
        ui.label(std::to_string(fpsShown_) + " FPS", ui.width() * 0.5f, 20.0f, 22.0f,
                 colors::kGreen, Align::kCenter);
    }
    if (fade_ > 0.0f) {
        cover(Color{4, 7, 20, 255}.withAlpha(fade_));
    }
    ui.end();
    if (screen_ == Screen::kLobby && popup_ == Popup::kNone) {
        heroTurn_ += ui.freeDrag() * 0.009f;
    }
}

}  // namespace totoyo
