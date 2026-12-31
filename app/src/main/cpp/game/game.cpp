#include "game/game.h"

#include <algorithm>
#include <chrono>
#include <cmath>
#include <cstdio>
#include <fstream>
#include <sstream>
#include <cstring>

#include "core/log.h"
#include "scenes/dances.h"

namespace totoyo {
namespace {

constexpr float kFadeSeconds = 0.22f;
constexpr float kLeastLoadSeconds = 1.6f;
constexpr float kMatchLoadSeconds = 2.6f;
constexpr int kLoadSteps = 9;

}  // namespace

Game::Game(Host& host) : host_(host), online_(host), savePath_(host.saveFile()) {
    match_.setTalk(&talk_);
    const std::vector<uint8_t> needed = host_.loadAsset("needed.txt");
    std::istringstream names(std::string(needed.begin(), needed.end()));
    for (std::string name; names >> name;) {
        needed_.push_back(name);
    }
    // The download first: the save may hold things from it.
    readGuard();
    for (const char* map : {"maps/forest.txt"}) {
        content_.addOwnMap(host_.loadAsset(map));
    }
    if (contentOff_) {
        content_.useOnly(needed_);
    }
    if (content_.open(host_.contentFolder()) && !contentOff_) {
        guard("content");
    }
    checkNeeded();
    content_.apply();
    rememberPrices();
    if (!dataMissing_) {
        readSeen();
    }
    save_ = readSave(savePath_);
    if (mapOff_) {
        save_.map = MapPlan::lighthouse().id;
    }
    if (save_.playerNumber == 0) {
        save_.playerNumber = 1000 + static_cast<int>(host_.randomSeed() % 9000);
        store();
    }
    if (!font_.parse(asset("ui.font"))) {
        LOG_ERROR("assets/ui.font is missing or damaged");
    }
    if (!dataMissing_ && !mixer_.load(asset("sounds.bin"))) {
        LOG_ERROR("sounds.bin is missing or damaged");
    }
}

void Game::checkNeeded() {
    dataMissing_ = std::any_of(needed_.begin(), needed_.end(), [this](const std::string& name) { return !content_.has(name) && host_.loadAsset(name.c_str()).empty(); });
    if (dataMissing_) {
        guard(nullptr);  // closing the app while it waits for the download is no mistake of an update
    }
}

int Game::fpsLimit() const {
    const int fastest = std::max(30, host_.fastestScreen());
    const int chosen = save_.fps == 0 ? fastest : std::min(save_.fps, fastest);
    // Automatic graphics may choose an even pace in a match, see QualityGovernor.
    return save_.quality > 2 && screen_ == Screen::kMatch ? governor_.pace(chosen) : chosen;
}

std::vector<uint8_t> Game::asset(const std::string& name) const {
    std::vector<uint8_t> file = content_.load(name);
    return file.empty() ? host_.loadAsset(name.c_str()) : file;
}

// ---------------------------------------------------------------- A bad download must never lock the app

void Game::guard(const char* stage) {
    const std::string path = host_.saveFile() + ".trying";
    if (stage == nullptr) {
        std::remove(path.c_str());
        tries_ = 0;
        return;
    }
    std::ofstream(path, std::ios::trunc) << content_.revision() << ' ' << stage << ' ' << tries_ + 1 << '\n';
}

void Game::readGuard() {
    const std::string path = host_.saveFile() + ".trying";
    std::ifstream file(path);
    int revision = 0;
    std::string stage;
    if (!(file >> revision >> stage >> tries_)) {
        tries_ = 0;
        return;
    }
    file.close();
    // The app ended while this was tried. Once can be a player who closed it. Twice is a problem.
    if (tries_ < 2) {
        return;
    }
    Content content;
    content.open(host_.contentFolder());
    if (content.isOpen() && content.revision() == revision) {
        LOG_ERROR("Download %d stopped the app twice (%s) and is left out", revision, stage.c_str());
        contentOff_ = stage == "content";
        mapOff_ = !contentOff_;
    }
    tries_ = 0;
}

const MapPlan& Game::chosenMap() const {
    // In a match with others everybody plays where the match is.
    const std::string& id = net_.on() ? net_.map() : save_.map;
    if (!net_.on() && id == kAnyMap) {
        return content_.maps()[anyMap_ % content_.maps().size()];
    }
    for (const MapPlan& map : content_.maps()) {
        if (map.id == id) {
            return map;
        }
    }
    return content_.maps().front();
}

// Another map every few minutes. All phones choose the same one, so that players still find each other.
void Game::rollMap() {
    const auto turn = std::chrono::duration_cast<std::chrono::minutes>(std::chrono::system_clock::now().time_since_epoch()).count() / 4;
    uint32_t dice = static_cast<uint32_t>(turn) * 2654435761u;
    dice ^= dice >> 15;
    anyMap_ = dice % static_cast<uint32_t>(content_.maps().size());
}

void Game::showBackdrop() {
    const auto load = [this](const std::string& name) { return asset(name); };
    if (screen_ == Screen::kMatchLoading) {
        gpu_->backdrop.setFocus(0.5f, 0.5f);
        gpu_->backdrop.show({"maps/" + chosenMap().id + ".png", "pictures/loading.png"}, load);
    } else {
        // A picture of the download is described by the download, never by the text inside the app.
        const std::string about = "pictures/loading.txt";
        const std::vector<uint8_t> file = content_.has("pictures/loading.png") ? content_.load(about) : asset(about);
        std::istringstream lines(std::string(file.begin(), file.end()));
        float x = 0.5f;
        float y = 0.5f;
        ownLogo_ = true;
        for (std::string line; std::getline(lines, line);) {
            float value = 0.0f;
            if (std::sscanf(line.c_str(), "logo=%f", &value) == 1) {
                ownLogo_ = value < 0.5f;
            } else if (std::sscanf(line.c_str(), "focus_x=%f", &value) == 1 && value >= 0.0f && value <= 1.0f) {
                x = value;
            } else if (std::sscanf(line.c_str(), "focus_y=%f", &value) == 1 && value >= 0.0f && value <= 1.0f) {
                y = value;
            }
        }
        gpu_->backdrop.setFocus(x, y);
        gpu_->backdrop.show({"pictures/loading.png"}, load);
    }
}

bool Game::createGpu() {
    gpu_ = std::make_unique<Gpu>();
    worldBuilt_ = false;
    if (!gpu_->ui.create(font_)) {
        LOG_ERROR("Could not prepare drawing");
        gpu_.reset();
        ui_.reset();
        return false;
    }
    ui_ = std::make_unique<Ui>(gpu_->ui, font_);
    // This picture is on the screen after a moment. Everything else is made behind it.
    showBackdrop();
    loadStep_ = 0;
    matchStep_ = 0;
    if (screen_ != Screen::kLoading) {
        // The context was replaced in the middle of the game: load everything again at once.
        for (int step = 0; step < kLoadSteps; ++step) {
            while (cannotLoad_.empty() && !loadStep(step)) {
            }
        }
        if (screen_ == Screen::kMatch) {
            gpu_->match.waiting.buildSome(waitingWorld_, 100000);
            worldBuilt_ = gpu_->match.world.buildSome(world_, 100000);
            loadLandmarks();
        }
        newCards_ = true;
    }
    return cannotLoad_.empty();
}

void Game::releaseGpu() {
    if (!gpu_) {
        return;
    }
    gunFile_ = {};
    dropPoster();
    if (gpu_->sky != 0) {
        glDeleteTextures(1, &gpu_->sky);
    }
    if (gpu_->plate != 0) {
        glDeleteTextures(1, &gpu_->plate);
    }
    gpu_->ui.destroy();
    gpu_->scene.destroy();
    gpu_->target.destroy();
    gpu_->lens.destroy();
    gpu_->around.destroy();
    gpu_->match.world.destroy();
    gpu_->match.waiting.destroy();
    gpu_->match.pictures.destroy();
    gpu_->backdrop.destroy();
    gpu_->badges.destroy();
    gpu_->icons.destroy();
    for (auto& slide : gpu_->slides) {
        slide.second.destroy();
    }
    for (auto& card : gpu_->mapCards) {
        card.second.destroy();
    }
    ui_.reset();
    gpu_.reset();
}

void Game::store() {
    if (!writeSave(savePath_, save_)) {
        LOG_ERROR("Could not write the save file");
    }
}

void Game::toast(std::string text) {
    toast_ = std::move(text);
    toastLeft_ = 2.2f;
}

void Game::openPopup(Popup popup) {
    if (popup == Popup::kSettings && popup_ != Popup::kControls && popup_ != Popup::kSense) {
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

namespace {
GLuint pictureOf(const character::GltfPicture& picture, bool around) {
    GLuint id = 0;
    glGenTextures(1, &id);
    glBindTexture(GL_TEXTURE_2D, id);
    glPixelStorei(GL_UNPACK_ALIGNMENT, 1);
    glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA8, picture.width, picture.height, 0, GL_RGBA, GL_UNSIGNED_BYTE, picture.rgba.data());
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, around ? GL_REPEAT : GL_CLAMP_TO_EDGE);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
    return id;
}
}  // namespace

std::size_t Game::skyInUse() const {
    std::size_t sky = save_.wornOn(Shelf::kSky);
    if (wardrobe_ == Wardrobe::kSkies) {
        sky = item_;
    }
    return kSkies[sky].needsGameData && !content_.has(kSkies[sky].file) ? 0 : sky;
}

std::shared_ptr<const character::GltfCharacter> Game::modelOf(const Item& clothes) {
    // Without a name: characters/male.glb takes the place of the built-in man, if there is one.
    const std::string id = clothes.model != nullptr ? clothes.model : "male";
    const auto known = gpu_->models.find(id);
    if (known != gpu_->models.end()) {
        return known->second;
    }
    auto& place = gpu_->models[id];
    const std::vector<uint8_t> file = asset("characters/" + id + ".glb");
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
    place = std::move(model);
    return place;
}

std::shared_ptr<const character::GltfCharacter> Game::loadModel(const char* name, float lift) {
    auto model = std::make_shared<character::GltfCharacter>();
    std::string error;
    model->setLift(lift);
    if (!model->load(asset(name), gpu_->scene, save_.quality == 0, &error)) {
        LOG_ERROR("%s: %s", name, error.c_str());
        return nullptr;
    }
    return model;
}

void Game::stepGunFiles() {
    if (!gpu_ || !gpu_->sceneReady || !gpu_->match.pictures.ready()) {
        return;
    }
    GearModels& gear = gpu_->match.battle.gear;
    GearModels::tick(seconds_);
    if (gunFile_.valid()) {
        if (gunFile_.wait_for(std::chrono::seconds(0)) != std::future_status::ready) {
            return;
        }
        const std::unique_ptr<GunFile> file = gunFile_.get();
        const auto model = std::make_shared<character::GltfCharacter>();
        model->setLift(0.25f);
        const bool good = file->error.empty() && model->load(std::move(file->model), gpu_->scene, save_.quality == 0, &file->error);
        if (!good) {
            LOG_ERROR("models/%s.glb: %s", file->name.c_str(), file->error.c_str());
        }
        gear.useFile(file->name, good ? model : nullptr, good && file->fire.width > 0 ? pictureOf(file->fire, false) : 0);
        if (good) {
            gpu_->match.pictures.arrived(gpu_->scene, gear, gpu_->match.vehicles, save_, file->name);
            newCards_ = newCards_ || wardrobe_ == Wardrobe::kGuns;
        }
        return;
    }
    gear.forgetFiles(save_.quality == 0 ? 3 : 8, save_.quality == 0 ? 3.0f : 12.0f);
    const std::string name = GearModels::wanted();
    if (name.empty()) {
        return;
    }
    gunFile_ = std::async(std::launch::async, [name, glb = asset("models/" + name + ".glb"), fire = asset("models/" + name + "-fire.png")] {
        auto file = std::make_unique<GunFile>();
        file->name = name;
        if (glb.empty()) {
            file->error = "is not there";
        } else if (!character::loadGlb(glb, &file->model, &file->error) && file->error.empty()) {
            file->error = "cannot be read";
        }
        if (!fire.empty()) {
            character::decodePng(fire.data(), fire.size(), &file->fire);
        }
        return file;
    });
}

void Game::forgetModels() {
    // Only the ones that somebody wears stay in memory.
    for (auto it = gpu_->models.begin(); it != gpu_->models.end();) {
        it = it->second != nullptr && it->second.use_count() == 1 ? gpu_->models.erase(it) : std::next(it);
    }
}

void Game::applyLook() {
    if (!gpu_) {
        return;
    }
    const SaveData look = trying();
    view_.flash = 1.0f;
    const Item& clothes = kOutfits[look.wornOn(Shelf::kOutfit)];
    gpu_->hero.build(clothes, kBlades[look.wornOn(Shelf::kBlade)], 2, &kHairs[look.wornOn(Shelf::kHair)]);
    gpu_->hero.useModel(modelOf(clothes));
    forgetModels();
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
    // The rendered background for this sky, if the download has one. Skies of an event can come without.
    if (gpu_->plate != 0) {
        glDeleteTextures(1, &gpu_->plate);
        gpu_->plate = 0;
    }
    if (const std::vector<uint8_t> file = asset(std::string("lobby/") + item.id + ".png"); !file.empty()) {
        character::GltfPicture picture;
        if (character::decodePng(file.data(), file.size(), &picture)) {
            gpu_->plate = pictureOf(picture, false);
        }
    }
    if (!item.needsGameData) {
        return;
    }
    const std::vector<uint8_t> file = content_.load(item.file);
    character::GltfPicture picture;
    if (!character::decodePng(file.data(), file.size(), &picture)) {
        LOG_ERROR("Sky %s is damaged", item.id);
        return;
    }
    gpu_->sky = pictureOf(picture, true);
}

bool Game::loadStep(int step) {
    const auto models = [this](const Item& clothes) { return modelOf(clothes); };
    switch (step) {
        case 0:
            gpu_->scene.setFinishLoader([this](const std::string& name) { return content_.load(name); });
            if (!gpu_->scene.create(asset("textures.bin"), save_.quality == 0) || !gpu_->target.create() || !gpu_->lens.create() || !gpu_->around.create()) {
                LOG_ERROR("Could not prepare drawing");
                cannotLoad_ = "This phone cannot draw the game.";
                return true;
            }
            gpu_->sceneReady = true;
            gpu_->icons.show({"pictures/home.png"}, [this](const std::string& name) { return asset(name); });
            gpu_->ui.setArt(gpu_->icons.texture());
            return true;
        case 1:
            gpu_->head = loadModel("characters/male_head.glb", 0.0f);
            Hero::useHead(gpu_->head);
            gpu_->turtle = loadModel("models/turtle.glb", 0.25f);
            return true;
        case 2:
            gpu_->shipModel = loadModel("models/ship.glb", 0.5f);
            return true;
        case 3: applyLook(); return true;
        case 4:
            gpu_->lobby.build();
            gpu_->lobby.ship().useModel(gpu_->shipModel);
            return true;
        case 5:
            applySky();
            gpu_->badges.show({"pictures/ranks.png"}, [this](const std::string& name) { return asset(name); });
            return true;
        case 6:
            gpu_->match.build(models);
            gpu_->match.ship.useModel(gpu_->shipModel);
            gpu_->match.vehicles.useTurtle(gpu_->turtle);
            return true;
        case 7:
            gpu_->match.pictures.setSmall(save_.quality == 0);
            gpu_->match.pictures.build(gpu_->scene, gpu_->match.battle.gear, gpu_->match.vehicles);
            refreshPictures();
            return true;
        default: {
            const bool done = gpu_->match.pictures.buildSome(gpu_->scene, models);
            if (done) {
                forgetModels();
            }
            return done;
        }
    }
}

// The first start, or the first one of a version that needs more: gets the data of the game.
void Game::stepFirstDownload(float stepSeconds) {
    using State = DownloadStatus::State;
    const DownloadStatus status = host_.downloadStatus();
    dataTime_ += stepSeconds;
    const bool known = status.total > 0;
    dataWaited_ = known || status.state != State::kIdle ? 0.0f : dataWaited_ + stepSeconds;
    if (contentWaits_) {
        useNewContent();
        return;
    }
    switch (status.state) {
        case State::kIdle:
        case State::kPaused:
            if (known && (dataAllowed_ || !host_.connectionCostsMoney())) {
                if (dataTime_ > 1.5f) {
                    dataTime_ = 0.0f;
                    host_.startDownload();
                }
            } else if (!known && dataTime_ > 6.0f) {
                dataTime_ = 0.0f;
                host_.lookForUpdate();
            }
            break;
        case State::kFailed:
        case State::kReady:  // it is ready, but something is missing: ask again
            if (dataTime_ > 6.0f) {
                dataTime_ = 0.0f;
                if (status.state == State::kFailed && (dataAllowed_ || !host_.connectionCostsMoney())) {
                    host_.startDownload();
                } else {
                    host_.lookForUpdate();
                }
            }
            break;
        case State::kRunning:
        case State::kChecking: dataTime_ = 0.0f; break;
    }
}

void Game::stepLoading(float stepSeconds) {
    if (dataMissing_) {
        stepFirstDownload(stepSeconds);
        return;
    }
    // One piece of work per frame, so the bar keeps moving. The first frame only shows the picture.
    if (loadShown_ > 0.0f && loadStep_ < kLoadSteps && cannotLoad_.empty()) {
        loadStep_ += loadStep(loadStep_) ? 1 : 0;
    }
    const float ready = static_cast<float>(loadStep_ + 1) / static_cast<float>(kLoadSteps + 1);
    loadShown_ = std::min(ready, loadShown_ + stepSeconds / kLeastLoadSeconds);
    if (loadShown_ >= 1.0f && nextScreen_ == Screen::kLoading) {
        guard(nullptr);
        if (contentOff_) {
            toast("The last update stopped the game. It is off until the next start.");
        }
        go(Screen::kTitle);
    }
}

void Game::startIslands() {
    if (islands_.valid()) {
        islands_.get();  // from before the context was replaced
    }
    const MapPlan plan = chosenMap();
    const bool other = !world_.ready() || world_.plan().id != plan.id || remakeWorld_;
    remakeWorld_ = false;
    if (other) {
        worldBuilt_ = false;
        gpu_->match.world.destroy();
    }
    if (!other && waitingWorld_.ready()) {
        return;
    }
    // Hills, houses and trees take a moment to find their places.
    islands_ = std::async(std::launch::async, [this, plan, other] {
        if (other) {
            world_.generate(WorldMap::Kind::kIsland, plan);
        }
        if (!waitingWorld_.ready()) {
            waitingWorld_.generate(WorldMap::Kind::kWaiting);
        }
    });
}

void Game::loadLandmarks() {
    character::GltfCharacter& house = gpu_->match.haunted;
    if (world_.models().empty()) {
        house.destroy();
    } else if (house.empty()) {
        std::string error;
        house.setLift(1.2f);
        if (!house.load(asset("models/haunted.glb"), gpu_->scene, save_.quality == 0, &error)) {
            LOG_ERROR("models/haunted.glb: %s", error.c_str());
        }
    }
}

void Game::stepMatchLoading(float stepSeconds) {
    using namespace std::chrono_literals;
    float ready = 0.05f;
    if (matchStep_ == 0) {
        guard("map");
        startIslands();
        matchStep_ = 1;
    } else if (matchStep_ == 1) {
        ready = 0.30f;
        if (!islands_.valid() || islands_.wait_for(0ms) == std::future_status::ready) {
            if (islands_.valid()) {
                islands_.get();
            }
            matchStep_ = 2;
        }
    } else if (matchStep_ == 2) {
        // As much as fits between two pictures of the screen.
        const auto start = std::chrono::steady_clock::now();
        bool done = false;
        while (!done && std::chrono::steady_clock::now() - start < 12ms) {
            done = gpu_->match.waiting.progress() < 1.0f ? gpu_->match.waiting.buildSome(waitingWorld_, 6) && false
                                                         : gpu_->match.world.buildSome(world_, 3);
        }
        ready = 0.30f + 0.10f * gpu_->match.waiting.progress() + 0.60f * gpu_->match.world.progress();
        if (done) {
            loadLandmarks();
        }
        worldBuilt_ = done;
        matchStep_ = done ? 3 : 2;
    } else {
        ready = 1.0f;
    }
    matchLoad_ = std::min(ready, matchLoad_ + stepSeconds / kMatchLoadSeconds);
    if (matchLoad_ >= 1.0f && nextScreen_ == Screen::kMatchLoading) {
        go(Screen::kMatch);
    }
}

void Game::useNewContent() {
    // Names stay the same in the new lists, places may not.
    const std::string text = save_.toText();
    store();
    contentWaits_ = false;
    contentOff_ = false;
    content_.useOnly({});
    if (content_.open(host_.contentFolder())) {
        guard("content");
    }
    const bool first = dataMissing_;
    checkNeeded();
    if (!mixer_.loaded() && !dataMissing_ && !mixer_.load(asset("sounds.bin"))) {
        LOG_ERROR("sounds.bin is missing or damaged");
    }
    content_.apply();
    rememberPrices();
    save_ = SaveData::fromText(text);
    applyPrices();
    if (first && !dataMissing_) {
        save_.offered = std::max(save_.offered, content_.revision());
        readSeen();
    } else {
        lookForNews();
    }
    wardrobe_ = Wardrobe::kClosed;
    item_ = finish_ = 0;
    view_ = {};
    view_.gear = nullptr;
    wins_.clear();
    popup_ = Popup::kNone;
    // An island with the same name may look different now.
    if (world_.ready() && matchStep_ != 1) {
        worldBuilt_ = false;
    }
    releaseGpu();
    screen_ = nextScreen_ = Screen::kLoading;
    loadShown_ = 0.0f;
    remakeWorld_ = true;
    createGpu();
}

void Game::stepDownload() {
    using State = DownloadStatus::State;
    const DownloadStatus status = host_.downloadStatus();
    if (status.state != lastDownload_) {
        if (status.state == State::kReady && status.revision != content_.revision()) {
            contentWaits_ = true;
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
    if (dataMissing_) {
        return;
    }
    const bool home = (screen_ == Screen::kTitle || screen_ == Screen::kLobby) && nextScreen_ == screen_ && !searching();
    if (home && contentWaits_ && (popup_ == Popup::kNone || popup_ == Popup::kGameData)) {
        useNewContent();
        toast("New things are here: " + content_.list().title);
    } else if (home && popup_ == Popup::kNone && fade_ <= 0.0f && status.state == State::kIdle && status.total > 0 && status.revision > save_.offered) {
        // Every update is offered once. After that the button in the lobby shows a red mark.
        save_.offered = status.revision;
        store();
        openPopup(Popup::kGameData);
    } else if (screen_ == Screen::kLobby && home && popup_ == Popup::kNone && fade_ <= 0.0f && !contentWaits_) {
        stepSeason();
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
            leaveResult(Screen::kLobby);
            return;
        }
        if (popup_ == Popup::kRankUp) {
            go(afterRank_);
        }
        typing_ = nullptr;
        if (popup_ == Popup::kAd) {
            nextAd();
            return;
        }
        popup_ = popup_ == Popup::kAppUpdate && appMust() ? Popup::kQuit
                 : popup_ == Popup::kSettings ? settingsBack_
                 : popup_ == Popup::kArmory   ? armoryBack_
                 : popup_ == Popup::kControls || popup_ == Popup::kSense ? Popup::kSettings
                                              : Popup::kNone;
    } else if (screen_ == Screen::kMatch && match_.watching()) {
        match_.stopWatching();
    } else if (screen_ == Screen::kMatch) {
        openPopup(Popup::kPause);
    } else if (screen_ == Screen::kTitle || (screen_ == Screen::kLoading && dataMissing_)) {
        openPopup(Popup::kQuit);
    } else if (screen_ == Screen::kLobby) {
        if (wardrobe_ != Wardrobe::kClosed) {
            openWardrobe(Wardrobe::kClosed);
        } else if (searching()) {
            cancelSearch();
        } else {
            go(Screen::kTitle);
        }
    }
}

void Game::step(float stepSeconds) {
    seconds_ += stepSeconds;
    homeTime_ = screen_ == Screen::kLobby && wardrobe_ == Wardrobe::kClosed ? homeTime_ + stepSeconds : 0.0f;
    stepSeconds_ = stepSeconds;
    stepGunFiles();
    stepAds(stepSeconds);
    speedTime_ += stepSeconds;
    toastLeft_ = std::max(0.0f, toastLeft_ - stepSeconds);

    if (nextScreen_ != screen_) {
        fade_ = std::min(1.0f, fade_ + stepSeconds / kFadeSeconds);
        if (fade_ >= 1.0f) {
            screen_ = nextScreen_;
            if (screen_ == Screen::kMatchLoading) {
                matchLoad_ = 0.0f;
                matchStep_ = 0;
                showBackdrop();
            } else if (screen_ == Screen::kMatch) {
                guard(nullptr);
                popup_ = Popup::kNone;
                reward_ = -1;
                rankResult_ = {};
                teamPoints_.clear();
                resultWaits_ = false;
                lostTime_ = 0.0f;
                if (net_.on()) {
                    match_.startOnline(&net_);
                } else {
                    // The rank decides how good the bots are.
                    save_.bots = botsForRank(rankOf(levelFor(save_.points)));
                    match_.start(host_.randomSeed(), save_.teamSize, static_cast<BotLevel>(save_.bots));
                }
            }
        }
    } else {
        fade_ = std::max(0.0f, fade_ - stepSeconds / kFadeSeconds);
    }

    stepOnline();
    stepPlay(stepSeconds);
    stepTalk(stepSeconds);
    handleBack();
    if (screen_ != Screen::kLoading || dataMissing_) {
        stepAppUpdate(stepSeconds);
        stepDownload();
    }
    if (screen_ == Screen::kLoading) {
        stepLoading(stepSeconds);
    }
    if (gpu_ && screen_ != Screen::kLoading && matchmaking_.update(stepSeconds)) {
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
    // Who leaves early gets the place of now, and no coins.
    const bool over = match_.finished();
    const int rank = over ? match_.rank() : std::max(2, match_.teamsAlive());
    const int place = std::max(0, match_.teamsAtStart() - rank);
    reward_ = !over ? 0 : 20 + match_.kills() * 25 + place * 4 + (match_.won() ? 200 : 0);
    if (account()) {
        if (match_.online()) {
            // The server counts by itself. Its answer may be here already.
            rankResult_ = {};
            rankResult_.pointsBefore = rankResult_.pointsAfter = save_.points;
            rankResult_.levelBefore = rankResult_.levelAfter = levelFor(save_.points);
            rankTime_ = seconds_;
            resultWaits_ = online_.connected();
            return;
        }
        reportMatch(rank, !over);
        return;
    }
    save_.coins = std::min(save_.coins + reward_, 9999999);
    save_.wins += match_.won() ? 1 : 0;
    rankResult_ = finishRanked(&save_, rank, match_.teamsAtStart(), match_.kills(), over && match_.won());
    rankTime_ = seconds_;
    store();
}

void Game::stepTalk(float stepSeconds) {
    if (screen_ == Screen::kMatch) {
        if (!talkOn_) {
            talkOn_ = true;
            talk_.setListen(static_cast<Talk::Range>(save_.listen));
        }
        talk_.step(host_, mixer_, match_.ears(), stepSeconds);
        if (static_cast<int>(talk_.listen()) != save_.listen) {
            save_.listen = static_cast<int>(talk_.listen());
            store();
        }
    } else if (talkOn_) {
        talkOn_ = false;
        talk_.end(host_);
    }
    // The dance in the lobby ends by itself, and in the wardrobe the hero stands still.
    homeDanceTime_ += stepSeconds;
    if (homeDance_ >= 0 && (screen_ != Screen::kLobby || wardrobe_ != Wardrobe::kClosed || homeDanceTime_ > 40.0f)) {
        homeDance_ = -1;
    }
}

void Game::stepSounds() {
    constexpr float kVolumes[] = {0.0f, 0.45f, 1.0f};
    mixer_.setVolume(kVolumes[save_.sound]);
    const bool playing = screen_ == Screen::kMatch && popup_ != Popup::kPause && popup_ != Popup::kSettings;
    if (screen_ == Screen::kMatch) {
        for (const SoundCue& cue : match_.cues()) {
            float volume = cue.volume;
            float side = 0.0f;
            float near = 1.0f;
            if (cue.placed) {
                match_.hear(cue.place, cue.reach, &near, &side);
                volume *= near;
            }
            // The same step or shot never sounds exactly the same twice.
            variety_ = (variety_ * 5 + 3) % 16;
            mixer_.play(cue.sound, volume, side, 0.95f + 0.1f * static_cast<float>(variety_) / 15.0f, std::pow(near, 0.45f));
        }
    }
    mixer_.repeat(Sound::kWind, playing ? match_.windVolume() : 0.0f);
    mixer_.repeat(Sound::kPlane, playing ? match_.planeVolume() : 0.0f);
    mixer_.repeat(Sound::kTurtleWalk, playing && !match_.onBoat() ? match_.engineVolume() : 0.0f, match_.enginePitch());
    mixer_.repeat(Sound::kBoat, playing && match_.onBoat() ? match_.engineVolume() : 0.0f, playing && match_.onBoat() ? 0.72f + 0.75f * std::min(1.0f, std::fabs(match_.driving()->speed()) / 16.0f) : 1.0f);
    for (const Sound music : {Sound::kDanceTemple, Sound::kDanceBeat, Sound::kDanceBright}) {
        const bool here = homeDance_ >= 0 && screen_ == Screen::kLobby && kDances[static_cast<std::size_t>(homeDance_)].music == music;
        mixer_.repeat(music, playing ? match_.danceMusic(music) : here ? 0.75f : 0.0f);
    }
    mixer_.repeat(Sound::kRiver, playing ? match_.riverVolume() : 0.0f);
    // Music until the match begins.
    const bool home = screen_ == Screen::kTitle || screen_ == Screen::kLobby;
    mixer_.repeat(Sound::kMusic, save_.music && home && homeDance_ < 0 ? 0.62f : 0.0f);
    const bool outside = screen_ != Screen::kLoading && (screen_ != Screen::kMatch || playing);
    mixer_.repeat(Sound::kBreeze, outside ? 1.0f : 0.0f);
    // Birds and insects of the island, only near the ground.
    mixer_.repeat(Sound::kForest, playing ? match_.natureVolume() : 0.0f);
}

void Game::drawWorld(float aspect) {
    const std::size_t sky = skyInUse();
    if (screen_ == Screen::kLobby) {
        const SaveData look = trying();
        const Skins skins = look.skinsNow();
        // Every page has its own place for the camera.
        LobbyScene::View goal;
        const bool friends = wardrobe_ == Wardrobe::kClosed && !partyFriends().empty();
        dressFriends(friends);
        goal.far = friends ? partyFriends().size() > 1 ? 5.3f : 5.0f : goal.far;
        goal.shift = wardrobe_ == Wardrobe::kClosed ? 0.0f : -0.36f;
        // Some pages show one thing alone, without the hero.
        using Only = LobbyScene::Only;
        const Only only = wardrobe_ == Wardrobe::kGuns && gunOf(static_cast<int>(item_)).section == Section::kThrow ? Only::kThrow
                          : wardrobe_ == Wardrobe::kBlades ? Only::kBlade
                          : wardrobe_ == Wardrobe::kRides ? Only::kRide
                          : wardrobe_ == Wardrobe::kDrops ? Only::kDrop
                                                          : Only::kHero;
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
        }
        switch (only) {
            case Only::kThrow: goal.far = 2.7f; goal.high = 1.05f; goal.turn = 0.0f; break;
            case Only::kBlade: goal.far = 3.3f; goal.high = 1.02f; goal.turn = 0.0f; break;
            case Only::kRide: goal.far = 7.0f; goal.high = 0.90f; goal.shift = -0.36f; break;
            case Only::kDrop: goal.far = 5.2f; goal.high = 1.20f; break;
            case Only::kHero: break;
        }
        const float soft = 1.0f - std::exp(-stepSeconds_ * 6.0f);
        const auto follow = [soft](float* value, float to) { *value += (to - *value) * soft; };
        follow(&view_.shift, goal.shift);
        follow(&view_.far, goal.far);
        follow(&view_.high, goal.high);
        const bool rides = wardrobe_ == Wardrobe::kRides;
        follow(&view_.turn, goal.turn + 1.4f * view_.flash * view_.flash * view_.stage + (rides ? 0.0f : heroTurn_));
        view_.rideTurn = rides ? heroTurn_ : 0.0f;
        // The skins screen is a dark place where only the hero shines.
        const bool stage = wardrobe_ != Wardrobe::kClosed && wardrobe_ != Wardrobe::kSkies && wardrobe_ != Wardrobe::kDrops;
        follow(&view_.stage, stage ? 1.0f : 0.0f);
        view_.stage = !stage && view_.stage < 0.02f ? 0.0f : view_.stage;
        view_.flash *= std::exp(-stepSeconds_ * 1.6f);
        view_.showPack = wardrobe_ == Wardrobe::kPacks;
        const bool drops = wardrobe_ == Wardrobe::kDrops;
        view_.showRide = rides || (!stage && !drops && gpu_->plate == 0);
        slashTime_ = wardrobe_ == Wardrobe::kBlades ? std::fmod(slashTime_ + stepSeconds_, 3.6f) : 0.0f;
        view_.slash = std::clamp((slashTime_ - 1.2f) / 1.3f, 0.0f, 1.0f);
        view_.dance = homeDance_;
        view_.danced = homeDanceTime_;
        view_.sky = sky;
        view_.skyTexture = gpu_->sky;
        view_.plate = gpu_->plate;
        view_.gear = &gpu_->match.battle.gear;
        view_.vehicles = &gpu_->match.vehicles;
        view_.skins = &skins;
        view_.pack = look.wornOn(Shelf::kPack);
        view_.gun = wardrobe_ == Wardrobe::kGuns ? static_cast<int>(item_) : wardrobe_ == Wardrobe::kClosed ? save_.hold : 0;
        view_.ride = rides ? static_cast<int>(item_) : 0;
        view_.only = only;
        view_.drop = kDrops[look.wornOn(Shelf::kDrop) % kDrops.size()].accent.toVec3();
        std::array<Skins, 3> theirs;
        for (std::size_t i = 0; i < theirs.size(); ++i) {
            const Gpu::Friend& f = gpu_->friends[i];
            theirs[i] = friends && !f.key.empty() ? f.look.skinsNow() : Skins{};
            view_.friends[i] = {friends && !f.key.empty() ? &f.hero : nullptr, &theirs[i], f.look.hold};
        }
        gpu_->lobby.draw(gpu_->scene, gpu_->hero, aspect, seconds_, view_);
        view_.friends = {};
    } else if (screen_ == Screen::kMatch) {
        dressFriends(false);
        match_.draw(gpu_->scene, gpu_->match, gpu_->hero, aspect, seconds_, sky, gpu_->sky);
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
    if (inviteLeft_ > 0.0f && screen_ == Screen::kLobby) {
        // The card lies over everything else, so it is asked first.
        const Rect box = inviteBox(ui);
        ui.touch("invite join", inviteButton(box, true));
        ui.touch("invite no", inviteButton(box, false));
        ui.touch("invite card", box);
    }
    if (screen_ == Screen::kMatch) {
        constexpr float kLookSpeeds[] = {0.65f, 1.0f, 1.5f};  // from older versions
        std::array<float, 6> sense{};
        for (std::size_t i = 0; i < sense.size(); ++i) {
            sense[i] = static_cast<float>(save_.sense[i]) / 100.0f;
        }
        match_.setSense(sense);
        match_.setView(static_cast<float>(save_.viewFar) / 100.0f, static_cast<float>(save_.viewWide));
        match_.setSkins(save_.skinsNow());
        match_.setStartGun(save_.hold);
        match_.setPackDesign(save_.wornOn(Shelf::kPack));
        match_.setDropStyle(save_.wornOn(Shelf::kDrop));
        match_.setControls(save_.controls);
        match_.setReloadStyle(save_.reloadStyle);
        match_.setAimHelp(save_.aimHelp);
        match_.setSmartPick(save_.smartPick);
        const bool watched = match_.watching();
        match_.update(ui, events, ui.unitsPerPixel(), still && popup_ == Popup::kNone,
                      kLookSpeeds[save_.lookSpeed], stepSeconds);
        if (match_.wantsPause()) {
            openPopup(Popup::kPause);
        } else if (match_.wantsMap()) {
            openPopup(Popup::kMap);
        }
        if (match_.wantsChat() && popup_ == Popup::kNone) {
            openChat();
        } else if (match_.wantsBag()) {
            openPopup(Popup::kBag);
        } else if (match_.finished() && match_.sinceFinished() > (match_.won() ? 2.6f : 1.8f) && !match_.watching() &&
                   popup_ == Popup::kNone && nextScreen_ == screen_) {
            // While friends still fight, the player watches them first.
            if (match_.settled() || !match_.watchFriends()) {
                openPopup(Popup::kOut);
            }
        }
        if (popup_ == Popup::kOut && match_.settled()) {
            match_.toldResult();
            reward();  // only once
        }
        // The touch that opened a menu must not press something in it.
        still = still && watched == match_.watching() && !match_.wantsPause() && !match_.wantsMap() && !match_.wantsBag() && !match_.wantsChat();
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

    if (screen_ == Screen::kLobby && gpu_->match.pictures.ready()) {
        gpu_->match.pictures.sharpen(gpu_->scene, gpu_->match.battle.gear, gpu_->match.vehicles, save_);
    }

    constexpr int kSamples[] = {0, 2, 4};
    const bool automatic = save_.quality > 2;
    governor_.hold(automatic ? -1 : save_.quality);
    if (screen_ == Screen::kLobby || screen_ == Screen::kMatch) {
        const int fastest = std::max(30, host_.fastestScreen());
        const int chosen = save_.fps == 0 ? fastest : std::min(save_.fps, fastest);
        if (chosen != pacedFor_) {
            pacedFor_ = chosen;
            governor_.forgetPace();
        }
        governor_.update(stepSeconds, 1.0f / static_cast<float>(screen_ == Screen::kMatch ? chosen : std::min(chosen, governor_.pace(chosen))));
    }
    const int quality = automatic ? governor_.level() : save_.quality;
    if (gpu_->sceneReady) {
        gpu_->scene.live().step(seconds_, quality);
    }
    if (screen_ == Screen::kLobby || screen_ == Screen::kMatch) {
        float scale = governor_.scale();
        // On a sharp screen nobody sees the difference between two and four samples, but the phone feels it.
        int samples = screen.width * screen.height > 1800000 ? std::min(2, kSamples[quality]) : kSamples[quality];
        if (screen_ == Screen::kLobby) {
            // There is only one hero to draw, so it gets every pixel of the screen and smooth edges.
            scale = quality > 0 ? std::max(scale, governor_.scale() < 0.70f ? 0.80f : 1.0f) : std::max(scale, 0.75f);
            samples = quality > 0 ? 4 : 2;
        }
        const bool lens = screen_ == Screen::kMatch && match_.lensOpen();
        if (lens) {
            // First the small picture in the scope, then the large one.
            constexpr float kSharp[] = {0.75f, 0.90f, 1.0f};
            const int size = static_cast<int>(match_.lensRadius() * 2.0f / 900.0f * static_cast<float>(screen.height) * kSharp[quality]);
            gpu_->scene.setQuality(quality);
            const std::size_t sky = skyInUse();
            gpu_->lens.begin(size, size, 1.0f, std::min(2, samples));
            match_.draw(gpu_->scene, gpu_->match, gpu_->hero, 1.0f, seconds_, sky, gpu_->sky, true);
            match_.setLensPicture(gpu_->lens.endAsPicture());
        }
        SceneTarget& target = lens ? gpu_->around : gpu_->target;
        if (lens) {
            target.begin(screen.width, screen.height, 430.0f / static_cast<float>(std::max(430, screen.height)), 0);
        } else {
            target.begin(screen.width, screen.height, scale, samples);
        }
        gpu_->scene.setQuality(lens ? std::min(quality, 1) : quality);
        drawWorld(static_cast<float>(screen.width) / static_cast<float>(screen.height));
        target.end(framebuffer, quality > 0 && !lens, lens);
    } else {
        // Only a picture, so the phone rests.
        glBindFramebuffer(GL_FRAMEBUFFER, framebuffer);
        glViewport(0, 0, screen.width, screen.height);
        glDisable(GL_DEPTH_TEST);
        glDisable(GL_CULL_FACE);
        glDisable(GL_SCISSOR_TEST);
        glClearColor(0.05f, 0.10f, 0.26f, 1.0f);
        glClear(GL_COLOR_BUFFER_BIT);
        gpu_->backdrop.draw(ui.draw(), ui.width(), ui.height(), seconds_);
        // Darker below, where the texts are.
        ui.draw().panel({-4.0f, ui.height() * 0.62f, ui.width() + 8.0f, ui.height() * 0.38f + 4.0f}, {Color{6, 12, 36, 0}, Color{6, 12, 36, 205}});
    }

    const auto cover = [&ui](Color color) {
        ui.draw().panel({-10.0f, -10.0f, ui.width() + 20.0f, ui.height() + 20.0f}, {color, color});
    };
    ui.setEnabled(still && popup_ == Popup::kNone);
    if (save_.effects && screen_ != Screen::kMatchLoading && screen_ != Screen::kMatch) {
        drawPetals(ui);
    }
    switch (screen_) {
        case Screen::kLoading:
            if (dataMissing_) {
                drawFirstDownload(ui);
                break;
            }
            drawLoading(ui,
                        !cannotLoad_.empty() ? std::string_view(cannotLoad_)
                        : online_.serverFull() ? std::string_view("Server is full. Please wait...")
                                               : std::string_view("Loading..."),
                        loadShown_);
            break;
        case Screen::kTitle: drawTitle(ui); break;
        case Screen::kLobby: drawLobby(ui); break;
        case Screen::kMatchLoading: drawLoading(ui, chosenMap().name, matchLoad_); break;
        case Screen::kMatch: match_.drawControls(ui, gpu_->scene, gpu_->match); break;
    }
    ui.setEnabled(still);
    if (popup_ != Popup::kNone) {
        cover(Color{4, 7, 20, 140});
        drawPopup(ui);
    }
    drawToast(ui);
    if (save_.showFps) {
        drawNetLine(ui);
    }
    if (fade_ > 0.0f) {
        cover(Color{4, 7, 20, 255}.withAlpha(fade_));
    }
    drawInvitation(ui);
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
