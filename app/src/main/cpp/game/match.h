#pragma once

#include <array>
#include <cstdint>
#include <functional>
#include <string>
#include <vector>

#include "audio/sounds.h"
#include "game/airdrops.h"
#include "game/battle.h"
#include "game/bots.h"
#include "game/net_play.h"
#include "game/talk.h"
#include "render/scene_renderer.h"
#include "scenes/hero.h"
#include "scenes/hero_motion.h"
#include "scenes/thumbnails.h"
#include "scenes/doors.h"
#include "scenes/magic.h"
#include "scenes/vehicles.h"
#include "ui/control_layout.h"
#include "ui/match_controls.h"
#include "ui/ui.h"
#include "world/navigation.h"
#include "world/player.h"
#include "world/safe_zone.h"
#include "world/vehicle.h"
#include "world/world_map.h"
#include "world/world_view.h"

namespace totoyo {

// GPU models that only the match needs.
struct MatchModels {
    WorldView world;
    WorldView waiting;
    character::GltfCharacter haunted;  // the outside of the haunted house. Empty on maps without it.
    BattleModels battle;
    Thumbnails pictures;
    VehicleModels vehicles;
    DoorModels doors;
    SkyShip ship;
    MagicModels magic;
    // Bots share a few looks, each with a simple form for the distance.
    static constexpr std::size_t kLooks = 8;
    std::array<Hero, kLooks> fighters;
    std::array<Hero, kLooks> farFighters;
    std::array<Mesh, 3> walls;  // edge of the safe zone, 1 wide and 1 high: closing, the last ones, waiting

    // The look that is closest to these clothes.
    static std::size_t lookFor(const std::string& outfit);

    void build(const ModelOf& modelOf);
};

// A red "no" sign: none of the guns can use this.
void drawNoSign(UiRenderer& draw, float x, float y, float r);

// One match: waiting for players on a small island, the flight, the jump and the fight until
// only one team is left.
// Colors of the zone: they tell at once if it waits or closes.
struct ZoneColors {
    Color line;
    Color fill;
    std::size_t wall = 0;  // which mesh
};
constexpr Color kSafeColor = rgb(0x5CFFB0);  // where the next zone will be

class Match {
public:
    Match(const WorldMap& island, const WorldMap& waiting)
        : island_(island), waiting_(waiting), islandWays_(island), waitingWays_(waiting) {}

    enum class Phase { kWaiting, kPlaying };
    static constexpr float kWaitSeconds = 25.0f;

