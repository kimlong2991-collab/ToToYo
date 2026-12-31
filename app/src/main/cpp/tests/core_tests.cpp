#include <algorithm>
#include <atomic>
#include <chrono>
#include <cmath>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <map>
#include <mutex>
#include <set>
#include <string>
#include <thread>

#include "character/character_parts.h"
#include "character/gltf.h"
#include "character/gltf_character.h"
#include "character/skeleton.h"
#include "core/json.h"
#include "core/number_text.h"
#include "game/net_play.h"
#include "core/frame_clock.h"
#include "core/mat4.h"
#include "core/sha256.h"
#include "platform/content_store.h"
#include "core/quality_governor.h"
#include "render/occlusion.h"
#include "audio/voice.h"
#include "game/content.h"
#include "game/talk.h"
#include "scenes/dances.h"
#include "game/matchmaking.h"
#include "game/lucky.h"
#include "game/rank.h"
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
        "coins=-50\ngraphics=99\nteam=3\nframeRate=1000\nown=nothing\nwear=pet/panda\n"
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

// The download of the iPhone app, with a pretended server.
void downloadsGoOnWhereTheyStopped(const std::string& folder) {
    using State = DownloadStatus::State;
    CHECK(sha256("abc") == "ba7816bf8f01cfea414140de5dae2223b00361a396177a9cb410ff61f20015ad");
    CHECK(sha256("") == "e3b0c44298fc1c149afbf4c8996fb92427ae41e4649b934ca495991b7852b855");
    CHECK(sha256(std::string(1000000, 'a')) == "cdc76e5c9914fb9281a1c7e284d73e67f1809a48a497200e046d39ccc7112cd0");
    for (const std::size_t size : {55u, 56u, 63u, 64u, 65u, 119u, 120u}) {
        const std::string text(size, 'x');
        Sha256 pieces;
        for (const char& c : text) {
            pieces.add(&c, 1);
        }
        CHECK(pieces.text() == sha256(text));
    }

    const std::string place = folder + "/store_test";
    std::filesystem::remove_all(place);
    std::map<std::string, std::string> web;
    std::mutex lock;
    std::atomic<bool> online{true};
    std::atomic<int> breaks{0};      // so often the line is cut in the middle
    std::atomic<bool> ranges{true};  // the server can go on in the middle of a file
    std::atomic<int> slow{0};
    std::atomic<long> sent{0};
    const WebGet get = [&](const WebRequest& request, const std::atomic<bool>& stop) {
        std::string body;
        {
            const std::lock_guard<std::mutex> guard(lock);
            const auto at = web.find(request.url);
            if (!online) {
                return false;
            }
            if (at == web.end()) {
                request.begin(404, "");
                return false;
            }
            body = at->second;
        }
        const bool part = request.from > 0 && ranges;
        if (!request.begin(part ? 206 : 200, part ? "bytes " + std::to_string(request.from) + "-" + std::to_string(body.size() - 1) + "/" + std::to_string(body.size()) : "")) {
            return false;
        }
        const bool cut = body.size() > 1000 && breaks > 0 && breaks-- > 0;
        for (std::size_t i = part ? static_cast<std::size_t>(request.from) : 0; i < body.size(); i += 1000) {
            const std::size_t size = std::min<std::size_t>(1000, body.size() - i);
            if (stop || (cut && i > body.size() / 2) || !request.data(body.data() + i, size)) {
                return false;
            }
            sent += static_cast<long>(size);
            if (slow > 0) {
                std::this_thread::sleep_for(std::chrono::milliseconds(slow));
            }
        }
        return true;
    };
    const auto publish = [&](int revision, const std::vector<std::pair<std::string, std::string>>& files, bool damaged = false) {
        const std::lock_guard<std::mutex> guard(lock);
        std::string list = "totoyo-content=1\nrevision=" + std::to_string(revision) + "\ntitle=Test\n";
        for (const auto& [name, bytes] : files) {
            list += "file=" + sha256(bytes) + " " + std::to_string(bytes.size()) + " " + name + "\n";
            web["https://s/content/files/" + sha256(bytes) + ".bin"] = damaged ? std::string(bytes.size(), '?') : bytes;
        }
        web["https://s/content/content-1.txt"] = list;
    };
    const std::string big(40000, 'b');
    const std::string sound(9000, 's');
    const auto until = [](const ContentStore& store, State state) {
        for (int i = 0; i < 800 && store.status().state != state; ++i) {
            std::this_thread::sleep_for(std::chrono::milliseconds(10));
        }
        return store.status().state == state;
    };
    const std::set<std::string> needed{"textures.bin", "sounds.bin"};
    {
        ContentStore store(place, "https://s/content", needed, get);
        // Nothing is published, or something without the needed files: it is not used.
        store.refresh();
        store.finish();
        CHECK(store.status().state == State::kIdle && store.status().total == 0);
        publish(3, {{"textures.bin", big}});
        store.look();
        store.finish();
        CHECK(store.status().total == 0);
        publish(4, {{"textures.bin", big}, {"sounds.bin", sound}, {"again.bin", sound}});
        store.look();
        store.finish();
        CHECK(store.status().state == State::kIdle && store.status().total == 49000 && store.status().revision == 4 && store.status().done == 0);
        // Paused in the middle.
        slow = 5;
        store.start();
        for (int i = 0; i < 400 && store.status().done < 10000; ++i) {
            std::this_thread::sleep_for(std::chrono::milliseconds(5));
        }
        store.pause();
        CHECK(until(store, State::kPaused));
        CHECK(store.status().done >= 10000 && store.status().done < 49000);
        CHECK(!std::filesystem::exists(place + "/installed.txt"));
    }
    slow = 0;
    {
        // The next start of the app knows of it, also without internet, and goes on instead of beginning again.
        online = false;
        ContentStore store(place, "https://s/content", needed, get);
        store.refresh();
        store.finish();
        CHECK(store.status().state == State::kPaused && store.status().done >= 10000 && store.status().revision == 4);
        online = true;
        breaks = 2;
        sent = 0;
        store.start();
        CHECK(until(store, State::kReady));
        CHECK(sent < 42000 && store.status().done == 49000);
        store.finish();
        Content content;
        CHECK(content.open(place) && content.revision() == 4 && content.load("sounds.bin").size() == sound.size());
        // Damaged files are never used, and what was there stays.
        const std::string next(5000, 'n');
        publish(5, {{"textures.bin", big}, {"sounds.bin", next}}, true);
        store.look();
        store.finish();
        CHECK(store.status().state == State::kIdle && store.status().total == 5000);
        store.start();
        CHECK(until(store, State::kFailed));
        store.finish();
        CHECK(content.open(place) && content.revision() == 4);
        // The right ones, from a server that cannot go on in the middle. Old files are gone the time after.
        ranges = false;
        breaks = 1;
        publish(5, {{"textures.bin", big}, {"sounds.bin", next}});
        store.start();
        CHECK(until(store, State::kReady));
        store.look();
        store.finish();
        CHECK(store.status().state == State::kReady && store.status().revision == 5 && content.open(place) && content.revision() == 5);
        CHECK(!std::filesystem::exists(place + "/" + sha256(sound) + ".bin") && std::filesystem::exists(place + "/" + sha256(next) + ".bin"));
        // Only the list has changed: it is used without a question.
        publish(6, {{"textures.bin", big}, {"sounds.bin", next}, {"more.bin", next}});
        store.look();
        store.finish();
        CHECK(store.status().state == State::kReady && store.status().revision == 6);
        // Strange lists are not followed.
        {
            const std::lock_guard<std::mutex> guard(lock);
            web["https://s/content/content-1.txt"] = "totoyo-content=1\nrevision=9\nfile=../../evil 5 textures.bin\nfile=x 5 sounds.bin\n";
        }
        store.look();
        store.finish();
        CHECK(store.status().state == State::kReady && store.status().revision == 6);
    }
    CHECK(!std::filesystem::exists(folder + "/evil"));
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

void updatesAreReadWithCare(const std::string& folder) {
    const std::string sum(64, 'a');
    const std::string other(64, 'b');
    Content::List list;
    const std::string head = "totoyo-content=1\nrevision=7\ntitle=Test\nnews=One\n";
    CHECK(Content::readList(head + "file=" + sum + " 5 maps/one.txt\r\n", &list));
    CHECK(list.revision == 7 && list.title == "Test" && list.files.size() == 1 && list.files[0].name == "maps/one.txt");
    // Anything strange refuses the whole list.
    for (const std::string& line : {"file=" + sum + " 5 ../evil\n", "file=" + sum + " 5 /etc/evil\n", "file=" + sum.substr(1) + " 5 a\n", "file=" + sum + " -5 a\n",
                                    "file=" + sum + " 999999999999 a\n", "file=" + sum + " 0 a\n", std::string("file=../../a 5 a\n"), std::string("\n")}) {
        CHECK(!Content::readList(head + line, &list));
    }
    CHECK(!Content::readList("totoyo-content=2\nrevision=7\nfile=" + sum + " 5 a\n", &list));
    CHECK(!Content::readList("", &list) && !Content::readList("<html>404</html>", &list));

    const std::string place = folder + "/content_test";
    std::filesystem::remove_all(place);
    std::filesystem::create_directories(place);
    Content content;
    CHECK(!content.open(place) && content.load("catalog.txt").empty());
    const std::string catalog =
        "id=lost\nname=Before any section\n"
        "[finish]\nid=shine\nname=Shine\npattern=metal\nquality=mythic\nprice=0\ndragon=1\nsize=-4\nmain=#zzz\n"
        "[finish]\nid=bad\nname=Bad\npattern=unknown\nquality=mythic\n"
        "[finish]\nid=plain\nname=Not this one\npattern=metal\nquality=mythic\n"
        "[clothes]\nid=knight\nname=Knight\nlike=gold\nprice=300\nmain=#102030\naccent=#405060\ndress=shine\npower=Strong\nline1=One\n"
        "[clothes]\nid=noshape\nname=No Shape\n"
        "[clothes]\nid=Bad Id\nname=Bad\nlike=gold\n"
        "[clothes]\nid=frost\nname=Frost\nlike=firemage\n"
        "[hair]\nid=azure\nname=Azure\nmain=#0000FF\naccent=#8080FF\nprice=10\n"
        "[season]\nid=s7\nname=Lucky Seven\nnumber=7\nfirst=2030-01-01\nlast=2030-02-01\n"
        "[season]\nid=s8\nname=No Days\nnumber=8\n"
        "[blade]\nid=gemblade\nname=Gem Blade\nmain=#112233\naccent=#445566\ndiamonds=50\n"
        "[sky]\nid=mars\nname=Mars\npicture=sky/none.png\n"
        "[rocket]\nid=x\nname=Not yet\n"
        "[blade]\nid=ember\nname=Better Blade\nmain=#112233\naccent=#445566\n";
    std::ofstream(place + "/" + sum + ".bin", std::ios::binary) << catalog;
    std::ofstream(place + "/" + other + ".bin", std::ios::binary) << "id=here\nname=Here\nplace=nothing 1 2 3 4 Bad\n";
    const std::string third(64, 'c');
    const std::string mine = "[hair]\nid=azure\nname=My Azure\nmain=#0000FF\naccent=#8080FF\nprice=20\n";
    std::ofstream(place + "/" + third + ".bin", std::ios::binary) << mine;
    std::ofstream(place + "/installed.txt", std::ios::binary) << head << "file=" << third << " " << mine.size() << " catalog-mine.txt\n" << "file=" << sum << " " << catalog.size() << " catalog.txt\nfile=" << other << " 45 maps/bad.txt\n";
    CHECK(content.open(place) && content.revision() == 7);
    CHECK(content.apply() == 8);  // seven entries and one map
    CHECK(seasonOn(dayOf("2030-01-20")).name == "Lucky Seven" && kBlades[kBlades.find("gemblade")].diamonds == 50 && kBlades[kBlades.find("gemblade")].price > 0);
    const std::size_t knight = kOutfits.find("knight");
    CHECK(knight == kFirstOutfits.size() && !kOutfits[knight].woman && std::string(kOutfits[knight].shape()) == "gold");
    CHECK(kOutfits[knight].main.r == 0x10 && std::string(kOutfits[knight].lines[0]) == "One");
    const std::size_t frost = kOutfits.find("frost");
    CHECK(kOutfits[frost].woman && std::string(kOutfits[frost].model) == "mage");
    const std::size_t shine = kFinishes.find("shine");
    CHECK(kFinishes[shine].price > 0 && kFinishes[shine].onlyDrawn() && kFinishes[shine].size > 0.0f);
    CHECK(std::string(kFinishes[0].id) == "plain" && kFinishes[0].pattern == Pattern::kNone);
    CHECK(kBlades.size() == kFirstBlades.size() + 1 && std::string(kBlades[0].name) == "Better Blade");
    CHECK(kHairs.find("azure") == kFirstHairs.size() && kHairs[kFirstHairs.size()].price == 20 && content.maps().size() == 1);
    // Skins of an update are for clothes, the draw does not give them.
    CHECK(std::none_of(LuckyDraw::prizes().begin(), LuckyDraw::prizes().end(), [&](const Prize& p) { return p.kind == Prize::Kind::kFinish && p.item == shine; }));

    // Things from an update can be bought, worn and saved.
    SaveData save;
    save.coins = 1000;
    CHECK(save.buy(Shelf::kOutfit, knight));
    save.wear(Shelf::kOutfit, knight);
    CHECK(save.skinsNow().outfit == &kFinishes[shine]);
    const std::string text = save.toText();
    CHECK(SaveData::fromText(text).wornOn(Shelf::kOutfit) == knight);
    // Without the update the player wears something else, but still owns it when it comes back.
    content.close();
    CHECK(content.apply() == 0 && kOutfits.size() == kFirstOutfits.size());
    const std::string without = SaveData::fromText(text).toText();
    CHECK(content.open(place));
    content.apply();
    CHECK(SaveData::fromText(without).owns(Shelf::kOutfit, knight));
    content.close();
    content.apply();
}

// The real content of the project has no mistakes. Broken things would only be left out on the phone.
void ourContentIsGood(const std::string& source, const std::string& folder) {
    const std::filesystem::path phone = folder + "/content_real";
    std::filesystem::remove_all(phone);
    std::filesystem::create_directories(phone);
    std::ofstream list(phone / "installed.txt", std::ios::binary);
    list << "totoyo-content=1\nrevision=1\n";
    int number = 0;
    for (const auto& entry : std::filesystem::recursive_directory_iterator(source)) {
        const std::string name = std::filesystem::relative(entry.path(), source).generic_string();
        if (!entry.is_regular_file() || entry.path().extension() == ".md" || name == "update.txt") {
            continue;
        }
        char sum[65];
        std::snprintf(sum, sizeof(sum), "%064d", ++number);
        std::filesystem::copy_file(entry.path(), phone / (std::string(sum) + ".bin"));
        list << "file=" << sum << " " << entry.file_size() << " " << name << "\n";
    }
    list.close();
    Content content;
    CHECK(content.open(phone.string()));
    CHECK(content.apply() == 0);
    CHECK(content.maps().size() >= 3 && kOutfits.size() > kFirstOutfits.size() && kFinishes.size() > kFirstFinishes.size());
    for (const MapPlan& map : content.maps()) {
        CHECK(map.id == "lighthouse" || content.has("maps/" + map.id + ".png"));
    }
    content.close();
    content.apply();
}

void mapsAreReadWithCare() {
    MapPlan plan;
    CHECK(!MapPlan::parse("", &plan) && !MapPlan::parse("id=a\nname=A\n", &plan));
    const std::string good = "id=a\nname=A\nplace=town 0 0 50 6 9999 99 Big Town\nroad=0 0 50 50\n";
    CHECK(MapPlan::parse(good, &plan));
    CHECK(plan.spots[0].houses <= 26 && plan.spots[0].storeys <= 4 && plan.spots[0].name == "Big Town");
    CHECK(MapPlan::parse(good + "coast=99999 340 340 340\nhills=nan 5 5\ntrees=100000000\nplace=town 1e30 0 50 6 3 2 Far\nplace=ufo 0 0 1 1 No\nroad=0 0 0 0\nroad=a b c d\nlake=0 0 -5 -9 0 -99\n", &plan));
    CHECK(plan.coast[0] + plan.coast[1] + plan.coast[2] + plan.coast[3] <= 349.0f);
    CHECK(plan.trees <= 3200 && plan.roads.size() <= 2 && plan.spots.size() <= 2);
    CHECK(plan.lakes[0].outer > plan.lakes[0].inner && plan.lakes[0].stretch > 0.0f && plan.lakes[0].depth > -6.0f);
}

void damagedFontIsRefused() {
    Font font;
    CHECK(!font.parse({}));
    CHECK(!font.parse({'T', 'F', 'T', '1', 0, 4}));
}

}  // namespace

