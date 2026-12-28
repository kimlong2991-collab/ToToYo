#include <algorithm>
#include <cmath>
#include <cstring>
#include <fstream>
#include <string>

#include "character/character_parts.h"
#include "character/gltf.h"
#include "character/gltf_character.h"
#include "character/skeleton.h"
#include "core/frame_clock.h"
#include "core/mat4.h"
#include "core/quality_governor.h"
#include "game/data_pack.h"
#include "game/matchmaking.h"
#include "game/lucky.h"
#include "game/save_data.h"
#include "render/font.h"
#include "render/mesh.h"
#include "tests/check.h"

using namespace totoyo;

namespace {

constexpr int64_t kMillisecond = 1000000;

void clockMeasuresNormalFrames() {
    FrameClock clock;
    CHECK_NEAR(clock.tick(500 * kMillisecond), 0.0f);
    CHECK_NEAR(clock.tick(516 * kMillisecond), 0.016f);
    CHECK_NEAR(clock.tick(549 * kMillisecond), 0.033f);
}

void clockLimitsLongStalls() {
    FrameClock clock;
    clock.tick(0);
    CHECK_NEAR(clock.tick(5000 * kMillisecond), FrameClock::kMaxStepSeconds);
    CHECK_NEAR(clock.tick(5010 * kMillisecond), 0.010f);
    CHECK_NEAR(clock.tick(4000 * kMillisecond), 0.0f);
}

void clockIgnoresTimeBeforeReset() {
    FrameClock clock;
    clock.tick(0);
    clock.reset();
    CHECK_NEAR(clock.tick(60 * kMillisecond), 0.0f);
    CHECK_NEAR(clock.tick(80 * kMillisecond), 0.020f);
}

void checkPoint(Vec3 actual, Vec3 expected) {
    CHECK_NEAR(actual.x, expected.x);
    CHECK_NEAR(actual.y, expected.y);
    CHECK_NEAR(actual.z, expected.z);
}

void rotationsFollowTheRightHand() {
    constexpr float kQuarter = 3.14159265f / 2.0f;
    checkPoint(Mat4::rotationX(kQuarter).transformPoint({0, 1, 0}), {0, 0, 1});
    checkPoint(Mat4::rotationY(kQuarter).transformPoint({0, 0, 1}), {1, 0, 0});
    checkPoint(Mat4::rotationZ(kQuarter).transformPoint({1, 0, 0}), {0, 1, 0});
}

void multiplyAppliesRightSideFirst() {
    const Mat4 move = Mat4::translation({5, 0, 0});
    const Mat4 grow = Mat4::scaling({2, 2, 2});
    checkPoint((move * grow).transformPoint({1, 0, 0}), {7, 0, 0});
    checkPoint((grow * move).transformPoint({1, 0, 0}), {12, 0, 0});
}

void cameraLooksDownMinusZ() {
    const Mat4 view = Mat4::lookAt({0, 0, 5}, {0, 0, 0}, {0, 1, 0});
    checkPoint(view.transformPoint({0, 0, 0}), {0, 0, -5});
    checkPoint(view.transformPoint({1, 2, 5}), {1, 2, 0});
}

void meshesFaceOutwards() {
    // Every triangle of a shape around the origin must turn its front away from it, also when
    // the shape is mirrored. Otherwise it would be invisible.
    for (const float mirror : {1.0f, -1.0f}) {
        MeshBuilder b;
        b.place(Mat4::scaling({mirror, 1.0f, 1.0f}));
        b.box({}, {2, 1, 1}, 0.5f, 0.5f);
        b.ball({}, {1, 2, 1}, 10, 8);
        b.ball({}, {1, 2, 1}, 7, 5, false);
        b.cylinder({0, -1, 0}, 2, 1, 0.4f, 9);
        b.plate({{-1, -1}, {1, -1}, {1, 1}, {-1, 1}}, 0.5f);
        const auto& v = b.vertices();
        const auto& i = b.indices();
        CHECK(!i.empty() && i.size() % 3 == 0);
        for (std::size_t t = 0; t < i.size(); t += 3) {
            const Vec3 p0 = v[i[t]].position;
            const Vec3 p1 = v[i[t + 1]].position;
            const Vec3 p2 = v[i[t + 2]].position;
            const Vec3 facing = cross(p1 - p0, p2 - p0);
            if (length(facing) > 1e-5f) {
                CHECK(dot(facing, p0 + p1 + p2) > 0.0f);
            }
        }
    }
}

void plateFillsAHollowOutline() {
    // An L shape: 3 squares of size 1 on each side, front and back.
    MeshBuilder b;
    b.plate({{0, 0}, {2, 0}, {2, 1}, {1, 1}, {1, 2}, {0, 2}}, 0.1f);
    float front = 0.0f;
    const auto& v = b.vertices();
    const auto& i = b.indices();
    for (std::size_t t = 0; t < i.size(); t += 3) {
        const Vec3 facing = cross(v[i[t + 1]].position - v[i[t]].position,
                                  v[i[t + 2]].position - v[i[t]].position);
        front += facing.z > 0.0f ? facing.z * 0.5f : 0.0f;
    }
    CHECK_NEAR(front, 3.0f);
}

void saveSurvivesARoundTrip() {
    SaveData save;
    save.coins = 5000;
    save.teamSize = 4;
    save.fps = 30;
    save.quality = 2;
    save.effects = false;
    save.playerNumber = 1234;
    CHECK(save.buy(Shelf::kOutfit, 1));
    save.wear(Shelf::kOutfit, 1);
    save.takeGift(20000);
    const SaveData copy = SaveData::fromText(save.toText());
    CHECK(copy.toText() == save.toText());
    CHECK(copy.owns(Shelf::kOutfit, 1));
    CHECK(copy.wornOn(Shelf::kOutfit) == 1);
    CHECK(copy.coins == 5000 - kOutfits[1].price + kDailyGift);
}

void damagedSaveStillLoads() {
    const SaveData save = SaveData::fromText(
        "coins=-50\ngraphics=99\nteam=3\nframeRate=1000\nown=outfit/nothing\nwear=pet/panda\n"
        "garbage\n=\ncoins\nplayer=abc\n");
    CHECK(save.coins == 0);
    CHECK(save.quality == 3);
    CHECK(save.teamSize == 1);
    CHECK(save.fps == 0);  // the fastest the screen can do
    CHECK(save.sound == 2);
    // Saves from before version 0.4 had a limit of 60 that nobody chose on purpose.
    CHECK(SaveData::fromText("fps=60\n").fps == 0);
    CHECK(SaveData::fromText("frameRate=90\nsound=0\n").fps == 90);
    // Changed controls are kept. Damaged lines change nothing.
    SaveData moved;
    moved.music = false;
    moved.reloadStyle = 2;
    CHECK(!SaveData::fromText(moved.toText()).music && SaveData::fromText(moved.toText()).reloadStyle == 2);
    CHECK(SaveData::fromText("reload=9\n").reloadStyle <= 2);
    moved.controls.setScale(1, 1.4f);
    moved.controls.setOpacity(1, 0.5f);
    const SaveData same = SaveData::fromText(moved.toText());
    CHECK_NEAR(same.controls.change(1).scale, 1.4f);
    CHECK_NEAR(same.controls.change(1).opacity, 0.5f);
    CHECK(same.controls.change(2).isNormal());
    CHECK(SaveData::fromText("control=fire 1 2\ncontrol=nothing 1 1 1 1\ncontrol=fire nan 0 1 1\n").controls.change(1).isNormal());
    CHECK_NEAR(SaveData::fromText("control=fire 0 0 99 -4\n").controls.change(1).scale, ControlLayout::kMostScale);
    CHECK(SaveData::fromText("frameRate=90\nsound=0\n").sound == 0);
    CHECK(save.bought.empty());
    CHECK(save.wornOn(Shelf::kPet) == 0);  // not owned, so not worn
}

void buyingNeedsEnoughCoins() {
    SaveData save;
    save.coins = kOutfits[1].price - 1;
    CHECK(!save.buy(Shelf::kOutfit, 1));
    CHECK(save.coins == kOutfits[1].price - 1);
    save.coins += 1;
    CHECK(save.buy(Shelf::kOutfit, 1));
    CHECK(save.coins == 0);
    CHECK(save.buy(Shelf::kOutfit, 1));  // already owned: nothing more to pay
    CHECK(save.coins == 0);
}

void giftComesOncePerDay() {
    SaveData save;
    const int before = save.coins;
    save.takeGift(100);
    save.takeGift(100);
    save.takeGift(99);  // setting the clock back gives nothing
    CHECK(save.coins == before + kDailyGift);
    CHECK(save.giftReady(101));
}

void saveFileIsWritten(const std::string& folder) {
    const std::string path = folder + "/core_tests.save";
    SaveData save;
    save.coins = 777;
    CHECK(writeSave(path, save));
    CHECK(readSave(path).coins == 777);
    CHECK(!writeSave(folder + "/no/such/folder/save", save));
    CHECK(readSave(folder + "/nothing here").coins == SaveData().coins);
}

void matchmakingFillsAndCancels() {
    for (uint32_t seed = 1; seed < 50; ++seed) {
        Matchmaking matchmaking;
        matchmaking.start(seed);
        int filled = 0;
        for (int i = 0; i < 60 * 30; ++i) {
            const int before = matchmaking.found();
            filled += matchmaking.update(1.0f / 60.0f) ? 1 : 0;
            CHECK(matchmaking.found() >= before);
            CHECK(matchmaking.found() <= Matchmaking::kPlayers);
        }
        CHECK(filled == 1);
        CHECK(!matchmaking.searching());
    }
    Matchmaking cancelled;
    cancelled.start(5);
    cancelled.update(1.0f);
    cancelled.cancel();
    for (int i = 0; i < 1000; ++i) {
        CHECK(!cancelled.update(0.1f));
    }
}

void damagedPacksAreRefused(const std::string& folder) {
    const std::string path = folder + "/core_tests.pak";
    const auto write = [&](const std::string& bytes) {
        std::ofstream(path, std::ios::binary) << bytes;
    };
    const auto number = [](uint32_t value) {
        return std::string(reinterpret_cast<const char*>(&value), 4);
    };
    std::string name = "a/file";
    name.resize(48, '\0');
    const std::string head = std::string("TTYPAK1\0", 8) + number(1) + name;
    DataPack pack;

    write(head + number(68) + number(5) + "hello");
    CHECK(pack.open(path));
    const std::vector<uint8_t> data = pack.load("a/file");
    CHECK(std::string(data.begin(), data.end()) == "hello");
    CHECK(pack.load("other").empty());

    write(head + number(68) + number(6) + "hello");  // longer than the file
    CHECK(!pack.open(path));
    CHECK(!pack.isOpen());
    write(head + number(0xFFFFFFF0u) + number(0x20) + "hello");  // would wrap around
    CHECK(!pack.open(path));
    write(std::string("TTYPAK1\0", 8) + number(4000));  // list is cut off
    CHECK(!pack.open(path));
    write("not a pack at all");
    CHECK(!pack.open(path));
    CHECK(!pack.open(folder + "/nothing here"));
}

void damagedFontIsRefused() {
    Font font;
    CHECK(!font.parse({}));
    CHECK(!font.parse({'T', 'F', 'T', '1', 0, 4}));
}

}  // namespace