    // Begins on the waiting island.
    void start(uint32_t seed, int teamSize, BotLevel level);
    // The same with real players. net must live as long as the match.
    void startOnline(NetPlay* net);
    bool online() const { return net_ != nullptr; }
    // The connection is lost for good.
    void giveUp();
    // What the screen shows about the connection.
    void setConnection(int ping, bool open) { ping_ = ping; open_ = open; }
    // More time on the waiting island, for tests.
    void holdWaiting(float seconds = 1000.0f) { waitLeft_ = seconds; }
    float lean() const { return lean_; }
    bool bombInHand() const { return bombOn_; }
    float bombPower() const { return bombPower_; }
    bool runLocked() const { return controls_.runLocked(); }
    // Ends the waiting: everybody is in the plane.
    void beginFlight();
    // events may come from many fingers. With active off the world stands still behind a menu.
    void update(Ui& ui, const std::vector<PointerEvent>& events, float unitsPerPixel, bool active,
                float lookSpeed, float stepSeconds);
    void draw(SceneRenderer& renderer, const MatchModels& models, const Hero& hero, float aspect,
              float seconds, std::size_t sky, GLuint skyTexture, bool lens = false) const;
    // Through the scope: a second picture, only as large as the lens. It is drawn before the other one.
    // x1 is an open sight. From x2 on the enlarged world is a picture of its own in the glass.
    bool lensOpen() const { return lensOpen_ > 0.0f && scoped() && !eliminated_ && sightZoom() > 1.5f; }
    float lensRadius() const;
    void setLensPicture(GLuint picture) { lensPicture_ = picture; }
    // Parts of the normal speed: free, aiming without scope, x1 and x2, x3, x4 and x5, x6 to x8.
    void setSense(const std::array<float, 6>& sense) { sense_ = sense; }
    // Distance of the camera, 1 is normal, and how wide it sees, in degrees.
    void setView(float far, float wide) { viewFar_ = far; viewWide_ = wide; }
    // renderer is the one that has just drawn the world.
    void drawControls(Ui& ui, const SceneRenderer& renderer, const MatchModels& models) const;
    // Puts something from the bag on the ground.
    void drop(Loot loot, int amount);
    // Look of the backpack, a place in kPacks.
    void setPackDesign(std::size_t design) { packDesign_ = design; }
    // The rifle that the player has after the jump.
    void setStartGun(int gun) { startGun_ = gun; }
    void setSkins(const Skins& skins) { skins_ = skins; }
    // Look of the way down, a place in kDrops.
    void setDropStyle(std::size_t style) { dropStyle_ = style; }
    // How the hero changes magazines, a place in kReloadNames.
    void setReloadStyle(int style) { reloadStyle_ = style; }
    // The view helps to aim: 0 nothing, 1 and 2 take over 10 or 20 percent of the way to an enemy near the middle.
    void setAimHelp(int level) { aimHelp_ = level; }
    // Useful things come into the bag by themselves.
    void setSmartPick(bool on) { smartPick_ = on; }
    // How full the bag looks now, 0 to 1. It follows the real value softly.
    float bagShown() const { return bagShown_; }
    // A bar from 0 to 100 percent, red when nothing more fits.
    void drawBagBar(Ui& ui, Rect bar, float textSize, float opacity) const;
    // Messages and voices. talk must live as long as the match.
    void setTalk(Talk* talk) { talk_ = talk; }
    bool wantsChat() const { return controls_.pressed(MatchButton::kChat); }
    int teamSize() const { return teamSize_; }
    // How loud each slot is at the place of the camera.
    std::array<Talk::Ear, NetPlay::kSlots> ears() const;
    // style: a place in kDances. The dance goes on until the player moves.
    void dance(int style);
    void stopDance();
    int dancing() const { return dance_; }
    // How loud the music of the dancers is here.
    float danceMusic(Sound music) const;
    void setControls(const ControlLayout& layout) { layout_ = layout; }
    void drawMap(Ui& ui, Rect rect, const MatchModels& models) const;
    // Touches and buttons of the large map. Returns true when it should close.
    bool useMap(Ui& ui, Rect rect);

    // Everybody of the team can set one target.
    static constexpr std::size_t kMarks = 4;
    struct Mark {
        bool on = false;
        Vec3 place;
        float since = 0.0f;
    };
    const Mark& target() const;
    const std::array<Mark, kMarks>& marks() const { return marks_; }
    void setTarget(float x, float z);
    void clearTarget();
    // A house that can be reached. In the air the hero flies there by itself.
    void randomTarget();
    bool fliesAlone() const { return autoFly_; }
    void flyAlone(bool on) {
        autoFly_ = on;
        if (on) {
            follow(-1);
        }
    }
    // Drops together with this friend: jumps, flies and lands where he does. The stick or a second touch ends it.
    void follow(int fighter);
    int follows() const { return follow_; }  // a fighter, or -1