void ranksGoUpAndDown() {
    CHECK(pointsFor(0) == 0 && levelFor(0) == 0 && rankName(0) == "Bronze I");
    CHECK(rankName(8) == "Gold III" && rankName(20) == "Grand Master III" && rankName(21) == "Legendary" && rankName(22) == "Conqueror");
    for (int level = 1; level < kLevels; ++level) {
        CHECK(pointsFor(level) > pointsFor(level - 1));
        CHECK(levelFor(pointsFor(level)) == level && levelFor(pointsFor(level) - 1) == level - 1);
        CHECK(rankOf(level) >= rankOf(level - 1) && rankOf(level) < kRanks);
    }
    for (int rank = 0; rank < kRanks; ++rank) {
        CHECK(rankOf(firstLevel(rank)) == rank && (rank == 0 || rankOf(firstLevel(rank) - 1) == rank - 1));
    }
    CHECK(matchPoints(0, 1, 32, 5, true, 1).total() == 85);
    CHECK(matchPoints(0, 32, 32, 0, false, 1).total() == 0);
    CHECK(matchPoints(20, 32, 32, 0, false, 1).total() < 0);
    CHECK(matchPoints(0, 1, 32, 5, true, 2).total() > 85 && matchPoints(0, 1, 32, 5, true, 0).total() < 85);
    CHECK(matchPoints(0, 1, 1, 0, true, 1).total() > 0);

    SaveData save;
    save.diamonds = save.coins = 0;
    save.wins = 1;
    RankResult r = finishRanked(&save, 1, 32, 8, true);
    CHECK(r.points.total() == 100 && save.points == 100 && r.up() && rankName(r.levelAfter) == "Bronze III");
    CHECK(r.titles.size() == 2 && save.hasTitle(0) && save.hasTitle(2) && !save.hasTitle(1));
    CHECK(r.diamonds == kWinDiamonds + 2 * kLevelDiamonds + 10 + 40 && save.diamonds == r.diamonds && save.coins == 2 * kLevelCoins);
    // All the way to the top. Nothing is paid twice.
    int matches = 1;
    while (levelFor(save.points) < kLevels - 1 && matches < 500) {
        finishRanked(&save, 1, 32, 8, true);
        ++matches;
    }
    CHECK(matches > 25 && matches < 90 && save.hasTitle(3) && save.hasTitle(4));
    CHECK(save.coins == kLevelCoins * (kLevels - 1));
    const int top = save.points;
    r = finishRanked(&save, 32, 32, 0, false);
    CHECK(save.points < top && r.diamonds == 0 && r.titles.empty());
    save.points = 0;
    finishRanked(&save, 32, 32, 0, false);
    CHECK(save.points == 0);

    // Everything is in the file, and damaged numbers do no harm.
    save.points = 777;
    save.season = 3;
    save.past[2] = 9;
    const SaveData again = SaveData::fromText(save.toText());
    CHECK(again.toText() == save.toText() && again.points == 777 && again.past.at(2) == 9 && again.hasTitle(4));
    const SaveData bad = SaveData::fromText("points=-5\nseason=-1\nseasonBest=99\ndiamonds=-7\npast=x\npast=3:500\n");
    CHECK(bad.points == 0 && bad.season == 0 && bad.seasonBest == kLevels - 1 && bad.diamonds == 0 && bad.past.at(3) == kLevels - 1);
}