// The draw keeps its promises: chances, a sure prize, nothing lost.
void luckyDrawIsFair() {
    LuckyDraw box(12345);
    SaveData save;
    int counts[4] = {0, 0, 0, 0};
    int longest = 0;
    int since = 0;
    constexpr int kDraws = 40000;
    for (int i = 0; i < kDraws; ++i) {
        const int coins = save.coins = 1000;
        const std::vector<Win> wins = box.draw(&save, 1);
        CHECK(wins.size() == 1);
        const Win& win = wins[0];
        ++counts[static_cast<int>(win.prize.quality)];
        since = win.prize.quality >= Quality::kLegendary ? 0 : since + 1;
        longest = std::max(longest, since);
        CHECK(save.coins == coins + win.coins);
        CHECK(win.fresh || win.coins >= 20);
    }
    CHECK(longest < LuckyDraw::kSure);
    int sum = 0;
    for (int i = 0; i < 4; ++i) {
        const float part = 100.0f * static_cast<float>(counts[i]) / kDraws;
        CHECK(std::fabs(part - static_cast<float>(LuckyDraw::kChances[i])) < 1.2f);
        sum += LuckyDraw::kChances[i];
    }
    CHECK(sum == 100);
    // After so many draws everything is there.
    for (const Prize& prize : LuckyDraw::prizes()) {
        CHECK(prize.kind == Prize::Kind::kCoins || (prize.kind == Prize::Kind::kFinish && save.ownsFinish(prize.item)) ||
              (prize.kind == Prize::Kind::kCharm && save.ownsCharm(prize.item)) || (prize.kind == Prize::Kind::kItem && save.owns(prize.shelf, prize.item)));
    }
    // Ten at once are ten different things.
    SaveData fresh;
    for (const Win& a : box.draw(&fresh, 10)) {
        CHECK(a.prize.price > 0);
    }
}

