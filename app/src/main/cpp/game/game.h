#pragma once

#include <cstdint>
#include <memory>
#include <string>
#include <vector>

#include "audio/mixer.h"
#include "game/data_pack.h"
#include "game/host.h"
#include "game/match.h"
#include "game/matchmaking.h"
#include "game/save_data.h"
#include "render/font.h"
#include "render/scene_renderer.h"
#include "render/scene_target.h"
#include "render/ui_renderer.h"
#include "scenes/hero.h"
#include "scenes/lobby_scene.h"
#include "scenes/pets.h"
#include "scenes/title_scene.h"
#include "ui/ui.h"

namespace totoyo {

// The whole game: which screen is shown, what it does and what is drawn.
class Game {
public:
    explicit Game(Host& host);

    // Call with a current OpenGL context, at the start and after the context was replaced.
    bool createGpu();
    // Frees all GPU objects. Without a current context it only forgets them.
    void releaseGpu();

    // Runs and draws one frame into the given framebuffer.
    void frame(float stepSeconds, const ScreenSize& screen,
               const std::vector<PointerEvent>& events, GLuint framebuffer);
    void backPressed() { backPressed_ = true; }
    // The app went to the background.
    void paused();

    // Pictures per second to draw. Never more than the screen can show.
    int fpsLimit() const;
    // For the sound output, which runs on its own thread.
    Mixer& mixer() { return mixer_; }

    enum class Screen { kLoading, kTitle, kLobby, kMatchLoading, kMatch };
    enum class Popup { kNone, kSettings, kCredits, kGameData, kGift, kPause, kMap, kBag, kOut, kLucky, kControls, kArmory,
                       kQuit };
    Screen screen() const { return screen_; }
    Popup popup() const { return popup_; }
    const SaveData& save() const { return save_; }
    Match& match() { return match_; }
    const WorldMap& world() const { return world_; }
    const WorldMap& waitingWorld() const { return waitingWorld_; }

private:
    struct Gpu {
        UiRenderer ui;
        SceneRenderer scene;
        SceneTarget target;
        Hero hero;
        Pet pet;
        TitleScene title;
        LobbyScene lobby;
        MatchModels match;
        GLuint sky = 0;
    };
    // What the side panel in the lobby shows.
    enum class Wardrobe { kClosed, kStore, kOutfits, kBlades, kPets, kSkies, kPacks, kDrops };
    struct Choice {
        Shelf shelf = Shelf::kOutfit;
        std::size_t item = 0;
    };

    void go(Screen next);
    void openPopup(Popup popup);
    void toast(std::string text);
    void store();

    void step(float stepSeconds);
    void stepLoading(float stepSeconds);
    void stepSounds();
    void stepMatchLoading(float stepSeconds);
    void stepDownload();
    void handleBack();

    // The sky in use: the chosen one, or the built-in one while its data is missing.
    std::size_t skyInUse() const;
    void applyLook();
    void applySky();

    void drawWorld(float aspect);
    void drawLoading(Ui& ui, std::string_view caption, float amount);
    void drawTitle(Ui& ui);
    void drawLobby(Ui& ui);
    void drawTopBar(Ui& ui);
    void drawModeCard(Ui& ui);
    void drawSearch(Ui& ui);
    void drawWardrobe(Ui& ui);
    bool drawCard(Ui& ui, const Choice& choice, Rect rect);
    void drawLogo(Ui& ui, float x, float y, float size, bool subtitle);
    void drawPetals(Ui& ui);
    void drawPopup(Ui& ui);
    void drawSettings(Ui& ui, Rect box);
    void drawLucky(Ui& ui, Rect box);
    void drawResult(Ui& ui, Rect box);
    void drawArmory(Ui& ui);         // in armory.cpp
    void drawControlEditor(Ui& ui);  // in control_editor.cpp
    // Pays the coins for a match once.
    void reward();

    // The backpack screen of the match, in backpack_screen.cpp.
    enum class BagPage { kBackpack, kCharacter };
    enum class BagTab { kAll, kWeapon, kItem, kSupply, kGift };
    struct BagTile {
        enum class Kind { kLoot, kPack, kOutfit };
        Kind kind = Kind::kLoot;
        Loot loot = Loot::kMainGun;
        std::size_t item = 0;  // place on the shelf. For a weapon its place in kGuns
        int count = 1;
        bool inUse = false;

        bool same(const BagTile& other) const {
            return kind == other.kind && loot == other.loot && item == other.item;
        }
    };
    std::vector<BagTile> bagTiles() const;
    void drawBackpack(Ui& ui);
    void drawBagDetails(Ui& ui, Rect rect, const BagTile& tile);
    void drawBagGrid(Ui& ui, Rect area, const std::vector<BagTile>& tiles);
    void useBagTile(const BagTile& tile);
    void drawGameData(Ui& ui, Rect box);
    void drawMessage(Ui& ui, Rect box, const std::vector<std::string>& lines);
    void drawToast(Ui& ui);

    std::vector<Choice> wardrobeChoices() const;
    void openWardrobe(Wardrobe wardrobe);

    Host& host_;
    SaveData save_;
    Mixer mixer_;
    Font font_;
    std::unique_ptr<Gpu> gpu_;
    std::unique_ptr<Ui> ui_;

    Screen screen_ = Screen::kLoading;
    Screen nextScreen_ = Screen::kLoading;
    Popup popup_ = Popup::kNone;
    float fade_ = 1.0f;  // 1 is a black screen
    bool backPressed_ = false;

    float seconds_ = 0.0f;
    float loadShown_ = 0.0f;
    int loadStep_ = 0;
    float matchLoad_ = 0.0f;
    int variety_ = 0;  // makes repeated sounds a little different

    Matchmaking matchmaking_;
    WorldMap world_;
    WorldMap waitingWorld_;
    Match match_{world_, waitingWorld_};
    int reward_ = -1;          // coins of the last match, -1: not paid yet
    std::size_t editing_ = 1;  // the chosen control in the editor
    bool worldBuilt_ = false;
    Wardrobe wardrobe_ = Wardrobe::kClosed;
    Choice preview_;
    Popup armoryBack_ = Popup::kNone;
    std::size_t armorySection_ = 0;
    int armoryGun_ = kDragonId;
    BagPage bagPage_ = BagPage::kBackpack;
    BagTab bagTab_ = BagTab::kAll;
    BagTile bagChosen_;
    Popup settingsBack_ = Popup::kNone;  // where the settings return to
    float panelOpen_ = 0.0f;
    float heroTurn_ = 0.0f;

    DataPack pack_;
    DownloadStatus::State lastDownload_ = DownloadStatus::State::kIdle;
    float speedTime_ = 0.0f;
    int64_t speedBytes_ = 0;
    float bytesPerSecond_ = 0.0f;

    std::string toast_;
    float toastLeft_ = 0.0f;
    float fpsTime_ = 0.0f;
    int fpsFrames_ = 0;
    int fpsShown_ = 0;
};

}  // namespace totoyo
