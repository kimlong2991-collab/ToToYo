#include "game/game.h"

#include <algorithm>
#include <cmath>
#include <cstring>

#include "core/log.h"

namespace totoyo {
namespace {

constexpr float kFadeSeconds = 0.22f;
constexpr float kLeastLoadSeconds = 2.4f;
constexpr float kMatchLoadSeconds = 2.6f;

}  // namespace

Game::Game(Host& host) : host_(host), save_(readSave(host.saveFile())) {
    if (save_.playerNumber == 0) {
        save_.playerNumber = 1000 + static_cast<int>(host_.randomSeed() % 9000);
        store();
    }
    if (!font_.parse(host_.loadAsset("ui.font"))) {
        LOG_ERROR("assets/ui.font is missing or damaged");
    }
    if (!mixer_.load(host_.loadAsset("sounds.bin"))) {
        LOG_ERROR("assets/sounds.bin is missing or damaged");
    }
}

int Game::fpsLimit() const {
    const int fastest = std::max(30, host_.fastestScreen());
    return save_.fps == 0 ? fastest : std::min(save_.fps, fastest);
}

bool Game::createGpu() {
    gpu_ = std::make_unique<Gpu>();
    worldBuilt_ = false;
    if (!gpu_->ui.create(font_) || !gpu_->scene.create(host_.loadAsset("textures.bin"), save_.quality == 0) || !gpu_->target.create()) {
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
        gpu_->match.build(modelOf(Body::kWoman), modelOf(Body::kAngkor));
        gpu_->match.pictures.build(gpu_->scene, gpu_->match.battle.gear, gpu_->match.vehicles);
        while (!gpu_->match.pictures.buildSome(gpu_->scene, modelOf(Body::kWoman), modelOf(Body::kAngkor))) {
        }
        refreshPictures();
        newCards_ = true;
        gpu_->match.waiting.buildSome(waitingWorld_, WorldMap::kCells * WorldMap::kCells);
        worldBuilt_ = gpu_->match.world.buildSome(world_, WorldMap::kCells * WorldMap::kCells);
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
    gpu_->match.waiting.destroy();
    gpu_->match.pictures.destroy();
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

void Game::openPopup(Popup popup) {
    if (popup == Popup::kSettings && popup_ != Popup::kControls) {
        settingsBack_ = popup_;
    } else if (popup == Popup::kBag && popup_ != Popup::kBag) {
        bagPage_ = BagPage::kBackpack;
        bagTab_ = BagTab::kAll;
        bagChosen_ = {BagTile::Kind::kPack, Loot::kBackpack, save_.wornOn(Shelf::kPack), 1, true};
    }
    if (popup == Popup::kArmory) {
        armoryBack_ = popup_;
    }
    popup_ = popup;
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
    if (wardrobe_ == Wardrobe::kSkies) {
        sky = item_;
    }
    return kSkies[sky].needsGameData && !pack_.isOpen() ? 0 : sky;
}

std::shared_ptr<const character::GltfCharacter> Game::modelOf(Body body) {
    const auto who = static_cast<std::size_t>(body);
    if (gpu_->modelTried[who]) {
        return gpu_->models[who];
    }
    gpu_->modelTried[who] = true;
    const std::string id = body == Body::kWoman ? "female" : body == Body::kAngkor ? kOutfits[kWarriorClothes].model : "male";
    const std::vector<uint8_t> file = host_.loadAsset(("characters/" + id + ".glb").c_str());
    if (file.empty()) {
        return nullptr;
    }
    auto model = std::make_shared<character::GltfCharacter>();
    std::string error;
    if (!model->load(file, gpu_->scene, save_.quality == 0, &error)) {
        LOG_ERROR("characters/%s.glb: %s", id.c_str(), error.c_str());
        // Seen on the screen, so that a player can report it.
        toast(id + ".glb: " + error);
        return nullptr;
    }
    gpu_->models[who] = std::move(model);
    return gpu_->models[who];
}

Game::Body Game::bodyOf(const SaveData& look) {
    return look.woman ? Body::kWoman : kOutfits[look.wornOn(Shelf::kOutfit)].model != nullptr ? Body::kAngkor : Body::kMan;
}

void Game::applyLook() {
    if (!gpu_) {
        return;
    }
    const SaveData look = trying();
    view_.flash = 1.0f;
    gpu_->hero.build(look.woman, kOutfits[look.woman ? kFemaleClothes : look.wornOn(Shelf::kOutfit)], kBlades[look.wornOn(Shelf::kBlade)], 2, &kHairs[look.wornOn(Shelf::kHair)]);
    gpu_->hero.useModel(modelOf(bodyOf(look)));
    gpu_->pet.build(look.wornOn(Shelf::kPet));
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
    // One piece of work per frame, so the bar keeps moving. Steps 5 and 6 repeat until they are done.
    bool done = true;
    switch (loadStep_) {
        case 0: gpu_->lobby.build(); break;
        case 1: pack_.open(host_.dataFile()); break;
        case 2: applySky(); break;
        case 3:
            if (!world_.ready()) {
                world_.generate();
                waitingWorld_.generate(WorldMap::Kind::kWaiting);
            }
            break;
        case 4:
            gpu_->match.build(modelOf(Body::kWoman), modelOf(Body::kAngkor));
            gpu_->match.pictures.build(gpu_->scene, gpu_->match.battle.gear, gpu_->match.vehicles);
            refreshPictures();
            break;
        case 5: done = gpu_->match.pictures.buildSome(gpu_->scene, modelOf(Body::kWoman), modelOf(Body::kAngkor)); break;
        case 6:
            // Loading ends when both islands are there.
            if (gpu_->match.waiting.progress() < 1.0f) {
                gpu_->match.waiting.buildSome(waitingWorld_, 24);
            } else {
                worldBuilt_ = worldBuilt_ || gpu_->match.world.buildSome(world_, 4);
            }
            done = worldBuilt_;
            break;
        default: done = false; break;
    }
    loadStep_ += done ? 1 : 0;
    // The first steps are a third of the work, the island is the rest.
    const float ready = worldBuilt_ ? 1.0f
                                    : 0.05f * static_cast<float>(loadStep_) + 0.65f * gpu_->match.world.progress();
    loadShown_ = std::min(ready, loadShown_ + stepSeconds / kLeastLoadSeconds);
    if (loadShown_ >= 1.0f && nextScreen_ == Screen::kLoading) {
        go(Screen::kTitle);
    }
}

void Game::stepMatchLoading(float stepSeconds) {
    // The island is ready since the first loading. This is the flight over it.
    matchLoad_ = std::min(1.0f, matchLoad_ + stepSeconds / kMatchLoadSeconds);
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
    if (popup_ == Popup::kLucky && !wins_.empty()) {
        wins_.clear();
        refreshPictures();
    } else if (popup_ != Popup::kNone) {
        // Settings go back to the menu that opened them.
        if (popup_ == Popup::kOut) {
            go(Screen::kLobby);
        }
        popup_ = popup_ == Popup::kSettings   ? settingsBack_
                 : popup_ == Popup::kArmory   ? armoryBack_
                 : popup_ == Popup::kControls ? Popup::kSettings
                                              : Popup::kNone;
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
    stepSeconds_ = stepSeconds;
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
                popup_ = Popup::kNone;
                reward_ = -1;
                match_.start(host_.randomSeed(), save_.teamSize, static_cast<BotLevel>(save_.bots));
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
        mixer_.play(Sound::kMatchFound);
        go(Screen::kMatchLoading);
    }
    if (screen_ == Screen::kMatchLoading) {
        stepMatchLoading(stepSeconds);
    }
    const float open = wardrobe_ != Wardrobe::kClosed ? 1.0f : 0.0f;
    panelOpen_ += (open - panelOpen_) * std::min(1.0f, stepSeconds * 11.0f);
}

void Game::reward() {
    if (reward_ >= 0) {
        return;
    }
    // Everybody gets something. Knockouts and a good place count most.
    const int place = std::max(0, match_.teamsAtStart() - match_.rank());
    reward_ = 20 + match_.kills() * 25 + place * 4 + (match_.won() ? 200 : 0);
    save_.coins = std::min(save_.coins + reward_, 9999999);
    save_.wins += match_.won() ? 1 : 0;
    store();
}

void Game::stepSounds() {
    constexpr float kVolumes[] = {0.0f, 0.45f, 1.0f};
    mixer_.setVolume(kVolumes[save_.sound]);
    const bool playing = screen_ == Screen::kMatch && popup_ != Popup::kPause && popup_ != Popup::kSettings;
    if (screen_ == Screen::kMatch) {
        for (const SoundCue& cue : match_.cues()) {
            float volume = cue.volume;
            float side = 0.0f;
            if (cue.placed) {
                float near = 1.0f;
                match_.hear(cue.place, &near, &side);
                volume *= near;
            }
            // The same step or shot never sounds exactly the same twice.
            variety_ = (variety_ * 5 + 3) % 16;
            mixer_.play(cue.sound, volume, side, 0.95f + 0.1f * static_cast<float>(variety_) / 15.0f);
        }
    }
    mixer_.repeat(Sound::kWind, playing ? match_.windVolume() : 0.0f);
    mixer_.repeat(Sound::kPlane, playing ? match_.planeVolume() : 0.0f);
    mixer_.repeat(Sound::kEngine, playing ? match_.engineVolume() : 0.0f, match_.enginePitch());
    // Music until the match begins.
    const bool home = screen_ == Screen::kTitle || screen_ == Screen::kLobby;
    mixer_.repeat(Sound::kMusic, save_.music && home ? 0.62f : 0.0f);
    const bool outside = screen_ != Screen::kLoading && (screen_ != Screen::kMatch || playing);
    mixer_.repeat(Sound::kBreeze, outside ? 1.0f : 0.0f);
}

void Game::drawWorld(float aspect) {
    const std::size_t sky = skyInUse();
    if (screen_ == Screen::kLobby) {
        const SaveData look = trying();
        const Skins skins = look.skinsNow();
        // Every page has its own place for the camera.
        LobbyScene::View goal;
        goal.shift = wardrobe_ == Wardrobe::kClosed ? 0.0f : -0.36f;
        switch (wardrobe_) {
            case Wardrobe::kClosed:
            case Wardrobe::kDrops:
            case Wardrobe::kSkies: break;
            case Wardrobe::kOutfits: goal.far = 4.2f; goal.high = 0.98f; break;
            case Wardrobe::kHair: goal.far = 1.75f; goal.high = 1.42f; goal.turn = 0.5f; break;
            case Wardrobe::kGuns: goal.far = 2.7f; goal.high = 1.20f; goal.turn = -0.35f; break;
            case Wardrobe::kBlades: goal.far = 3.5f; goal.high = 0.85f; goal.turn = 0.45f; break;
            case Wardrobe::kRides: goal.far = 4.4f; goal.high = 0.92f; goal.shift = 0.10f; break;
            case Wardrobe::kPacks: goal.far = 2.7f; goal.high = 1.20f; goal.turn = 2.65f; break;
            case Wardrobe::kPets: goal.far = 2.9f; goal.high = 0.50f; goal.shift = -0.88f; break;
        }
        const float soft = 1.0f - std::exp(-stepSeconds_ * 6.0f);
        const auto follow = [soft](float* value, float to) { *value += (to - *value) * soft; };
        follow(&view_.shift, goal.shift);
        follow(&view_.far, goal.far);
        follow(&view_.high, goal.high);
        const bool pets = wardrobe_ == Wardrobe::kPets;
        const bool rides = wardrobe_ == Wardrobe::kRides;
        follow(&view_.turn, goal.turn + 1.4f * view_.flash * view_.flash * view_.stage + (pets || rides ? 0.0f : heroTurn_));
        view_.petTurn = pets ? heroTurn_ : 0.0f;
        view_.rideTurn = rides ? heroTurn_ : 0.0f;
        // The skins screen is a dark place where only the hero shines.
        const bool stage = wardrobe_ != Wardrobe::kClosed && wardrobe_ != Wardrobe::kSkies && wardrobe_ != Wardrobe::kDrops;
        follow(&view_.stage, stage ? 1.0f : 0.0f);
        view_.stage = !stage && view_.stage < 0.02f ? 0.0f : view_.stage;
        view_.flash *= std::exp(-stepSeconds_ * 1.6f);
        view_.showPack = wardrobe_ == Wardrobe::kPacks;
        view_.showPet = !stage || pets;
        view_.showRide = !stage || rides;
        slashTime_ = wardrobe_ == Wardrobe::kBlades ? std::fmod(slashTime_ + stepSeconds_, 3.6f) : 0.0f;
        view_.slash = std::clamp((slashTime_ - 1.2f) / 1.3f, 0.0f, 1.0f);
        view_.sky = sky;
        view_.skyTexture = gpu_->sky;
        view_.gear = &gpu_->match.battle.gear;
        view_.vehicles = &gpu_->match.vehicles;
        view_.skins = &skins;
        view_.pack = look.wornOn(Shelf::kPack);
        view_.gun = wardrobe_ == Wardrobe::kGuns ? static_cast<int>(item_) : 0;
        view_.ride = rides ? static_cast<int>(item_) : 0;
        gpu_->lobby.draw(gpu_->scene, gpu_->hero, gpu_->pet, aspect, seconds_, view_);
    } else if (screen_ == Screen::kMatch) {
        match_.draw(gpu_->scene, gpu_->match, gpu_->hero, aspect, seconds_, sky, gpu_->sky);
    } else {
        const float closeUp = screen_ == Screen::kMatchLoading ? 0.5f + matchLoad_ * 0.5f : 0.0f;
        gpu_->title.draw(gpu_->scene, gpu_->hero, gpu_->match.world, aspect, seconds_, closeUp, sky, gpu_->sky);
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
        match_.setSkins(save_.skinsNow());
        match_.setPackDesign(save_.wornOn(Shelf::kPack));
        match_.setDropStyle(save_.wornOn(Shelf::kDrop));
        match_.setControls(save_.controls);
        match_.setReloadStyle(save_.reloadStyle);
        match_.update(ui, events, ui.unitsPerPixel(), still && popup_ == Popup::kNone,
                      kLookSpeeds[save_.lookSpeed], stepSeconds);
        if (match_.wantsPause()) {
            openPopup(Popup::kPause);
        } else if (match_.wantsMap()) {
            openPopup(Popup::kMap);
        }
        if (match_.wantsBag()) {
            openPopup(Popup::kBag);
        } else if (match_.finished() && match_.sinceFinished() > (match_.won() ? 2.6f : 1.8f) &&
                   popup_ == Popup::kNone && nextScreen_ == screen_) {
            reward();
            openPopup(Popup::kOut);
        }
        // The touch that opened a menu must not press something in it.
        still = still && !match_.wantsPause() && !match_.wantsMap() && !match_.wantsBag();
    }

    if (newCards_ && wardrobe_ != Wardrobe::kClosed && gpu_->match.pictures.ready()) {
        newCards_ = false;
        SkinKind kind{};
        if (ornaments_) {
            gpu_->match.pictures.showCharms(gpu_->scene, gpu_->match.battle.gear);
        } else if (pageKind(&kind)) {
            gpu_->match.pictures.showFinishes(gpu_->scene, gpu_->match.battle.gear, gpu_->match.vehicles, gpu_->hero, kind, item_);
        }
    }

    constexpr float kScales[] = {0.60f, 0.80f, 1.0f};
    constexpr int kSamples[] = {0, 2, 4};
    const bool automatic = save_.quality > 2;
    if (automatic && screen_ != Screen::kLoading && screen_ != Screen::kMatchLoading) {
        governor_.update(stepSeconds, 1.0f / static_cast<float>(fpsLimit()));
    }
    const int quality = automatic ? governor_.level() : save_.quality;
    gpu_->target.begin(screen.width, screen.height, automatic ? governor_.scale() : kScales[quality], kSamples[quality]);
    gpu_->scene.setQuality(quality);
    drawWorld(static_cast<float>(screen.width) / static_cast<float>(screen.height));
    gpu_->target.end(framebuffer, quality > 0);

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
        case Screen::kMatchLoading: drawLoading(ui, "Flying to the island...", matchLoad_); break;
        case Screen::kMatch: match_.drawControls(ui, gpu_->scene, gpu_->match); break;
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
    if (ui.clicks() > 0) {
        mixer_.play(Sound::kClick);
    }
    ui.end();
    stepSounds();
    if (screen_ == Screen::kLobby && popup_ == Popup::kNone) {
        heroTurn_ += ui.freeDrag() * 0.009f;
    }
}

}  // namespace totoyo