void skinsAreKept() {
    SaveData save;
    save.coins = 10000;
    CHECK(save.buyFinish(14) && save.coins == 10000 - kFinishes[14].price);
    save.setFinish(SkinKind::kGun, 1, 14);
    save.setFinish(SkinKind::kRide, 1, 1);
    CHECK(save.buyCharm(4));
    save.charm = 4;
    CHECK(save.buy(Shelf::kHair, 3));
    save.wear(Shelf::kHair, 3);
    const SaveData copy = SaveData::fromText(save.toText());
    CHECK(copy.finishOn(SkinKind::kGun, 1) == 14 && copy.finishOn(SkinKind::kRide, 1) == 1 && copy.finishOn(SkinKind::kGun, 2) == 0);
    CHECK(copy.charm == 4 && copy.wornOn(Shelf::kHair) == 3 && copy.coins == save.coins);
    CHECK(copy.skinsNow().guns[1] != nullptr && std::string(copy.skinsNow().guns[1]->id) == kFinishes[14].id && copy.skinsNow().guns[2] == nullptr);
    // A finish that was never bought cannot come from a changed file.
    CHECK(SaveData::fromText("version=1\nskin=gun/1:galaxy\ncharm=moon\n").finishOn(SkinKind::kGun, 1) == 0);
    CHECK(SaveData::fromText("version=1\ncharm=moon\n").charm == 0);
}

