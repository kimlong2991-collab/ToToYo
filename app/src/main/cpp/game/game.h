#pragma once

#include <cstdint>
#include <future>
#include <map>
#include <memory>
#include <set>
#include <string>
#include <string_view>
#include <vector>

#include "audio/mixer.h"
#include "core/quality_governor.h"
#include "game/backdrop.h"
#include "game/content.h"
#include "game/host.h"
#include "game/lucky.h"
#include "game/lucky_boxes.h"
#include "game/match.h"
#include "game/matchmaking.h"
#include "game/online.h"
#include "game/rank.h"
#include "game/save_data.h"
#include "render/font.h"
#include "render/scene_renderer.h"
#include "render/scene_target.h"
#include "render/ui_renderer.h"
#include "scenes/hero.h"
#include "scenes/lobby_scene.h"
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
                       kRank, kRankUp, kSeasonEnd, kShop,
                       kAccount, kFriends, kEvents, kChat, kSense, kNotice, kQuit, kAppUpdate, kHold, kAd };
    Screen screen() const { return screen_; }
    Popup popup() const { return popup_; }
    const SaveData& save() const { return save_; }
    Match& match() { return match_; }
    Talk& talk() { return talk_; }
    const Content& content() const { return content_; }
    const Online& online() const { return online_; }
    const WorldMap& world() const { return world_; }
    const WorldMap& waitingWorld() const { return waitingWorld_; }