    bool wantsPause() const { return controls_.pressed(MatchButton::kPause); }
    bool wantsMap() const { return controls_.pressed(MatchButton::kMap); }
    bool wantsBag() const { return controls_.pressed(MatchButton::kBag); }
    Phase phase() const { return phase_; }
    const SafeZone& zone() const { return zone_; }
    Bots& bots() { return bots_; }
    const Bots& bots() const { return bots_; }
    // The match is over for the player: won or eliminated.
    bool finished() const { return won_ || eliminated_; }
    // Also when the friends have won after the player was out.
    bool won() const { return won_ || teamWon_; }
    // Friends of the team still fight, so nothing is decided for the player.
    bool teamFights() const;
    // The place of the team is known: only then points are given.
    bool settled() const { return won_ || (eliminated_ && outcome_); }
    // The result was shown.
    void toldResult() { told_ = true; }
    // After the player is out the camera goes to a friend, once. True if it did.
    bool watchFriends();
    // Lies on the ground and waits for help.
    bool knocked() const { return knock_.on; }
    const Knock& knock(int fighter) const { return fighter == 0 ? knock_ : bots_.list()[static_cast<std::size_t>(fighter - 1)].knock; }
    // The friend who is helped by the player now, or -1.
    int helps() const;
    struct Mate {
        int fighter = 0;
        int slot = 0;
        std::string name;
        int kills = 0;
        bool alive = false;
        bool human = false;
    };
    // The own team, the player first.
    std::vector<Mate> team() const;
    float sinceFinished() const { return sinceFinished_; }
    int rank() const { return eliminated_ && !outcome_ ? std::max(2, teamsAlive()) : rank_; }
    int kills() const { return kills_; }
    float secondsPlayed() const { return played_; }
    int teamsAlive() const { return bots_.teamsAlive(!eliminated_); }
    int teamsAtStart() const { return teamsAtStart_; }
    int fightersAlive() const { return bots_.alive() + (eliminated_ ? 0 : 1); }
    // Name of who ended the match for the player. Empty for the zone or a fall.
    const std::string& endedBy() const { return endedBy_; }
    // Who did it, and how it was at that moment.
    struct Ender {
        int fighter = 0;  // 0: nobody
        std::string name;
        int gun = 0;
        bool grenade = false;
        bool vehicle = false;
        bool head = false;
        float far = 0.0f;
        float health = 0.0f;
        int kills = 0;
    };
    const Ender& ender() const { return ender_; }
    // After a knockout the player can watch the others, first the one who did it.
    bool canWatch() const;
    void watch();
    void watchNext(int step);
    void stopWatching();
    bool watching() const { return watched_ > 0; }
    const Bot* watched() const;
    // True from the moment the player has no health left.
    bool eliminated() const { return eliminated_; }

    const Battle& battle() const { return battle_; }
    Battle& battle() { return battle_; }
    // What was heard in the last update.
    const std::vector<SoundCue>& cues() const { return cues_; }
    // How loud something at a place is, from 0 to 1, and from which side it comes: -1 left, 1 right.
    void hear(Vec3 place, float reach, float* volume, float* side) const;
    // Sounds that go on: air rushing by and the plane, from 0 to 1.
    float windVolume() const;
    float natureVolume() const;
    float riverVolume() const;
    bool onBoat() const { return driving() != nullptr && driving()->kind() == Vehicle::Kind::kBoat; }
    int nearDoor() const { return nearDoor_; }
    int nearVehicle() const { return nearVehicle_; }
    float planeVolume() const { return player_.travel() == Travel::kPlane ? 1.0f : 0.0f; }

    // The vehicle that the player drives, or none.
    const Vehicle* driving() const { return driving_ < 0 ? nullptr : &vehicles_[static_cast<std::size_t>(driving_)]; }
    std::vector<Vehicle>& vehicles() { return vehicles_; }
    Airdrops& airdrops() { return airdrops_; }
    // Marks on the compass for enemies who shoot or run.
    std::size_t compassMarks() const;
    // Volume and pitch of the engine.
    float engineVolume() const;
    float enginePitch() const;
    // Looks through a scope right now.
    bool scoped() const;
    // Enemies that the radar showed in the last seconds.
    std::size_t radarMarks() const { return blips_.size(); }

    const Player& player() const { return player_; }
    // For tests and later for bots and respawns.
    Player& player() { return player_; }
    void lookTo(float yaw, float pitch) { yaw_ = yaw; pitch_ = pitch; }
    float yaw() const { return yaw_; }
    float pitch() const { return pitch_; }
    // Where shots start to look from: the glass while a scope is used.
    Vec3 eye() const { return scoped() ? lens_.eye : camera_.eye; }

private:
    struct Mote {
        enum class Kind { kStar, kPlus, kWave };
        Kind kind = Kind::kStar;
        std::size_t style = 0;
        Vec3 place;
        Vec3 velocity;
        float size = 0.1f;
        float age = 0.0f;
        float life = 1.0f;
        float turn = 0.0f;
    };
    struct Farewell {
        int fighter = 0;
        Vec3 place;
        float turn = 0.0f;
        Vec3 color;
        float age = 0.0f;
        float gone = 0.0f;  // 0 to 1 when the box is empty
        bool empty = false;
        bool landed = false;
    };
    struct Feed {
        std::string by;
        std::string victim;
        Icon icon = Icon::kRifle;
        int mine = 0;  // 1 the player did it, 2 it was done to the player
        float age = 0.0f;
        bool head = false;
    };