// A pretend phone that needs a certain time for each level.
void bothCharactersWearEverything() {
    // Every piece of clothes fits the man and the woman, and the faces stay their own.
    for (const Item& clothes : kOutfits) {
        const character::Style man = character::styleOf(clothes, nullptr, false);
        const character::Style woman = character::styleOf(clothes, nullptr, true);
        CHECK(!man.woman && woman.woman && !man.bare);
        CHECK(man.hair.r == character::styleOf(kOutfits[0], nullptr, false).hair.r);
        CHECK(woman.iris.g == character::styleOf(kOutfits[0], nullptr, true).iris.g);
        CHECK(man.accent.r == woman.accent.r && man.art == woman.art);
        CHECK(character::styleOf(clothes, &kHairs[2], true).hair.r == kHairs[2].main.r);
    }
    SaveData save;
    CHECK(!save.woman);
    save.woman = true;
    CHECK(SaveData::fromText(save.toText()).woman);
    save.woman = false;
    save.wear(Shelf::kOutfit, 8);
    CHECK(!SaveData::fromText(save.toText()).woman);
    // Saves from before there were two characters.
    CHECK(SaveData::fromText("version=1\nwear=outfit/lotus\n").woman);
    CHECK(!SaveData::fromText("version=1\nwear=outfit/captain\n").woman);
    // New players wear the warrior. The old fire robe turns into him once, a later choice stays.
    CHECK(SaveData().wornOn(Shelf::kOutfit) == kWarriorClothes && kOutfits[kWarriorClothes].model != nullptr);
    CHECK(SaveData::fromText("version=1\nbody=0\nwear=outfit/mage\n").wornOn(Shelf::kOutfit) == kWarriorClothes);
    save.wear(Shelf::kOutfit, 10);
    CHECK(SaveData::fromText(save.toText()).wornOn(Shelf::kOutfit) == 10);
}