private:
    struct Gpu {
        UiRenderer ui;
        SceneRenderer scene;
        SceneTarget target;
        SceneTarget lens;    // the picture in a scope
        SceneTarget around;  // the blurred world around it, small and so very cheap
        Hero hero;
        // Friends of the party in the lobby.
        struct Friend {
            std::string key;  // who it is and what is worn. Empty: nobody
            Hero hero;
            SaveData look;
        };
        std::array<Friend, 3> friends;
        LobbyScene lobby;
        MatchModels match;
        GLuint sky = 0;
        GLuint plate = 0;         // the rendered background of the home screen
        Backdrop backdrop;
        Backdrop icons;           // coin, diamond and the signs for a knockout
        Backdrop badges;          // all ranks and titles on one sheet
        Backdrop payment;         // the QR code for top-ups, if the download has one
        std::map<std::string, Backdrop> slides;    // pictures of the slides in the lobby
        std::map<std::string, Backdrop> mapCards;  // by the id of the map
        bool sceneReady = false;  // false while only the picture can be drawn
        std::shared_ptr<const character::GltfCharacter> head;    // of the men
        std::shared_ptr<const character::GltfCharacter> turtle;
        std::shared_ptr<const character::GltfCharacter> shipModel;
        // Models that came from files, by name. nullptr: this file cannot be used.
        std::map<std::string, std::shared_ptr<const character::GltfCharacter>> models;
    };
    // characters/<model>.glb of these clothes. nullptr: the built-in body is used.
    std::shared_ptr<const character::GltfCharacter> modelOf(const Item& clothes);
    // A model of the game itself. lift: light of the sky in its shade.
    std::shared_ptr<const character::GltfCharacter> loadModel(const char* name, float lift);
    void forgetModels();
    // Weapons from files: one after the other, read by another thread so that no picture is late.
    void stepGunFiles();
    struct GunFile {
        std::string name;
        std::string error;
        character::GltfModel model;
        character::GltfPicture fire;
    };
    std::future<std::unique_ptr<GunFile>> gunFile_;
    // A file from the download, or else the one inside the app.
    std::vector<uint8_t> asset(const std::string& name) const;
    // The page of the skins screen.
    enum class Wardrobe { kClosed, kOutfits, kHair, kGuns, kBlades, kRides, kPacks, kDrops, kSkies };

    void go(Screen next);
    void openPopup(Popup popup);
    void toast(std::string text);
    void store();

    void step(float stepSeconds);
    void stepLoading(float stepSeconds);
    void stepSounds();
    void stepMatchLoading(float stepSeconds);
    void loadLandmarks();
    // One step of the work before the title. True when it is done.
    bool loadStep(int step);
    // The island for the next match.
    const MapPlan& chosenMap() const;
    void rollMap();
    // In place of the name of a map: any of them.
    static constexpr const char* kAnyMap = "random";
    std::size_t anyMap_ = 0;

    // Matches with real players.
    bool playsOnline() const;
    void startSearch();
    void cancelSearch();
    bool searching() const { return finding_ || matchmaking_.searching(); }
    void takeRoom(const Json& room);
    void stepPlay(float stepSeconds);
    // Red dots. Keys are like those of the shop, and a part of a key means everything that begins with it.
    std::string seenFile() const;
    void readSeen();
    void writeSeen() const;
    std::vector<std::string> everything() const;
    void lookForNews();
    bool isNew(std::string_view start) const;
    void markSeen(std::string_view start);
    static std::string pageKeyOf(Wardrobe page);
    static void redDot(UiRenderer& draw, float x, float y, float seconds);
    void startIslands();
    // Uses what was downloaded. Pictures and models are made again.
    void useNewContent();
    void showBackdrop();
    // Remembers in a small file what is tried right now. If the app ends in the middle, the next start knows.
    void guard(const char* stage);
    void readGuard();
    void stepDownload();
    void stepAppUpdate(float stepSeconds);
    void openUpdate();
    void drawAppUpdate(Ui& ui);
    bool appMust() const { return app_.must || (tooOld_ && app_.state != AppUpdate::State::kNone); }
    void checkNeeded();
    void stepFirstDownload(float stepSeconds);
    void drawFirstDownload(Ui& ui);
    void handleBack();

    // The sky in use: the chosen one, or the built-in one while its data is missing.
    std::size_t skyInUse() const;
    void applyLook();
    void applySky();

    void drawWorld(float aspect);
    void drawLoading(Ui& ui, std::string_view caption, float amount);
    void drawTitle(Ui& ui);
    void drawLobby(Ui& ui);
    // In lobby_screen.cpp.
    void drawProfile(Ui& ui);
    void drawMoney(Ui& ui);
    // How many players are online right now. x is the right end.
    void drawCrowd(Ui& ui, float x, float y, float size);
    // From 0 to 1, a little over it and back: how far a part of the home screen has come in. Parts follow each other.
    float arrival(int order) const;
    void drawNetLine(Ui& ui);
    void drawParty(Ui& ui);
    void dressFriends(bool here);
    // The others of the party, in the order in which they stand in the lobby.
    std::vector<const Online::Person*> partyFriends() const;
    bool homeTile(Ui& ui, std::string_view text, Art art, Rect rect, Color light, bool dot, int order);
    void drawModeCard(Ui& ui);
    void drawMapPicture(Ui& ui, const MapPlan& map, Rect rect);
    void drawSearch(Ui& ui);
    // In skins_screen.cpp.
    void openWardrobe(Wardrobe wardrobe);
    bool pageKind(SkinKind* kind) const;  // false: this page has no finishes
    bool pageShelf(Shelf* shelf) const;   // false: these things are not on a shelf
    SaveData trying() const;              // the save with what is looked at put on
    void chooseItem(std::size_t item);
    static float scroll(Ui& ui, Rect area, float value, float content);
    void refreshPictures();
    void drawSkins(Ui& ui);
    void drawSkinAction(Ui& ui, Rect rect);
    void drawHeroCard(Ui& ui);
    void drawSlides(Ui& ui);
    void drawLogo(Ui& ui, float x, float y, float size, bool subtitle);
    void drawPetals(Ui& ui);
    void drawPopup(Ui& ui);
    void drawSettings(Ui& ui, Rect box);
    // In lucky_screen.cpp.
    void drawLucky(Ui& ui);
    void drawWheel(Ui& ui);
    // An effect from the admin page in a part of the screen. who: anything that is always the same for this place.
    void paintEffect(Ui& ui, const std::string& name, const void* who, Rect where, Color main, Color light, float power, float opacity, bool round);
    void drawBoxes(Ui& ui);
    // Which weapon the hero holds on the home screen, in hold_screen.cpp.
    void drawHold(Ui& ui);
    void holdAtHome(int gun);
    // The pictures that open by themselves when the game starts, in ad_screen.cpp. The server sends them.
    struct Ad {
        std::string id, small, title, text, button, go;
        std::string picture, figure;  // of the download: one that fills the card, and one without background
        std::string item, effect;
        std::string motion = "rise";  // rise, zoom, flip, slide, drop
        Color light = colors::kGold;
        unsigned layers = 0;
        float wind = 0.5f;
        int64_t rest = 0;  // days until it comes again after it was seen. 0: at every start
    };
    std::vector<Ad> adsNow() const;
    void stepAds(float stepSeconds);
    void drawAd(Ui& ui);
    void drawFigure(UiRenderer& draw, GLuint picture, bool turned, Rect place, const Ad& ad, float time, float opacity) const;
    void nextAd();
    void dropPoster();
    std::vector<Ad> ads_;
    std::size_t ad_ = 0;
    float adTime_ = -1.0f;   // since it is seen. Less than 0: it is being made
    float adWait_ = 0.0f;
    bool adsDone_ = false;   // only once after each start
    Thumbnails::Poster poster_;
    // A picture of the download. 0 until it is read, or if there is none.
    GLuint pictureNamed(const std::string& name);
    BoxArt boxArt(const SpinStyle& style);
    float pictureRead_ = -1.0f;
    void drawPurse(Ui& ui, const char* title, bool gems);
    void drawChances(Ui& ui, const Json& prizes, Rect area);
    static Color colorText(const std::string& text, Color usual);  // like #ff8000
    static Prize prizeOf(const std::string& key, int count);
    static std::string prizeName(const Prize& prize, int count);
    void goTo(const std::string& place);
    void drawWins(Ui& ui);
    void drawPrize(Ui& ui, const Prize& prize, Rect square, float opacity);
    void startDraw(int count);
    void drawResult(Ui& ui, Rect box);
    void drawEnder(Ui& ui, Rect card, const Match::Ender& ender);
    // In rank_screen.cpp.
    void drawBadgePicture(Ui& ui, int cell, float x, float y, float wide, float high, float opacity);
    void drawBadge(Ui& ui, int rank, float x, float y, float size, float opacity = 1.0f);
    void drawRank(Ui& ui);
    void drawRankChange(Ui& ui, Rect box);
    void drawRankUp(Ui& ui);
    void drawSeasonEnd(Ui& ui, Rect box);
    // Leaves the result of the match. A new rank is celebrated first.
    void leaveResult(Screen next);
    void stepSeason();
    // In account.cpp: the player on the server.
    void stepOnline();
    void useAccount(const Json& me);
    void useGuest();
    void applyMe(const Json& me);
    // Prices, dates and the season that the server says. Without an account those of the app count.
    void rememberPrices();
    void applyPrices();
    bool account() const { return accountId_ != 0; }
    // False with a message if the server cannot be asked right now.
    bool canAsk();
    int64_t today() const { return account() ? online_.cfg()["today"].large() : host_.today(); }
    DrawRules rules(bool gems) const;
    void showWins(const Json& message);
    void showResult(const Json& message);
    void reportMatch(int rank, bool left);
    bool askToBuy(const std::string& key, int price, int diamonds);
    // In online_screens.cpp.
    void openAccount();
    void drawAccount(Ui& ui);
    void drawFriends(Ui& ui);
    void drawEvents(Ui& ui);
    void drawTopUp(Ui& ui, Rect area);
    void drawInvitation(Ui& ui);
    static Rect inviteBox(const Ui& ui) { return {ui.width() * 0.5f - 330.0f, 112.0f, 660.0f, 128.0f}; }
    static Rect inviteButton(Rect box, bool yes) {
        return yes ? Rect{box.right() - 286.0f, box.y + 28.0f, 140.0f, 72.0f} : Rect{box.right() - 134.0f, box.y + 28.0f, 110.0f, 72.0f};
    }
    // A line to write in, and the keys for it. drawKeyboard is true when the last key was pressed.
    void textField(Ui& ui, const char* name, const char* hint, Rect rect, std::string* text, std::size_t most, bool secret);
    // words: with a key for spaces.
    bool drawKeyboard(Ui& ui, const char* last, bool words = false);
    void openChat();
    void drawSense(Ui& ui);
    void drawChat(Ui& ui);
    void stepTalk(float stepSeconds);
    // Below y, in lines that fit into this width. Returns where it ends.
    float paragraph(Ui& ui, const std::string& text, float x, float y, float width, float size, Color color, Align align);
    static std::string timeLeft(int64_t until);
    // In shop_screen.cpp.
    void drawShop(Ui& ui);
    void drawPrice(Ui& ui, int price, int diamonds, float right, float y, float size);
    void lookAt(const Prize& thing);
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
        Slot slot = Slot::kMain;  // of a weapon

        bool same(const BagTile& other) const {
            return kind == other.kind && loot == other.loot && item == other.item;
        }
    };
    std::vector<BagTile> bagTiles() const;
    void drawBackpack(Ui& ui);
    void drawBagDetails(Ui& ui, Rect rect, const BagTile& tile);
    void drawBagGrid(Ui& ui, Rect area, const std::vector<BagTile>& tiles);
    void useBagTile(const BagTile& tile);
    Slot scopeSlot(int kind) const;  // the gun that this scope would go on
    void drawGameData(Ui& ui, Rect box);
    void drawMessage(Ui& ui, Rect box, const std::vector<std::string>& lines);
    void drawToast(Ui& ui);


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
    float homeTime_ = 0.0f;  // since the home screen came
    float stepSeconds_ = 0.0f;
    float loadShown_ = 0.0f;
    int loadStep_ = 0;
    float matchLoad_ = 0.0f;
    int variety_ = 0;  // makes repeated sounds a little different

    Matchmaking matchmaking_;
    NetPlay net_;
    bool finding_ = false;      // asked the server for a match
    float searchTime_ = 0.0f;
    float lostTime_ = 0.0f;
    bool searchAgain_ = false;
    std::set<std::string> seen_;
    std::set<std::string, std::less<>> news_;
    float suggestIn_ = 0.0f;
    WorldMap world_;
    WorldMap waitingWorld_;
    Talk talk_;
    bool talkOn_ = false;
    std::string chatText_;
    bool chatAll_ = false;
    int homeDance_ = -1;  // the hero dances in the lobby
    float homeDanceTime_ = 0.0f;
    Match match_{world_, waitingWorld_};
    RankResult rankResult_;
    // What the server says about everybody in the team.
    struct TeamPoints {
        int slot = 0;
        int id = 0;
        int kills = 0;
        int before = -1;
        int after = -1;
    };
    std::vector<TeamPoints> teamPoints_;
    void drawTeamResult(Ui& ui, Rect box);
    int friendPage_ = 0;  // 0 friends, 1 the last match, 2 blocked
    void drawLastMatch(Ui& ui, Rect area);
    void drawBlocked(Ui& ui, Rect area);
    void personRow(Ui& ui, const Online::Person& p, Rect r, const std::string& note);
    // A button that wants a second touch. True after that one.
    bool sureButton(Ui& ui, const std::string& name, const char* text, Rect rect, float size);
    float rankTime_ = 0.0f;    // when its show began
    bool rankFlash_ = false;
    Screen afterRank_ = Screen::kLobby;
    int rankShown_ = 0;
    SeasonEnd seasonEnd_;
    float shopScroll_ = 0.0f;
    bool gemDraw_ = false;     // the Lucky Draw takes diamonds
    enum class LuckyPage { kDraw, kWheel, kBoxes };
    LuckyPage luckyPage_ = LuckyPage::kDraw;
    float wheelTurn_ = -1.0f;  // seconds since the wheel was pushed, below 0: it stands
    float wheelFrom_ = 0.0f;   // in turns
    float wheelTo_ = 0.0f;
    float wheelAt_ = 0.0f;
    int wheelTick_ = 0;
    int box_ = 0;              // the chosen box
    float asked_ = 0.0f;       // seconds to wait for an answer
    bool topUp_ = false;       // the shop shows the packs of diamonds

    Online online_;
    int accountId_ = 0;        // 0: a guest, everything stays on this phone
    std::string savePath_;
    std::string look_;         // what the server knows about the clothes
    std::string sentLook_;
    float lookTime_ = 0.0f;
    std::map<std::string, std::pair<int, int>> prices_;  // of the app and the download, without the server
    bool resultWaits_ = false; // the server has not counted the match yet
    Json report_;              // of a match that the server has not heard of
    int accountPage_ = 0;      // 0 log in, 1 new account, 2 my account
    std::string typedName_, typedPassword_, typedAgain_, typedFriend_;
    std::string* typing_ = nullptr;
    std::size_t typingMost_ = 0;
    bool capitals_ = false;
    bool signs_ = false;
    bool showPassword_ = false;
    std::string accountNote_;
    bool accountGood_ = false;
    std::string notice_;       // a message that must be read
    int invitedBy_ = 0;
    std::string inviter_;
    float inviteLeft_ = 0.0f;
    float friendScroll_ = 0.0f;
    float eventScroll_ = 0.0f;
    std::string orderCode_;    // the order that is shown
    std::string sure_;         // a button that must be pressed twice
    float sureLeft_ = 0.0f;
    bool wasMatch_ = false;
    bool ownLogo_ = true;      // false: the loading picture has one
    int reward_ = -1;          // coins of the last match, -1: not paid yet
    std::size_t editing_ = 1;  // the chosen control in the editor
    bool worldBuilt_ = false;
    std::string cannotLoad_;   // why the game cannot go on
    Wardrobe wardrobe_ = Wardrobe::kClosed;
    std::size_t item_ = 0;      // what is looked at on this page
    std::size_t finish_ = 0;
    std::size_t charm_ = 0;
    std::size_t gunSection_ = 0;
    int filter_ = 0;            // 0 all, then the qualities
    bool onlyMine_ = false;
    bool ornaments_ = false;
    bool sections_ = false;     // the list of sections is open
    bool newCards_ = false;     // the large pictures must be drawn again
    float listScroll_ = 0.0f;
    float cardScroll_ = 0.0f;
    LobbyScene::View view_;     // moves softly from page to page

    int slide_ = 0;
    float slideTime_ = 0.0f;
    float slideFrom_ = 0.0f;
    float slideDrag_ = 0.0f;

    std::vector<Win> wins_;     // what the last draw gave, while it is shown
    float luckyTime_ = 0.0f;
    bool luckyFlash_ = false;
    int draws_ = 0;
    Popup armoryBack_ = Popup::kNone;
    std::size_t armorySection_ = 0;
    int armoryGun_ = kDragonId;
    BagPage bagPage_ = BagPage::kBackpack;
    BagTab bagTab_ = BagTab::kAll;
    BagTile bagChosen_;
    Popup settingsBack_ = Popup::kNone;  // where the settings return to
    float panelOpen_ = 0.0f;
    QualityGovernor governor_;  // for automatic graphics
    int pacedFor_ = 0;
    float slashTime_ = 0.0f;
    float heroTurn_ = 0.0f;

    Content content_;
    bool contentOff_ = false;   // it stopped the app before
    // Files that the app does not start without. They are not inside the app: the first start gets them.
    std::vector<std::string> needed_;
    bool dataMissing_ = false;
    bool dataAllowed_ = false;  // also on mobile data
    float dataTime_ = 0.0f;     // seconds since the last try
    float dataWaited_ = 0.0f;   // seconds without a connection
    bool contentWaits_ = false; // new things wait until the lobby
    std::future<void> islands_;  // makes the ground and houses on another thread
    int matchStep_ = 0;
    int tries_ = 0;             // how often the app ended while it tried something
    bool mapOff_ = false;
    bool remakeWorld_ = false;
    DownloadStatus::State lastDownload_ = DownloadStatus::State::kIdle;
    float speedTime_ = 0.0f;
    // The new version of the app, see update_screen.cpp.
    AppUpdate app_;
    AppUpdate::State lastApp_ = AppUpdate::State::kNone;
    float appShown_ = 0.0f;  // of the bar, 0 to 1
    float appStateTime_ = 0.0f;
    float appSpeed_ = 0.0f;
    float appSpeedTime_ = 0.0f;
    int64_t appSpeedBytes_ = 0;
    std::string appStamp_ = "?";  // of the server
    bool appOffered_ = false;
    bool appReadyShown_ = false;
    bool appRests_ = false;  // paused for a match
    bool tooOld_ = false;    // for the game server
    int64_t speedBytes_ = 0;
    float bytesPerSecond_ = 0.0f;

    std::string toast_;
    float toastLeft_ = 0.0f;
    float fpsTime_ = 0.0f;
    int fpsFrames_ = 0;
    int fpsShown_ = 0;
};

}  // namespace totoyo