    // Somebody that the radar has found.
    struct Blip {
        Vec3 place;
        bool shot = false;
        float age = 0.0f;
    };

    void begin(uint32_t seed, NetPlay* net);
    enum class Panel { kNone, kDance, kMic, kListen };
    bool mayDance() const;
    void tellDance(int fighter, int amount);
    void updateDances(float stepSeconds);
    void drawDances(SceneRenderer& renderer) const;
    void addTalkButtons(const Ui& ui, std::vector<MatchControls::Button>* buttons) const;
    MatchControls::Button talkPlace(const Ui& ui, MatchButton id) const;
    Rect rangeBox(const Ui& ui, std::size_t i) const;
    void pressTalkButtons();
    void drawTalk(Ui& ui) const;
    void setOwners();
    void netDown(int fighter, int by, int gun, int flags);
    void sendHit(const Hit& hit);
    void takeHit(const Hit& hit, float part);
    // Damage for a fighter of this phone that is no player. by: a fighter, -1 nobody, -2 the zone.
    void harm(int fighter, float damage, int by, int gun, int flags);
    Knock& knockOf(int fighter) { return fighter == 0 ? knock_ : bots_.list()[static_cast<std::size_t>(fighter - 1)].knock; }
    Inventory& bagOf(int fighter) { return fighter == 0 ? battle_.bag() : bots_.list()[static_cast<std::size_t>(fighter - 1)].bag; }
    const Player& bodyOf(int fighter) const { return fighter == 0 ? player_ : bots_.list()[static_cast<std::size_t>(fighter - 1)].body; }
    int teamOf(int fighter) const { return fighter == 0 ? 0 : bots_.list()[static_cast<std::size_t>(fighter - 1)].team; }
    bool stands(int fighter) const;
    bool lies(int fighter) const;
    bool owned(int fighter) const { return net_ == nullptr || net_->owns(fighter); }
    bool friendStands(int fighter) const;
    bool mayKnock(int fighter) const;
    void knockDown(int fighter, int by, int gun, int flags, bool tell);
    void standUp(int fighter, int helper);
    // Out for good. tell: the others do not know it yet.
    void fallOut(int fighter, int by, int gun, int flags, bool tell);
    void playerOut(int by, int gun, int flags, bool tell);
    void fellTogether();
    bool canHelp(int fighter, int by) const;
    void askHelp(int fighter, int by, bool on);
    void updateKnocks(float stepSeconds);
    void updateRescue();
    void updateOutcome();
    void takeKnock(const NetEvent& e);
    void refreshKnocks();
    std::string blameOf(int by) const;
    void drawKnocked(Ui& ui) const;
    void drawHelping(Ui& ui) const;
    static Icon iconFor(int gun, bool grenade, bool vehicle);
    void happened(const NetEvent& event);
    void updateNet(float stepSeconds);
    void refreshSeats();
    NetRecord recordOf(int fighter) const;
    void sendNet(float stepSeconds);
    bool drivenByOther(std::size_t vehicle) const;
    float worldSteps();
    void drawConnection(Ui& ui) const;
    void drawWaiting(Ui& ui) const;
    void drawKnockout(Ui& ui) const;
    void countKnockout(const std::string& victim, bool head);