void seasonsFollowTheCalendar() {
    CHECK(dayOf("2026-12-28") == 20815 && dayOf("2028-02-29") + 1 == dayOf("2028-03-01"));
    CHECK(dayOf("soon") < 0 && dayOf("2026-13-01") < 0 && dayOf("") < 0);
    setSeasons({});
    CHECK(seasonOn(0).number == 1 && seasonOn(20815).number == 1 && seasonOn(20874).number == 1 && seasonOn(20875).number == 2);
    for (int64_t day = 20815; day < 24000; ++day) {
        const Season s = seasonOn(day);
        CHECK(day >= s.first && day <= s.last && !s.name.empty());
        CHECK(seasonOn(day + 1).number - s.number == (day == s.last ? 1 : 0));
    }
    // A download can give own names and days. After it the seasons go on.
    setSeasons({{2, "Second", 200, 299}, {1, "First", 100, 199}, {0, "Bad", 1, 2}, {5, "Bad", 9, 3}});
    CHECK(seasonOn(50).number == 1 && seasonOn(150).name == "First" && seasonOn(250).name == "Second");
    CHECK(seasonOn(300).number == 3 && seasonOn(359).number == 3 && seasonOn(360).number == 4);
    setSeasons({});

    SaveData save;
    save.diamonds = 0;
    CHECK(!enterSeason(&save, seasonOn(20815)).ended && save.season == 1 && save.diamonds == 0);
    save.points = pointsFor(13);
    save.seasonBest = 14;
    save.seasonMatches = 9;
    CHECK(!enterSeason(&save, seasonOn(20815)).ended && save.points == pointsFor(13));
    const SeasonEnd end = enterSeason(&save, seasonOn(20900));
    CHECK(end.ended && end.number == 1 && end.best == 14 && end.diamonds == seasonDiamonds(14) && save.diamonds == end.diamonds);
    CHECK(save.season == 2 && save.points == pointsFor(7) && save.seasonMatches == 0 && save.past.at(1) == 14);
    // The clock goes back: nothing is paid again.
    CHECK(!enterSeason(&save, seasonOn(20815)).ended && save.season == 2);
}

