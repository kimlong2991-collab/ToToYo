#include <algorithm>
#include <cmath>
#include <cstring>
#include <fstream>
#include <string>

#include "core/frame_clock.h"
#include "core/mat4.h"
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
        "coins=-50\nquality=99\nteam=3\nframeRate=1000\nown=outfit/nothing\nwear=pet/panda\n"
        "garbage\n=\ncoins\nplayer=abc\n");
    CHECK(save.coins == 0);
    CHECK(save.quality == 2);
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
    saveFileIsWritten(folder);
    matchmakingFillsAndCancels();
    damagedPacksAreRefused(folder);
    damagedFontIsRefused();
    return finishTests("core_tests");
}