    void parkVehicles();
    void closeDoors();
    void updateDoors(float stepSeconds);
    // Opens, closes or breaks one leaf. tell: this phone decided it, the others have to know.
    void changeDoor(std::size_t door, DoorState state, Vec3 way, bool tell);
    void useDoor();
    void enter(std::size_t vehicle);
    void getOut();
    void updateVehicles(float stepSeconds);
    void updateRadar(float stepSeconds);
    void updateAirdrops(float stepSeconds);
    void updateNoises(float stepSeconds);
    void drawAirdrops(SceneRenderer& renderer, const MatchModels& models, bool solid) const;
    void drawNoises(Ui& ui) const;
    void drawDropMarks(Ui& ui, const SceneRenderer& renderer) const;
    // Weapons can be used: on the ground, and one of them while swimming.
    bool armsFree() const;
    void drawScope(Ui& ui) const;
    void drawSights(Ui& ui) const;
    void drawSpeed(Ui& ui) const;
    void drawRadar(Ui& ui, float x, float y, float radius, float reach) const;
    // Of the picture that is drawn now.
    float zoom() const;
    float sightZoom() const;
    const Camera& drawnFrom() const { return throughLens_ ? lens_ : camera_; }
    Rect sightBox(const Ui& ui, int sight) const;
    float random();
    const WorldMap& here() const { return phase_ == Phase::kWaiting ? waiting_ : island_; }
    Bots::Scene scene();
    void updateFighters(float stepSeconds);
    void applyHits();
    void updateZone(float stepSeconds);
    void updateMotes(float stepSeconds);
    void trail(const Player& body, std::size_t style, Travel before, float amount, float stepSeconds);
    void burst(Vec3 place, std::size_t style, int count, float speed);
    void finish(bool won);
    void updateCamera(float stepSeconds);
    // Whose eyes the camera follows.
    const Player& seen() const { return watching() ? watched()->body : player_; }
    bool decided() const;
    bool mayWatch(int fighter) const;
    void goWatching(int fighter);
    void rememberEnder(int by, const Hit& hit);
    void updateWatching(float stepSeconds);
    void updateWatchCamera(float stepSeconds);
    static std::vector<MatchControls::Button> watchButtons(const Ui& ui);
    void drawWatching(Ui& ui, const MatchModels& models) const;
    void drawEnder(Ui& ui) const;
    void drawShotLights(SceneRenderer& renderer) const;
    void drawPetals(SceneRenderer& renderer) const;
    void drawFighters(SceneRenderer& renderer, const MatchModels& models, float seconds) const;
    void drawMotes(SceneRenderer& renderer) const;
    // The sword of light that carries a player down.
    void drawSword(SceneRenderer& renderer, const MatchModels& models, const Player& body, std::size_t look, float seconds, bool light) const;
    // Somebody was knocked out: the body flies away as light and a box with the things stays.
    void sayFarewell(int fighter, Vec3 place, float heading, Color color);
    void updateFarewells(float stepSeconds);
    void drawFarewells(SceneRenderer& renderer, const MatchModels& models, bool light) const;
    void drawComet(SceneRenderer& renderer, const Player& body, std::size_t style,
                   float seconds) const;
    void drawZone(SceneRenderer& renderer, const MatchModels& models, float seconds) const;
    ZoneColors zoneColors() const;
    void shadeOutside(UiRenderer& draw, Point2 middle, Point2 zone, float radius, const std::function<float(float)>& edge) const;
    std::size_t ownMark() const;
    Color markColor(std::size_t i) const;
    float mapReach() const;
    float glideReach() const;
    bool mayTarget() const;
    bool mayFly() const;
    void tellTarget();
    void takeTarget(const NetEvent& e);
    void flyToTarget(PlayerInput* input);
    void steerTo(Vec3 to, PlayerInput* input);
    // The way down with a friend, see match_follow.cpp.
    bool mayFollow() const;
    std::vector<int> followable() const;
    bool followsMe(int fighter) const;
    void breakCircle();
    void tellFollow();
    void takeFollow(const NetEvent& e);
    void flyWithFriend(PlayerInput* input);
    static Rect followRow(Ui& ui, std::size_t i);
    void drawFollow(Ui& ui) const;
    void updateTargets();
    void drawTargets(SceneRenderer& renderer) const;
    void drawTargetSigns(Ui& ui, const SceneRenderer& renderer) const;
    void drawMapTargets(Ui& ui, const std::function<Point2(float, float)>& on, const std::function<bool(Point2)>& inside, float size) const;
    static float compassHalf(const Ui& ui);
    void drawStatus(Ui& ui) const;
    void drawFeed(Ui& ui) const;
    void drawTeam(Ui& ui, const SceneRenderer& renderer) const;
    void drawTeamList(Ui& ui) const;
    void drawRunLock(Ui& ui) const;
    void drawBombPower(Ui& ui) const;
    void hearSteps();
    std::string nameOf(int fighter) const;
    void updateBattle(float stepSeconds);
    bool onFeet() const;
    Mat4 playerPlace() const;
    Mat4 waitingShip() const;
    bool canJumpOut() const;
    void drawCrosshair(Ui& ui) const;
    void drawGunCross(Ui& ui, float x, float y) const;
    void drawHits(Ui& ui, const SceneRenderer& renderer) const;
    void drawWeapons(Ui& ui, const Thumbnails& pictures) const;
    void drawNearby(Ui& ui, const Thumbnails& pictures) const;
    void drawHealth(Ui& ui) const;
    void drawCompass(Ui& ui) const;
    void drawMiniMap(Ui& ui, GLuint mapPicture) const;