void diamondsBuySpecialThings() {
    SaveData save;
    const std::size_t king = kOutfits.find("sunking");
    const std::size_t sun = kFinishes.find("sunroyal");
    save.coins = 999999;
    save.diamonds = 599;
    CHECK(kOutfits[king].diamonds == 600 && !save.owns(Shelf::kOutfit, king) && !save.buy(Shelf::kOutfit, king));
    save.diamonds = 1000;
    CHECK(save.buy(Shelf::kOutfit, king) && save.diamonds == 400 && save.coins == 999999);
    CHECK(save.buyFinish(sun) && save.diamonds == 400 - kFinishes[sun].diamonds && save.ownsFinish(sun));
    save.wear(Shelf::kOutfit, king);
    CHECK(save.skinsNow().outfit == &kFinishes[sun]);
    save.takeGift(5);
    save.takeGift(5);
    CHECK(save.diamonds == 400 - kFinishes[sun].diamonds + kDailyDiamonds);
}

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
        if (prize.diamonds > 0) {
            // Things for diamonds never come from the draw with coins.
            CHECK(prize.kind == Prize::Kind::kFinish ? !save.ownsFinish(prize.item) : !save.owns(prize.shelf, prize.item));
            continue;
        }
        CHECK(prize.kind == Prize::Kind::kCoins || (prize.kind == Prize::Kind::kFinish && save.ownsFinish(prize.item)) ||
              (prize.kind == Prize::Kind::kCharm && save.ownsCharm(prize.item)) || (prize.kind == Prize::Kind::kItem && save.owns(prize.shelf, prize.item)));
    }
    // The draw with diamonds has them all, and nothing rare.
    int gems[4] = {0, 0, 0, 0};
    since = longest = 0;
    for (int i = 0; i < kDraws; ++i) {
        const Win win = box.draw(&save, 1, true)[0];
        ++gems[static_cast<int>(win.prize.quality)];
        since = win.prize.quality >= Quality::kLegendary ? 0 : since + 1;
        longest = std::max(longest, since);
    }
    CHECK(gems[0] == 0 && longest < LuckyDraw::kGemSure);
    CHECK(LuckyDraw::kGemChances[0] + LuckyDraw::kGemChances[1] + LuckyDraw::kGemChances[2] + LuckyDraw::kGemChances[3] == 100);
    CHECK(gems[3] > kDraws / 11 && gems[2] > kDraws * 28 / 100);
    for (const Prize& prize : LuckyDraw::prizes()) {
        CHECK(prize.diamonds == 0 || (prize.kind == Prize::Kind::kFinish ? save.ownsFinish(prize.item) : save.owns(prize.shelf, prize.item)));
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
    const std::size_t duo = kFinishes.find("duoredblack");
    save.winFinish(duo);
    save.setFinish(SkinKind::kGun, 1, duo);
    save.setFinish(SkinKind::kRide, 0, 1);
    CHECK(save.buyCharm(4));
    save.charm = 4;
    CHECK(save.buy(Shelf::kHair, 3));
    save.wear(Shelf::kHair, 3);
    const SaveData copy = SaveData::fromText(save.toText());
    CHECK(copy.finishOn(SkinKind::kGun, 1) == duo && copy.finishOn(SkinKind::kRide, 0) == 1 && copy.finishOn(SkinKind::kGun, 2) == 0);
    CHECK(copy.charm == 4 && copy.wornOn(Shelf::kHair) == 3 && copy.coins == save.coins);
    CHECK(copy.skinsNow().guns[1] != nullptr && std::string(copy.skinsNow().guns[1]->id) == kFinishes[duo].id && copy.skinsNow().guns[2] == nullptr);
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
        if (!kFinishes[i].onlyDrawn() || !suitsGun(kFinishes[i], 1)) {
            continue;
        }
        ++dragons;
        CHECK(!save.ownsFinish(i) && !save.buyFinish(i) && save.coins == 100000);
        const auto& prizes = LuckyDraw::prizes();
        CHECK(std::any_of(prizes.begin(), prizes.end(), [i](const Prize& p) { return p.kind == Prize::Kind::kFinish && p.item == i; }));
        save.winFinish(i);
        CHECK(save.ownsFinish(i) && save.buyFinish(i) && save.coins == 100000);
    }
    CHECK(dragons == 7);
    // The woman wears no finish on clothes that she does not have.
    save.wear(Shelf::kOutfit, 0);
    save.setFinish(SkinKind::kOutfit, 0, 2);
    CHECK(save.skinsNow().outfit != nullptr);
    // Each character keeps the own clothes.
    save.woman = true;
    CHECK(kOutfits[save.wornOn(Shelf::kOutfit)].woman);
    save.wear(Shelf::kOutfit, kOutfits.find("firemage"));
    CHECK(save.worn[0] == 0 && SaveData::fromText(save.toText()).hers == kOutfits.find("firemage"));
    CHECK(save.skinsNow().outfit == nullptr);
}