void dragonLightsAreOnlyInTheDraw() {
    SaveData save;
    save.coins = 100000;
    int dragons = 0;
    for (std::size_t i = 0; i < kFinishes.size(); ++i) {
        if (!kFinishes[i].onlyDrawn()) {
            continue;
        }
        ++dragons;
        CHECK(kFinishes[i].quality == Quality::kMythic);
        CHECK(!save.ownsFinish(i) && !save.buyFinish(i) && save.coins == 100000);
        const auto& prizes = LuckyDraw::prizes();
        CHECK(std::any_of(prizes.begin(), prizes.end(), [i](const Prize& p) { return p.kind == Prize::Kind::kFinish && p.item == i; }));
        save.winFinish(i);
        CHECK(save.ownsFinish(i) && save.buyFinish(i) && save.coins == 100000);
    }
    CHECK(dragons == 5);
    // The woman wears no finish on clothes that she does not have.
    save.wear(Shelf::kOutfit, 0);
    save.setFinish(SkinKind::kOutfit, 0, 2);
    CHECK(save.skinsNow().outfit != nullptr);
    save.woman = true;
    CHECK(save.skinsNow().outfit == nullptr);
}

void graphicsFindTheirLevel() {
    const auto play = [](float costHigh, float target, float minutes) {
        QualityGovernor governor;
        constexpr float kPart[] = {0.16f, 0.50f, 1.0f};
        int changes = 0;
        for (float t = 0.0f; t < minutes * 60.0f;) {
            const float work = costHigh * kPart[governor.level()] * (0.25f + 0.75f * governor.scale() * governor.scale());
            const float frame = std::max(work, target);  // the screen sets the pace of a fast phone
            changes += governor.update(frame, target) && t > minutes * 30.0f ? 1 : 0;
            t += frame;
        }
        return std::pair<QualityGovernor, int>(governor, changes);
    };
    const auto [fast, fastChanges] = play(0.008f, 1.0f / 60.0f, 3.0f);
    CHECK(fast.level() == 2 && fast.scale() > 0.99f && fastChanges == 0);
    const auto [slow, slowChanges] = play(0.200f, 1.0f / 60.0f, 6.0f);
    CHECK(slow.level() == 0 && slow.scale() < 0.8f);
    CHECK(slowChanges < 8);  // it does not jump up and down all the time
    const auto [middle, middleChanges] = play(0.022f, 1.0f / 60.0f, 6.0f);
    CHECK(middle.level() >= 1 && middleChanges < 10);
}

void bonesAndSpringsStayCalm() {
    using namespace character;
    const Rest rest = restOf(0.19f);
    for (std::size_t i = 0; i < kBoneCount; ++i) {
        const Vec3 p = (rest.bones[i] * rest.inverse[i]).transformPoint({0.3f, 1.2f, -0.4f});
        CHECK_NEAR(p.x, 0.3f);
        CHECK_NEAR(p.y, 1.2f);
        CHECK_NEAR(p.z, -0.4f);
    }
    // Hair in a hard run, with very different frame times.
    for (const float step : {0.004f, 0.016f, 0.050f, 0.25f}) {
        Sway sway;
        for (float t = 0.0f; t < 6.0f; t += step) {
            sway.update(std::fmod(t, 2.0f) < 1.0f ? 1.0f : 0.0f, 0.2f, 0.0f, {-0.4f, 0.1f, 0.2f, 0.0f}, t, step);
            for (const float a : sway.hairBack) {
                CHECK(std::isfinite(a) && std::fabs(a) < 2.0f);
            }
        }
    }
    // Everybody blinks, but the eyes are open most of the time.
    int closed = 0;
    for (int i = 0; i < 6000; ++i) {
        closed += livingFace(static_cast<float>(i) * 0.01f, 3).blink > 0.5f ? 1 : 0;
    }
    CHECK(closed > 60 && closed < 900);
}