    NetPlay* net_ = nullptr;  // none: a match against bots only
    double worldClock_ = 0.0;
    Talk* talk_ = nullptr;
    Panel panel_ = Panel::kNone;
    float panelTime_ = 0.0f;
    int dance_ = -1;           // a place in kDances
    float danceTime_ = 0.0f;
    float danceTell_ = 0.0f;   // seconds until the others hear of it again
    float danceYaw_ = 0.0f;    // where the player looked before
    float dancePitch_ = 0.0f;
    bool danceLook_ = false;   // a finger moved the camera
    bool joined_ = false;      // friends nearby have seen it
    bool standUp_ = false;
    float sendIn_ = 0.0f;
    int sent_ = 0;
    bool winner_ = false;
    int countdown_ = 0;       // the last second that was heard
    float sinceKill_ = 100.0f;
    std::string lastVictim_;
    bool lastKillHead_ = false;
    int ping_ = 0;
    bool open_ = true;
    int teamSize_ = 1;
    BotLevel level_ = BotLevel::kNormal;
    struct NetCar {
        double time = -1e9;
        Vec3 place;
        float heading = 0.0f;
        float speed = 0.0f;
        float steer = 0.0f;
    };
    std::vector<NetCar> netCars_;

    const WorldMap& island_;
    const WorldMap& waiting_;
    Navigation islandWays_;
    Navigation waitingWays_;
    Phase phase_ = Phase::kWaiting;
    Bots bots_;
    SafeZone zone_;
    std::array<Mark, kMarks> marks_{};
    bool autoFly_ = false;  // on the way to the target without the player
    int follow_ = -1;       // the friend who shows the way down
    std::array<int, 4> followed_{-1, -1, -1, -1};  // whom the others of the team follow: by the place in the team, a slot or -1
    uint32_t luck_ = 1;
    ControlLayout layout_;
    std::vector<Mote> motes_;
    std::vector<Farewell> farewells_;
    std::vector<uint8_t> wasAlive_;
    float boxesIn_ = 0.0f;  // until the boxes are looked at again
    std::vector<Feed> feed_;
    uint32_t seed_ = 1;
    uint32_t state_ = 1;
    float waitLeft_ = 0.0f;
    float flash_ = 0.0f;       // white light when the scene changes
    float played_ = 0.0f;
    float sinceFinished_ = 0.0f;
    float outside_ = 0.0f;     // seconds outside of the zone
    float shownHealth_ = Inventory::kFullHealth;
    float gain_ = 0.0f;        // health that was just added
    float sinceGain_ = 10.0f;
    float lean_ = 0.0f;
    int leanTo_ = 0;
    int kills_ = 0;
    int rank_ = 0;
    int teamsAtStart_ = 32;
    bool won_ = false;
    bool teamWon_ = false;
    bool outcome_ = false;      // the place of the team is known
    bool told_ = false;
    bool watchedOnce_ = false;
    Knock knock_;
    int helpTarget_ = -1;       // a friend on the ground within reach
    float helpAsked_ = 0.0f;
    bool helpCrouch_ = false;   // went down only to help
    bool lastKillDown_ = false; // knocked down, not out
    bool inZone_ = true;
    std::string endedBy_;
    std::vector<Travel> botTravel_;
    std::size_t dropStyle_ = 0;
    int reloadStyle_ = 0;
    void helpAim(float stepSeconds);
    int aimHelp_ = 0;
    float helpYaw_ = 0.0f;    // how far the help has turned the view
    float helpPitch_ = 0.0f;
    bool smartPick_ = false;
    float bagShown_ = 0.0f;
    float bagPulse_ = 0.0f;   // 1 when something new came in
    std::vector<Vehicle> vehicles_;
    int driving_ = -1;
    int nearVehicle_ = -1;
    int nearDoor_ = -1;
    std::vector<float> doorTurn_;    // 0 closed, 1 open
    std::vector<float> doorHealth_;
    std::vector<uint32_t> doorsFound_;
    float foamIn_ = 0.0f;
    float sinceLook_ = 10.0f;  // seconds since the finger moved the camera
    std::array<float, Bots::kCount + 1> runOver_{};
    // What was heard of each bot.
    struct Noise {
        Vec3 place;
        float shot = 10.0f;  // seconds since then
        float step = 10.0f;
    };
    static constexpr float kNoiseSeconds = 1.5f;
    std::array<Noise, Bots::kCount> noises_{};
    Airdrops airdrops_;
    std::string news_;
    int startGun_ = kDragonId;
    bool started_ = true;  // it was given
    float newsShown_ = 0.0f;
    float shownY_ = 0.0f;      // height of the feet without the bumps of steps and stones
    float shownRise_ = 0.0f;
    std::vector<Blip> blips_;
    float radarTurn_ = 0.0f;
    Vec3 lag_;                 // the camera follows a little behind the movement
    float dip_ = 0.0f;         // of the camera after a landing
    Player player_;
    HeroMotion motion_;
    HeroPose pose_;
    MatchControls controls_;
    Battle battle_;
    std::vector<SoundCue> cues_;
    Camera camera_;
    Camera lens_;              // the eye at the scope
    float lensOpen_ = 0.0f;
    Point2 lensSwing_;         // how far the scope is behind the eye while it turns
    float lensYaw_ = 0.0f;
    float lensPitch_ = 0.0f;
    void drawOwnGun(SceneRenderer& renderer, const MatchModels& models) const;
    mutable bool throughLens_ = false;
    GLuint lensPicture_ = 0;
    std::array<float, 6> sense_{1.0f, 1.0f, 1.0f, 1.0f, 1.0f, 1.0f};
    float viewFar_ = 1.0f;
    float viewWide_ = 58.0f;
    float yaw_ = 0.0f;
    float pitch_ = -0.1f;
    float cameraReach_ = 4.0f;
    float pivotHeight_ = 1.5f;
    float aim_ = 0.0f;        // 0 to 1 while the camera moves to the weapon
    float sinceShot_ = 10.0f;
    float climbed_ = 0.0f;  // how far shots have lifted the view
    float jolt_ = 0.0f;     // the picture after a strong shot
    int stepsHeard_ = 0;
    std::size_t packDesign_ = 0;
    Skins skins_;
    Travel lastTravel_ = Travel::kPlane;
    bool aimOn_ = false;
    bool throwing_ = false;
    bool bombOn_ = false;      // a grenade is in the hand, fire throws it
    float bombPower_ = 0.0f;   // grows while the finger stays on the fire button
    float shake_ = 0.0f;       // of the camera after an explosion
    std::vector<int> botSteps_;
    bool tired_ = false;
    bool eliminated_ = false;
    Ender ender_;
    int watched_ = 0;           // a fighter, 0: nobody
    float watchedDown_ = 0.0f;  // seconds since the watched one was knocked out
    float watchYaw_ = 0.0f;
    float orbit_ = 0.0f;        // how far a finger has turned the camera away
    float ending_ = 0.0f;
    bool overForAll_ = false;   // the server has named a winner
    float repeatDown_ = 0.0f;   // until the next "is out" is said again
    int repeatAt_ = 0;
    bool sprintOn_ = false;
    bool cameraNew_ = true;
    std::string placeName_;
    float placeShown_ = 0.0f;
};

}  // namespace totoyo