void wallsHideThings() {
    Occlusion::View view;
    view.eye = {0.0f, 1.6f, 0.0f};
    view.forward = {0.0f, 0.0f, -1.0f};
    view.right = {1.0f, 0.0f, 0.0f};
    view.up = {0.0f, 1.0f, 0.0f};
    view.tanY = 0.6f;
    view.tanX = 1.3f;
    const auto pawn = [](const Occlusion& o, float x, float z) { return o.visible({x - 0.5f, 0.0f, z - 0.5f}, {x + 0.5f, 1.8f, z + 0.5f}); };
    Occlusion o;
    o.begin(view);
    CHECK(pawn(o, 0.0f, -20.0f));
    CHECK(!pawn(o, 0.0f, 20.0f));    // behind the camera
    CHECK(!pawn(o, 60.0f, -20.0f));  // beside the picture
    CHECK(o.visible({-9.0f, -1.0f, -9.0f}, {9.0f, 9.0f, 9.0f}));  // all around
    // A wall with a window of one meter.
    const auto wall = [&](float side) {
        o.add({side - 6.0f, 0.0f, -5.2f}, {side - 0.5f, 3.0f, -5.0f});
        o.add({side + 0.5f, 0.0f, -5.2f}, {side + 6.0f, 3.0f, -5.0f});
        o.add({side - 0.5f, 0.0f, -5.2f}, {side + 0.5f, 0.9f, -5.0f});
        o.add({side - 0.5f, 2.1f, -5.2f}, {side + 0.5f, 3.0f, -5.0f});
    };
    wall(0.0f);
    CHECK(pawn(o, 0.0f, -20.0f));    // through the window
    CHECK(!pawn(o, 8.0f, -20.0f));   // behind the wall
    CHECK(pawn(o, 2.0f, -3.0f));     // in front of it
    CHECK(o.visible({-6.0f, 0.0f, -5.2f}, {-0.5f, 3.0f, -5.0f}));  // the wall itself
    CHECK(o.visible({7.0f, 0.0f, -21.0f}, {9.0f, 14.0f, -19.0f}));  // higher than the wall
    o.begin(view);
    CHECK(pawn(o, 8.0f, -20.0f));  // the wall is forgotten
    // Turned and leaned views agree with real rays through every place of a wall.
    for (int i = 0; i < 400; ++i) {
        const auto r = [i](int k) { return std::fabs(std::fmod(std::sin(static_cast<float>(i * 7 + k) * 12.9898f) * 43758.5f, 1.0f)); };
        const float yaw = r(0) * 6.28f, pitch = (r(1) - 0.5f) * 1.6f;
        view.forward = {std::sin(yaw) * std::cos(pitch), std::sin(pitch), -std::cos(yaw) * std::cos(pitch)};
        view.right = normalize(cross(view.forward, {0.0f, 1.0f, 0.0f}));
        view.up = cross(view.right, view.forward);
        o.begin(view);
        const Vec3 low = view.eye + Vec3{(r(2) - 0.5f) * 14.0f, (r(3) - 0.5f) * 8.0f, (r(4) - 0.5f) * 14.0f};
        const Vec3 high = low + Vec3{0.2f + r(5) * 6.0f, 0.2f + r(6) * 4.0f, 0.2f + r(7) * 6.0f};
        o.add(low, high);
        const Vec3 thing = view.eye + Vec3{(r(8) - 0.5f) * 60.0f, (r(9) - 0.5f) * 20.0f, (r(10) - 0.5f) * 60.0f};
        const Vec3 half{0.4f, 0.4f, 0.4f};
        if (o.visible(thing - half, thing + half) || dot(thing - view.eye, view.forward) < 1.0f) {
            continue;
        }
        const Vec3 way = thing - view.eye;
        const float depth = dot(way, view.forward);
        if (std::fabs(dot(way, view.right)) > depth * view.tanX || std::fabs(dot(way, view.up)) > depth * view.tanY) {
            continue;  // outside of the picture
        }
        float enter = 0.0f;
        float leave = 1.0f;
        for (const auto part : {&Vec3::x, &Vec3::y, &Vec3::z}) {
            const float a = (low.*part - view.eye.*part) / (way.*part), b = (high.*part - view.eye.*part) / (way.*part);
            enter = std::max(enter, std::min(a, b));
            leave = std::min(leave, std::max(a, b));
        }
        CHECK(enter <= leave);  // hidden means that the wall is really in between
    }
}