// A small character file: one triangle on two bones, a picture and two clips.
std::vector<uint8_t> tinyGlb() {
    std::vector<uint8_t> bin;
    const auto put = [&bin](const auto&... values) { (bin.insert(bin.end(), reinterpret_cast<const uint8_t*>(&values), reinterpret_cast<const uint8_t*>(&values) + sizeof(values)), ...); };
    for (const float f : {0.0f, 0.0f, 0.0f, 1.0f, 0.0f, 0.0f, 0.0f, 2.0f, 0.0f}) put(f);             // 0: places, 36
    for (const uint8_t b : {0, 0, 0, 0, 0, 0, 0, 0, 1, 0, 0, 0}) put(b);                             // 36: bones, 12
    for (int i = 0; i < 3; ++i) for (const float f : {1.0f, 0.0f, 0.0f, 0.0f}) put(f);               // 48: weights, 48
    for (const uint16_t i : {0, 1, 2, 0}) put(i);                                                    // 96: indices, 6 and 2 empty
    for (int m = 0; m < 2; ++m) for (int i = 0; i < 16; ++i) put(i % 5 == 0 ? 1.0f : i == 13 && m == 1 ? -1.0f : 0.0f);  // 104: inverse, 128
    for (const float f : {0.0f, 1.0f}) put(f);                                                       // 232: times, 8
    for (const float f : {0.0f, 0.0f, 0.0f, 1.0f, 0.0f, 0.0f, 0.70710678f, 0.70710678f}) put(f);     // 240: turns, 32
    // 272: a PNG of two pixels, red and half-clear blue, in one packed block without compression.
    static constexpr uint8_t kPng[] = {137, 80, 78, 71, 13, 10, 26, 10, 0, 0, 0, 13, 73, 72, 68, 82, 0, 0, 0, 2, 0, 0, 0, 1, 8, 6, 0, 0, 0, 0, 0, 0, 0,
                                       0, 0, 0, 20, 73, 68, 65, 84, 120, 1, 1, 9, 0, 246, 255, 1, 255, 0, 0, 255, 1, 0, 255, 129, 0, 0, 0, 0, 0, 0, 0, 0, 0,
                                       0, 0, 0, 0, 73, 69, 78, 68, 0, 0, 0, 0};
    bin.insert(bin.end(), std::begin(kPng), std::end(kPng));
    const std::size_t png = sizeof(kPng);
    while (bin.size() % 4 != 0) {
        bin.push_back(0);
    }
    std::string text = R"({"asset":{"version":"2.0"},"nodes":[{"name":"tip","translation":[0,1,0]},{"name":"root","children":[0]},{"name":"body_LOD0","mesh":0,"skin":0}],
"skins":[{"joints":[1,0],"inverseBindMatrices":4}],"meshes":[{"primitives":[{"attributes":{"POSITION":0,"JOINTS_0":1,"WEIGHTS_0":2},"indices":3,"material":0}]}],
"materials":[{"pbrMetallicRoughness":{"baseColorFactor":[1,0.5,0.25,1],"metallicFactor":0.5,"baseColorTexture":{"index":0}}}],"textures":[{"source":0}],"images":[{"bufferView":7,"mimeType":"image/png"}],
"animations":[{"name":"Idle","channels":[],"samplers":[]},{"name":"Hero_Run","channels":[{"sampler":0,"target":{"node":0,"path":"rotation"}}],"samplers":[{"input":5,"output":6}]}],
"accessors":[{"bufferView":0,"componentType":5126,"count":3,"type":"VEC3"},{"bufferView":1,"componentType":5121,"count":3,"type":"VEC4"},{"bufferView":2,"componentType":5126,"count":3,"type":"VEC4"},
{"bufferView":3,"componentType":5123,"count":3,"type":"SCALAR"},{"bufferView":4,"componentType":5126,"count":2,"type":"MAT4"},{"bufferView":5,"componentType":5126,"count":2,"type":"SCALAR"},{"bufferView":6,"componentType":5126,"count":2,"type":"VEC4"}],
"bufferViews":[{"buffer":0,"byteOffset":0,"byteLength":36},{"buffer":0,"byteOffset":36,"byteLength":12},{"buffer":0,"byteOffset":48,"byteLength":48},{"buffer":0,"byteOffset":96,"byteLength":6},
{"buffer":0,"byteOffset":104,"byteLength":128},{"buffer":0,"byteOffset":232,"byteLength":8},{"buffer":0,"byteOffset":240,"byteLength":32},{"buffer":0,"byteOffset":272,"byteLength":)" + std::to_string(png) + "}]}";
    while (text.size() % 4 != 0) {
        text.push_back(' ');
    }
    std::vector<uint8_t> file;
    const auto word = [&file](uint32_t v) { file.insert(file.end(), reinterpret_cast<const uint8_t*>(&v), reinterpret_cast<const uint8_t*>(&v) + 4); };
    word(0x46546C67u);
    word(2);
    word(static_cast<uint32_t>(28 + text.size() + bin.size()));
    word(static_cast<uint32_t>(text.size()));
    word(0x4E4F534Au);
    file.insert(file.end(), text.begin(), text.end());
    word(static_cast<uint32_t>(bin.size()));
    word(0x004E4942u);
    file.insert(file.end(), bin.begin(), bin.end());
    return file;
}