void graphicsFindTheirLevel() {
    const auto play = [](float costHigh, float target, float minutes) {
        QualityGovernor governor;
        constexpr float kPart[] = {0.16f, 0.50f, 1.0f};
        int changes = 0;
        for (float t = 0.0f; t < minutes * 60.0f;) {
            const float work = costHigh * kPart[governor.level()] * (0.25f + 0.75f * governor.scale() * governor.scale());
            const float frame = std::max(work, 1.0f / static_cast<float>(governor.pace(static_cast<int>(1.0f / target + 0.5f))));  // the screen sets the pace of a fast phone
            changes += governor.update(frame, target) && t > minutes * 30.0f ? 1 : 0;
            t += frame;
        }
        return std::pair<QualityGovernor, int>(governor, changes);
    };
    const auto [fast, fastChanges] = play(0.008f, 1.0f / 60.0f, 3.0f);
    CHECK(fast.level() == 2 && fast.scale() > 0.99f && fastChanges == 0);
    const auto [slow, slowChanges] = play(0.200f, 1.0f / 60.0f, 6.0f);
    CHECK(slow.level() == 0 && slow.scale() < 0.81f);
    CHECK(slowChanges < 8);  // it does not jump up and down all the time
    const auto [middle, middleChanges] = play(0.022f, 1.0f / 60.0f, 6.0f);
    CHECK(middle.level() >= 1 && middleChanges < 10);
    // A fast screen: this phone can do about 75 with little detail. It gets an even 60 and a good picture.
    const auto [steady, steadyChanges] = play(0.0360f, 1.0f / 120.0f, 8.0f);
    std::printf("steady: %d level %d scale %.2f, %d changes\n", steady.pace(120), steady.level(), static_cast<double>(steady.scale()), steadyChanges);
    CHECK(steady.pace(120) == 60 && steady.level() >= 1 && steadyChanges < 14);
    // A strong phone keeps 120.
    const auto [strong, strongChanges] = play(0.0078f, 1.0f / 120.0f, 6.0f);
    CHECK(strong.pace(120) == 120 && strong.level() == 2 && strongChanges < 4);
    {
        // High graphics by the wish of the player: only the sharpness gives way, and it comes back.
        QualityGovernor held;
        held.hold(2);
        CHECK(held.level() == 2 && held.scale() == 1.0f);
        for (int i = 0; i < 600; ++i) {
            held.update(0.016f, 1.0f / 120.0f);
        }
        CHECK(held.level() == 2 && held.scale() < 0.80f && held.scale() > 0.70f && held.pace(120) == 120);
        for (int i = 0; i < 9000; ++i) {
            held.update(1.0f / 120.0f, 1.0f / 120.0f);
        }
        CHECK(held.level() == 2 && held.scale() == 1.0f);
        held.hold(-1);
        CHECK(held.level() == 2);
    }
    CHECK(QualityGovernor::steadyOf(144) == 72 && QualityGovernor::steadyOf(90) == 60 && QualityGovernor::steadyOf(60) == 60);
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

// Messages of a server, and damaged ones.
static void testJson() {
    const Json j = Json::parse(R"( {"t":"me","n":-12.5,"big":1782900000123,"yes":true,"no":false,"none":null,"list":[1,"two",{"k":3}],"text":"a\"b\\c\u0041\n"} )");
    CHECK(j["t"].text() == "me" && j["n"].real() == -12.5 && j["big"].large() == 1782900000123LL);
    CHECK(j["yes"].yes() && !j["no"].yes() && j["none"].empty() && j["nothing"]["deeper"].empty());
    CHECK(j["list"].list().size() == 3 && j["list"].list()[2]["k"].number() == 3);
    CHECK(j["text"].text() == "a\"b\\cA\n");
    CHECK(j["t"].number() == 0 && j["n"].text().empty() && j["t"].list().empty());
    for (const char* broken : {"", "{", "{\"a\"", "{\"a\":}", "[1,2", "\"open", "{\"a\":1}x", "tru", "{\"a\":\"\\u12\"}", "nan", "--1"}) {
        CHECK(Json::parse(broken).empty());
    }
    // Nobody can fill the memory of the game with depth.
    CHECK(Json::parse(std::string(100000, '[')).empty());
    const std::string text = Json::object().set("t", "x").set("name", "a\"\\\n").set("n", 7).set("b", true).write();
    const Json back = Json::parse(text);
    CHECK(back["name"].text() == "a\"\\\n" && back["n"].number() == 7 && back["b"].yes());
}

void largeNumbersHaveRoom() {
    CHECK(moneyText(0) == "0" && moneyText(-5) == "0" && moneyText(1234) == "1,234" && moneyText(99999) == "99,999");
    CHECK(moneyText(100000) == "100.0K" && moneyText(999999) == "999.9K" && moneyText(1000000) == "1.00M");
    CHECK(moneyText(1239999) == "1.23M" && moneyText(2147483647) == "2147.48M");
    CHECK(crowdText(-1) == "0" && crowdText(1) == "1" && crowdText(999) == "999" && crowdText(1000) == "1K" && crowdText(1299) == "1.2K" && crowdText(99999) == "99.9K");
    CHECK(crowdText(100900) == "100K" && crowdText(999999) == "999K" && crowdText(1000000) == "1M" && crowdText(1290000) == "1.2M");
    CHECK(withCommas(1234567) == "1,234,567" && withCommas(-1000) == "-1,000");
}

void matchMessagesSurvive() {
    NetRecord r;
    r.slot = 31;
    r.travel = Travel::kGliding;
    r.stance = Stance::kCrouch;
    r.aiming = r.reloading = true;
    r.healing = 2;
    r.pack = 3;
    r.held = Slot::kSide;
    r.gun = 17;
    r.back = 4;
    r.health = 123.0f;
    r.place = {-742.5f, 281.25f, 640.0f};  // the far end of the largest island
    r.yaw = -2.5f;
    r.pitch = 0.4f;
    r.heading = 3.0f;
    std::string bytes;
    r.write(&bytes);
    CHECK(bytes.size() == NetRecord::kBytes);
    const NetRecord back = NetRecord::read(reinterpret_cast<const uint8_t*>(bytes.data()));
    CHECK(back.slot == 31 && back.travel == r.travel && back.stance == r.stance && back.aiming && back.reloading && !back.sprinting && back.there);
    CHECK(back.healing == 2 && back.pack == 3 && back.held == r.held && back.gun == 17 && back.back == 4);
    CHECK(length(back.place - r.place) < 0.06f && std::fabs(back.health - 123.0f) < 1.0f);
    CHECK(std::fabs(back.yaw + 2.5f) < 0.001f && std::fabs(back.pitch - 0.4f) < 0.02f && std::fabs(back.heading - 3.0f) < 0.03f);
    {
        // Who sits in a boat, and what happened to a door.
        NetRecord boat;
        boat.travel = Travel::kDriving;
        boat.onBoat = true;
        std::string line;
        boat.write(&line);
        const NetRecord read = NetRecord::read(reinterpret_cast<const uint8_t*>(line.data()));
        CHECK(read.onBoat && !read.aiming && !read.onMotorcycle);
        NetEvent door;
        door.kind = NetEvent::kDoor;
        door.id = 1234;
        door.flags = 2;
        const std::string sent = door.write();
        NetEvent got;
        CHECK(sent.size() >= 4 && NetEvent::read(reinterpret_cast<const uint8_t*>(sent.data()) + sent.size() - 4, 4, &got) && got.kind == NetEvent::kDoor && got.id == 1234 && got.flags == 2);
    }
    // Events of any length and content are read without harm.
    uint32_t state = 5;
    for (int i = 0; i < 20000; ++i) {
        uint8_t noise[40];
        for (uint8_t& b : noise) {
            state = state * 1664525u + 1013904223u;
            b = static_cast<uint8_t>(state >> 24);
        }
        noise[0] = static_cast<uint8_t>(i % 24);
        NetEvent event;
        NetEvent::read(noise, static_cast<std::size_t>(i / 24 % 40), &event);
    }
    NetPlay play;
    for (int i = 0; i < 40; ++i) {
        play.feed(std::string(static_cast<std::size_t>(i), static_cast<char>(i % 3)));
    }
    CHECK(!play.on());
}

// Something like speech: tones that come and go, 0 to 1 in loudness.
float speechAt(double t, float loud) {
    const double word = std::fmod(t, 0.45);
    const double shape = word < 0.32 ? std::sin(word / 0.32 * 3.14159) : 0.0;
    double sum = 0.0;
    for (int k = 1; k < 9; ++k) {
        sum += std::sin(2.0 * 3.14159265 * 140.0 * k * t) / (1.0 + std::fabs(k - 4.0));
    }
    return static_cast<float>(sum * shape * 0.35 * loud);
}

void voicesStayClear() {
    for (const int rate : {16000, 48000, 44100}) {
        VoiceEncoder encoder;
        std::string piece;
        // A quiet room sends nothing.
        std::vector<int16_t> room;
        uint32_t n = 5;
        for (int i = 0; i < rate * 2; ++i) {
            n = n * 1664525u + 1013904223u;
            room.push_back(static_cast<int16_t>(static_cast<int>(n >> 25) - 64));
        }
        int silent = 0;
        for (std::size_t at = 0; at + 480 <= room.size(); at += 480) {
            encoder.feed(&room[at], 480, rate);
            while (encoder.take(&piece)) {
                ++silent;
            }
        }
        CHECK(silent == 0 && !encoder.speaking());
        // Speech arrives, quiet and loud ones about the same.
        for (const float loud : {0.05f, 0.8f}) {
            encoder.reset();
            VoiceLine line;
            int sent = 0;
            double energy = 0.0;
            float most = 0.0f;
            int heard = 0;
            std::vector<int16_t> part(static_cast<std::size_t>(rate / 100));
            std::vector<float> out(480 * 2);
            for (int block = 0; block < 400; ++block) {
                for (std::size_t i = 0; i < part.size(); ++i) {
                    part[i] = static_cast<int16_t>(speechAt((block * static_cast<double>(part.size()) + static_cast<double>(i)) / rate, loud) * 32000.0f);
                }
                encoder.feed(part.data(), part.size(), rate);
                while (encoder.take(&piece)) {
                    ++sent;
                    std::array<int16_t, kVoicePiece> samples;
                    CHECK(piece.size() == kVoiceBytes && decodeVoice(reinterpret_cast<const uint8_t*>(piece.data()), piece.size(), &samples));
                    line.push(samples);
                }
                std::fill(out.begin(), out.end(), 0.0f);
                line.render(out.data(), 480, 48000);
                for (const float s : out) {
                    CHECK(std::isfinite(s));
                    most = std::max(most, std::fabs(s));
                    energy += block > 100 ? static_cast<double>(s) * s : 0.0;
                    heard += block > 100 ? 1 : 0;
                }
            }
            CHECK(sent > 55 && sent < 68);
            const double level = std::sqrt(energy / heard);
            CHECK(level > 0.04 && level < 0.35 && most <= 1.05f);
            CHECK(line.waiting() < 0.6f);
        }
    }
    // What the codec changes is far below the voice itself.
    std::array<int16_t, kVoicePiece> from;
    std::array<int16_t, kVoicePiece> back;
    double voice = 0.0;
    double error = 0.0;
    std::string piece;
    for (int p = 0; p < 40; ++p) {
        for (std::size_t i = 0; i < kVoicePiece; ++i) {
            from[i] = static_cast<int16_t>(speechAt((p * static_cast<double>(kVoicePiece) + static_cast<double>(i)) / kVoiceRate, 0.6f) * 32000.0f);
        }
        encodeVoice(from.data(), &piece);
        CHECK(decodeVoice(reinterpret_cast<const uint8_t*>(piece.data()), piece.size(), &back));
        for (std::size_t i = 0; i < kVoicePiece; ++i) {
            voice += static_cast<double>(from[i]) * from[i];
            error += std::pow(static_cast<double>(from[i]) - back[i], 2.0);
        }
    }
    CHECK(voice / std::max(error, 1.0) > 100.0);  // 20 dB
    piece[2] = static_cast<char>(200);
    CHECK(!decodeVoice(reinterpret_cast<const uint8_t*>(piece.data()), piece.size(), &back));
    CHECK(!decodeVoice(reinterpret_cast<const uint8_t*>(piece.data()), 40, &back));
}