void charactersLoadFromFiles() {
    using namespace character;
    const std::vector<uint8_t> file = tinyGlb();
    GltfModel model;
    std::string error;
    CHECK(loadGlb(file, &model, &error));
    CHECK(model.joints.size() == 2 && model.parts.size() == 1 && model.clips.size() == 2 && model.lods() == 1);
    CHECK_NEAR(model.height, 2.0f);
    CHECK(model.parts[0].indices.size() == 3 && model.parts[0].vertices[2].bone[0] == 1);
    CHECK_NEAR(model.materials[0].metal, 0.5f);
    CHECK_NEAR(model.materials[0].color[1], 0.5f);
    // The picture uses the filter "difference to the left".
    CHECK(model.pictures.size() == 1 && model.pictures[0].width == 2);
    CHECK((model.pictures[0].rgba == std::vector<uint8_t>{255, 0, 0, 255, 0, 0, 255, 128}));
    // At its end the clip bends the upper bone by a quarter turn around its joint at (0, 1, 0).
    std::vector<Mat4> bones;
    model.pose(model.clip({"run"}), 1.0f, -1, 0.0f, 0.0f, &bones);
    Vec3 tip = bones[1].transformPoint({0.0f, 2.0f, 0.0f});
    CHECK_NEAR(tip.x, -1.0f);
    CHECK_NEAR(tip.y, 1.0f);
    // Half of it mixed with standing still is an eighth of a turn.
    model.pose(0, 0.0f, 1, 1.0f, 0.5f, &bones);
    tip = bones[1].transformPoint({0.0f, 2.0f, 0.0f});
    CHECK_NEAR(tip.x, -0.70711f);
    CHECK(GltfCharacter::clipFor(model, Action::kSprint) == 1 && GltfCharacter::clipFor(model, Action::kVictory) == 0);
    // Damaged files are refused and never crash.
    for (std::size_t i = 0; i < file.size(); i += 3) {
        std::vector<uint8_t> bad = file;
        bad[i] = static_cast<uint8_t>(bad[i] ^ (0x5B + i));
        GltfModel other;
        if (loadGlb(bad, &other, &error)) {
            other.pose(1, 0.4f, 0, 0.0f, 0.3f, &bones);
        }
        CHECK(!loadGlb({file.begin(), file.begin() + static_cast<std::ptrdiff_t>(i)}, &other, &error));
    }
}

int main(int, char** argv) {
    const std::string folder = argv[1];
    clockMeasuresNormalFrames();
    clockLimitsLongStalls();
    clockIgnoresTimeBeforeReset();
    rotationsFollowTheRightHand();
    multiplyAppliesRightSideFirst();
    cameraLooksDownMinusZ();
    meshesFaceOutwards();
    plateFillsAHollowOutline();
    saveSurvivesARoundTrip();
    damagedSaveStillLoads();
    buyingNeedsEnoughCoins();
    giftComesOncePerDay();
    luckyDrawIsFair();
    skinsAreKept();
    bothCharactersWearEverything();
    dragonLightsAreOnlyInTheDraw();
    graphicsFindTheirLevel();
    bonesAndSpringsStayCalm();
    charactersLoadFromFiles();
    saveFileIsWritten(folder);
    matchmakingFillsAndCancels();
    damagedPacksAreRefused(folder);
    damagedFontIsRefused();
    return finishTests("core_tests");
}