void talkingSurvives() {
    const Json room = Json::parse("{\"t\":\"room\",\"id\":5,\"seed\":9,\"team\":2,\"level\":1,\"map\":\"lighthouse\",\"slot\":2,\"host\":2,\"time\":-9000,\"begun\":false,"
                                 "\"who\":[{\"s\":2,\"n\":\"Me\"},{\"s\":3,\"n\":\"Dara\"},{\"s\":8,\"n\":\"Sok\"}],\"dead\":[]}");
    NetPlay net;
    net.begin(room);
    Talk talk;
    Mixer mixer;
    class Phone : public Host {
    public:
        std::vector<uint8_t> loadAsset(const char*) override { return {}; }
        std::string saveFile() const override { return {}; }
        std::string contentFolder() const override { return {}; }
        DownloadStatus downloadStatus() const override { return {}; }
        void startDownload() override {}
        void pauseDownload() override {}
        bool connectionCostsMoney() const override { return false; }
        int fastestScreen() const override { return 60; }
        int64_t today() const override { return 0; }
        uint32_t randomSeed() const override { return 1; }
        void quit() override {}
        void setMic(bool on) override { state = on ? next : MicState::kOff; }
        MicState micState() const override { return state; }
        void micTake(std::vector<int16_t>* to, int* rate) override {
            *rate = 16000;
            for (int i = 0; i < 1600; ++i) {
                to->push_back(static_cast<int16_t>(speechAt(static_cast<double>(at++) / 16000.0, 0.5f) * 32000.0f));
            }
        }
        MicState state = MicState::kOff;
        MicState next = MicState::kOn;
        long at = 0;
    } phone;
    std::array<Talk::Ear, NetPlay::kSlots> ears{};
    // Alone with bots nobody hears anything, and the microphone stays off.
    talk.begin(nullptr);
    talk.setMic(Talk::Range::kAll);
    talk.step(phone, mixer, ears, 0.1f);
    CHECK(phone.state == MicState::kOff && talk.mic() == Talk::Range::kOff && !talk.say("hi", true) && talk.lines().size() == 2);
    talk.begin(&net);
    CHECK(talk.say("  hello all  ", true) && talk.lines().back().text == "hello all" && !talk.say("   ", true));
    std::vector<std::string> out = net.takeOut();
    CHECK(out.size() == 1 && out[0] == std::string("\x02\x0C\x01", 3) + "hello all");
    // The server puts the slot in between.
    CHECK(net.feed(std::string("\x02\x0C\x00\x03", 4) + "come here") && net.feed(std::string("\x02\x0C\x01\x08", 4) + "hi\x01there"));
    NetEvent event;
    while (net.takeEvent(&event)) {
        CHECK(event.kind == NetEvent::kChat);
        talk.hear(event.a, event.flags != 0, event.text);
    }
    CHECK(talk.lines().size() == 3 && talk.lines()[1].friendly && talk.lines()[1].name == "Dara" && !talk.lines()[2].friendly && talk.lines()[2].text == "hi there");
    talk.mute(8, true);
    talk.hear(8, true, "again");
    CHECK(talk.lines().size() == 3 && talk.talkers().front() == 8);
    // The microphone only sends while it is on.
    talk.step(phone, mixer, ears, 0.1f);
    CHECK(net.takeOut().empty());
    talk.setMic(Talk::Range::kTeam);
    for (int i = 0; i < 10; ++i) {
        talk.step(phone, mixer, ears, 0.1f);
    }
    out = net.takeOut();
    CHECK(out.size() >= 14 && out.size() <= 17 && out[0].size() == 3 + kVoiceBytes && out[0][0] == 3 && out[0][1] == 0 && phone.state == MicState::kOn);
    // Voices: a friend is heard, a muted one is not.
    const auto from = [&](int slot, bool all, int count) {
        std::string frame = out[2];
        frame[1] = all ? 1 : 0;
        frame.insert(2, 1, static_cast<char>(slot));
        frame[3] = static_cast<char>(count);
        return frame;
    };
    for (int i = 0; i < 4; ++i) {
        CHECK(net.feed(from(3, false, i)) && net.feed(from(8, true, i)));
    }
    talk.step(phone, mixer, ears, 0.06f);
    CHECK(talk.speaks(3) && !talk.speaks(8));
    std::vector<float> sound(4800 * 2);
    mixer.render(sound.data(), 4800, 48000);
    CHECK(*std::max_element(sound.begin(), sound.end()) > 0.05f);
    talk.mute(8, false);
    talk.setListen(Talk::Range::kTeam);
    CHECK(net.feed(from(8, true, 9)));
    talk.step(phone, mixer, ears, 0.06f);
    CHECK(!talk.speaks(8));
    talk.setListen(Talk::Range::kAll);
    CHECK(net.feed(from(8, true, 10)));
    talk.step(phone, mixer, ears, 0.06f);
    CHECK(talk.speaks(8));
    // The player says no to the question of the phone.
    talk.setMic(Talk::Range::kOff);
    talk.step(phone, mixer, ears, 0.1f);
    CHECK(phone.state == MicState::kOff);
    phone.next = MicState::kRefused;
    talk.setMic(Talk::Range::kAll);
    talk.step(phone, mixer, ears, 0.1f);
    CHECK(talk.mic() == Talk::Range::kOff && talk.lines().back().slot < 0);
    // Everything ends with the match.
    phone.next = MicState::kOn;
    talk.setMic(Talk::Range::kAll);
    talk.step(phone, mixer, ears, 0.1f);
    CHECK(phone.state == MicState::kOn);
    talk.end(phone);
    CHECK(phone.state == MicState::kOff && !talk.possible());
}

void dancesFlow() {
    for (std::size_t d = 0; d < kDanceCount; ++d) {
        HeroPose before = dancePose(d, 0.0f);
        for (int i = 1; i < 60 * 45; ++i) {
            const HeroPose p = dancePose(d, static_cast<float>(i) / 60.0f);
            // Nothing jumps from one picture to the next. The robot is the fastest.
            const float most = d == 4 ? 0.75f : 0.36f;
            CHECK(std::isfinite(p.hips.y) && p.hips.y > 0.40f && p.hips.y < 1.75f && std::fabs(p.hips.y - before.hips.y) < 0.09f);
            CHECK(std::fabs(std::remainder(p.spin - before.spin, 6.2831853f)) < 0.5f && std::fabs(p.spineLean - before.spineLean) < most);
            for (int k = 0; k < 2; ++k) {
                CHECK(std::fabs(p.armSwing[k] - before.armSwing[k]) < most && std::fabs(p.armOut[k] - before.armOut[k]) < most && std::fabs(p.elbow[k] - before.elbow[k]) < most);
                CHECK(std::fabs(p.legSwing[k] - before.legSwing[k]) < most && std::fabs(p.knee[k] - before.knee[k]) < most && p.knee[k] > -0.05f);
            }
            before = p;
        }
    }
}

int main(int argc, char** argv) {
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
    ranksGoUpAndDown();
    seasonsFollowTheCalendar();
    diamondsBuySpecialThings();
    skinsAreKept();
    bothCharactersWearEverything();
    dragonLightsAreOnlyInTheDraw();
    wallsHideThings();
    graphicsFindTheirLevel();
    bonesAndSpringsStayCalm();
    charactersLoadFromFiles();
    saveFileIsWritten(folder);
    matchmakingFillsAndCancels();
    downloadsGoOnWhereTheyStopped(argv[1]);
    updatesAreReadWithCare(folder);
    mapsAreReadWithCare();
    if (argc > 2) {
        ourContentIsGood(argv[2], argv[1]);
    }
    damagedFontIsRefused();
    testJson();
    largeNumbersHaveRoom();
    matchMessagesSurvive();
    voicesStayClear();
    talkingSurvives();
    dancesFlow();
    return finishTests("core_tests");
}
