// Host-side renderer: runs the real firmware scenes into a 160x128 RGB565 canvas and writes
// pixel-exact PNG screenshots (scaled x4) of each screen and state.
//
//   render_screens <out-dir>     PNGs, plus "name crc32" lines on stdout
//   render_screens               only the "name crc32" lines (what the regression test compares)
#include <Adafruit_GFX.h>
#include <zlib.h>

#include <cstdio>
#include <functional>
#include <string>
#include <vector>

#include "buddy_dna.h"
#include "pet_world.h"
#include "pixel_art.h"
#include "sensors.h"
#include "ui_theme.h"

static void writePng(const std::string &path, const GFXcanvas16 &cv, int scale) {
    const int w = 160 * scale, h = 128 * scale;
    std::vector<unsigned char> raw;
    raw.reserve(static_cast<size_t>(h) * (w * 3 + 1));
    const uint16_t *buf = const_cast<GFXcanvas16 &>(cv).getBuffer();
    for (int y = 0; y < h; ++y) {
        raw.push_back(0);
        for (int x = 0; x < w; ++x) {
            const uint16_t c = buf[(y / scale) * 160 + (x / scale)];
            const unsigned char r = static_cast<unsigned char>(((c >> 11) & 0x1F) * 255 / 31);
            const unsigned char g = static_cast<unsigned char>(((c >> 5) & 0x3F) * 255 / 63);
            const unsigned char b = static_cast<unsigned char>((c & 0x1F) * 255 / 31);
            raw.push_back(r);
            raw.push_back(g);
            raw.push_back(b);
        }
    }
    uLongf zlen = compressBound(raw.size());
    std::vector<unsigned char> z(zlen);
    compress2(z.data(), &zlen, raw.data(), raw.size(), 9);
    z.resize(zlen);
    FILE *f = std::fopen(path.c_str(), "wb");
    auto be32 = [&](uint32_t v) { unsigned char b[4] = {(unsigned char)(v >> 24), (unsigned char)(v >> 16), (unsigned char)(v >> 8), (unsigned char)v}; std::fwrite(b, 1, 4, f); };
    auto chunk = [&](const char *type, const std::vector<unsigned char> &data) {
        be32(static_cast<uint32_t>(data.size()));
        std::vector<unsigned char> td(type, type + 4);
        td.insert(td.end(), data.begin(), data.end());
        std::fwrite(td.data(), 1, td.size(), f);
        be32(static_cast<uint32_t>(crc32(0, td.data(), static_cast<uInt>(td.size()))));
    };
    const unsigned char sig[8] = {137, 80, 78, 71, 13, 10, 26, 10};
    std::fwrite(sig, 1, 8, f);
    std::vector<unsigned char> ihdr = {(unsigned char)(w >> 24), (unsigned char)(w >> 16), (unsigned char)(w >> 8), (unsigned char)w,
                                       (unsigned char)(h >> 24), (unsigned char)(h >> 16), (unsigned char)(h >> 8), (unsigned char)h,
                                       8, 2, 0, 0, 0};
    chunk("IHDR", ihdr);
    chunk("IDAT", z);
    chunk("IEND", {});
    std::fclose(f);
}

constexpr uint32_t NOW = 100000;

struct Shot {
    PetWorld w;
    PersistentSave save;
    SensorSnapshot sens{};
    bool radar = false;
    uint32_t now = NOW;
};

static NearbyPeer makePeer(uint32_t id, uint8_t species, uint8_t palette, uint8_t stage) {
    NearbyPeer p{};
    p.active = true;
    p.closeCoPlay = true;
    p.deviceId24 = id;
    p.dna = generateBuddyDna(id);
    p.dna.species = species;
    p.dna.paletteIdx = palette;
    p.dnaPacked = packBuddyDna(p.dna);
    p.stage = stage;
    return p;
}

static void withFriends(Shot &s, uint8_t count) {
    static const uint8_t kSpecies[4] = {5, 4, 3, 1}, kPalette[4] = {2, 5, 1, 6};
    s.w.hasLiveBlePeer = true;
    s.w.coPlayPeerCount = count;
    for (uint8_t i = 0; i < count; ++i) {
        s.w.coPlayPeers[i] = makePeer(0x100U + i, kSpecies[i], kPalette[i], 2);
        s.w.coPlayPoses[i] = BuddyPose::IdleBreathe;
    }
    s.w.buddyX = count == 1 ? 42.0f : 80.0f;
    s.w.dockIdx = DOCK_FRIENDS;
}

static void showSecret(Shot &s, SecretId id, uint32_t ageMs) {
    s.w.activeSecret = id;
    s.w.secretStartMs = s.now - ageMs;
    s.w.secretUntilMs = s.w.secretStartMs + secretInfo(id).showMs;
}

int main(int argc, char **argv) {
    const std::string outDir = (argc > 1) ? argv[1] : "";
    GFXcanvas16 cv(160, 128);

    PersistentSave base{};
    base.adopted = true;
    base.dna = generateBuddyDna(0xC0FFEEU);
    base.dna.species = 0; // cat
    base.dna.paletteIdx = 0;
    base.dna.eyeStyle = 0;
    base.dna.headTrait = 1;
    base.stage = 3;
    base.stars = 40;
    base.fullness = 70;
    base.happiness = 60;
    base.friendCount = 3;
    for (int i = 0; i < 3; ++i) {
        base.friends[i].valid = true;
        base.friends[i].deviceId24 = 0x100U + static_cast<uint32_t>(i);
        base.friends[i].dnaPacked = makePeer(0x100U + i, static_cast<uint8_t>(5 - i), static_cast<uint8_t>(2 + i), 2).dnaPacked;
        base.friends[i].stage = 2;
        base.friends[i].meetCount = static_cast<uint16_t>(1 + i);
    }

    int failures = 0;
    const auto shot = [&](const std::string &name, const std::function<void(Shot &)> &setup) {
        Shot s{};
        s.save = base;
        petWorldInit(s.w, s.save, 42, 0);
        s.w.secretsMask = 0x0065;
        s.w.lastActivityMs = s.now;
        s.w.pose = s.save.adopted ? BuddyPose::IdleBreathe : BuddyPose::EggRock;
        setup(s);
        renderBuddyWorld(cv, s.w, s.save, s.sens, s.radar, s.w.coPlayPeerCount, s.now, s.now);
        if (!outDir.empty()) {
            writePng(outDir + "/" + name + ".png", cv, 4);
        }
        std::printf("%s %08lx\n", name.c_str(),
                    static_cast<unsigned long>(crc32(0, reinterpret_cast<const Bytef *>(cv.getBuffer()), 160 * 128 * 2)));
        for (int i = 0; i < 160 * 128; ++i) { // a scene that draws nothing is a bug
            if (cv.getBuffer()[i] != 0) return;
        }
        failures++;
    };

    // ---- Egg ----
    const auto egg = [](Shot &s, uint8_t taps) {
        s.save.adopted = false;
        s.save.stage = 0;
        s.w.mode = WorldMode::HatchingEgg;
        s.w.eggTaps = taps;
    };
    shot("egg_new", [&](Shot &s) { egg(s, 0); });
    shot("egg_tap", [&](Shot &s) { egg(s, 2); s.w.lastEggTapMs = s.now - 120; });
    shot("egg_almost", [&](Shot &s) { egg(s, 4); s.now += BLINK_MS; });
    shot("egg_with_motion_sensor", [&](Shot &s) { egg(s, 4); s.now += BLINK_MS; s.sens.imuOnline = true; s.sens.rollDeg = 14; });
    shot("hatched", [](Shot &s) { s.save.stage = 1; s.save.stars = 1; s.w.hatchedMs = s.now - 420; s.w.pose = BuddyPose::EvolvingHalo; });

    // ---- Home ----
    shot("home_baby_hungry", [](Shot &s) { s.save.stage = 1; s.save.stars = 5; s.save.fullness = 30; s.w.needCue = NeedCue::HungryBerry; });
    shot("home_day", [](Shot &s) { s.w.dockIdx = DOCK_MUSIC; });
    shot("home_dusk_tilted", [](Shot &s) { s.w.sky = SkyPhase::Dusk; s.w.lean = -0.9f; s.w.gazeX = -2; s.w.dockIdx = DOCK_CARE; });
    shot("home_night", [](Shot &s) { s.w.sky = SkyPhase::Night; s.w.needCue = NeedCue::SleepyMoon; s.w.pose = BuddyPose::YawnStretch; });
    shot("home_asleep", [](Shot &s) { s.w.sky = SkyPhase::Night; s.w.sleeping = true; s.w.pose = BuddyPose::SleepingZzz; });
    shot("home_dock_label", [](Shot &s) { s.w.dockPrevIdx = DOCK_FEED; s.w.dockIdx = DOCK_MUSIC; s.w.dockMovedMs = s.now - 300; });
    shot("home_dock_ring", [](Shot &s) { s.w.dockIdx = DOCK_CARE; s.w.dockActivatedMs = s.now - 160; s.w.warmAuraUntilMs = s.now + 1800; s.w.heartBurstUntilMs = s.now + 900; s.w.pose = BuddyPose::WarmGlow; });
    shot("home_dizzy", [](Shot &s) { s.w.pose = BuddyPose::DizzyStars; });
    shot("home_dandelion", [](Shot &s) { s.w.pose = BuddyPose::CuriousTilt; s.w.dandelionUntilMs = s.now + 1300; });
    shot("home_peekaboo", [](Shot &s) { s.w.pose = BuddyPose::CoverEyes; });
    shot("home_party_code", [](Shot &s) { s.w.partyCodeStep = 3; s.w.lastPartyCodeMs = s.now - 200; s.w.dockIdx = DOCK_FRIENDS; });
    shot("home_alone_lively", [](Shot &s) { s.w.socialJoined = false; s.w.ambientBuzzLevel = 1; s.w.ambientBuzzKind = AmbientBuzzKind::SoloWild; s.w.pose = BuddyPose::CuriousTilt; });
    shot("home_alone_party", [](Shot &s) { s.w.socialJoined = false; s.w.ambientBuzzLevel = 2; s.w.ambientBuzzKind = AmbientBuzzKind::GroupParty; s.w.pose = BuddyPose::DancingSway; });
    shot("home_hold_leave", [](Shot &s) { s.w.socialHoldPct = 60; });
    shot("home_hold_join", [](Shot &s) { s.w.socialJoined = false; s.w.socialHoldPct = 40; s.w.socialHoldJoining = true; });
    shot("wipe_into_music", [](Shot &s) { s.w.mode = WorldMode::GameMusicEcho; s.w.modeChangedMs = s.now - 60; s.w.modeOriginX = static_cast<int16_t>(dockIconX(DOCK_MUSIC)); });
    shot("wipe_back_home", [](Shot &s) { s.w.modeChangedMs = s.now - 60; s.w.modeOriginX = static_cast<int16_t>(dockIconX(DOCK_FEED)); s.w.modeLeaving = true; });

    // ---- Day-dreams: how to find the secrets ----
    for (uint8_t raw = 1; raw <= SECRET_COUNT; ++raw) {
        char name[24];
        std::snprintf(name, sizeof(name), "hint_%02u", raw);
        shot(name, [&](Shot &s) { s.w.hintSecret = static_cast<SecretId>(raw); s.w.hintStartMs = s.now - 500; s.w.hintUntilMs = s.now + 4000; });
    }
    for (SecretId id : {SecretId::SnowGlobe, SecretId::MoleKnock}) {
        shot(id == SecretId::SnowGlobe ? "hint_07_with_motion_sensor" : "hint_08_with_motion_sensor", [&](Shot &s) {
            s.sens.imuOnline = true;
            s.w.hintSecret = id;
            s.w.hintStartMs = s.now - 500;
            s.w.hintUntilMs = s.now + 4000;
        });
    }

    // ---- Friends ----
    shot("duo", [](Shot &s) { withFriends(s, 1); s.w.interactionHeat = 30; s.w.heatLevel = 1; });
    shot("duo_wave", [](Shot &s) { withFriends(s, 1); s.w.interactionHeat = 45; s.w.heatLevel = 1; s.w.pose = BuddyPose::WavingFriend; s.w.coPlayPoses[0] = BuddyPose::WavingFriend; s.w.lastActorSlot = 0; s.w.lastActorMs = s.now - 100; s.w.heartBurstUntilMs = s.now + 500; });
    shot("duo_gift", [](Shot &s) { withFriends(s, 1); s.w.flyingGift.active = true; s.w.flyingGift.progress = 0.45f; s.w.flyingGift.colorIdx = 1; });
    shot("trio", [](Shot &s) { withFriends(s, 2); s.w.interactionHeat = 20; });
    shot("trio_party", [](Shot &s) { withFriends(s, 2); s.w.interactionHeat = 85; s.w.heatLevel = 2; s.w.pose = BuddyPose::DancingSway; });
    shot("five_consoles", [](Shot &s) { withFriends(s, 4); s.w.interactionHeat = 60; s.w.heatLevel = 2; s.w.pose = BuddyPose::DancingSway; });
    for (uint8_t n = 1; n <= 2; ++n) {
        shot(n == 1 ? "duo_asleep" : "trio_asleep", [&](Shot &s) { withFriends(s, n); s.w.sleeping = true; s.w.pose = BuddyPose::SleepingZzz; s.w.coPlayPoses[0] = n == 1 ? BuddyPose::IdleBreathe : BuddyPose::SleepingZzz; });
    }
    shot("visitor", [](Shot &s) { s.w.soloVisitorActive = true; s.w.soloVisitorDna = generateBuddyDna(9); s.w.soloVisitorDna.species = 1; s.w.buddyX = 42; s.w.peerPose = BuddyPose::HappyBounce; });

    // ---- Feeding ----
    const auto feed = [](Shot &s) {
        s.w.mode = WorldMode::GameFeedCount;
        s.w.pose = BuddyPose::EatingOpen;
        const uint8_t order[5] = {1, 0, 1, 0, 1};
        for (int i = 0; i < 5; ++i) s.w.order[i] = order[i];
        s.w.targetBerryCount = 4;
        s.w.fedBerryCount = 1;
        s.w.targetBerryColor = 0;
        s.w.buddyX = 70;
        for (int i = 0; i < 3; ++i) {
            s.w.berries[i].active = true;
            s.w.berries[i].x = static_cast<float>(30 + i * 50);
            s.w.berries[i].y = static_cast<float>(34 + i * 14);
            s.w.berries[i].colorIdx = static_cast<uint8_t>(i);
        }
    };
    shot("feed", feed);
    shot("feed_caught", [&](Shot &s) { feed(s); s.w.fedBerryCount = 2; s.w.targetBerryColor = 1; s.w.feedCaughtMs = s.now - 180; s.w.feedCaughtX = 74; s.w.pose = BuddyPose::ChewingPuff; });
    shot("feed_jump_golden", [&](Shot &s) { feed(s); s.w.feedJumpMs = s.now - 200; s.w.golden.active = true; s.w.golden.x = 96; s.w.golden.y = 44; });
    shot("feed_done", [&](Shot &s) { feed(s); s.w.fedBerryCount = 4; s.w.feedCelebrateUntilMs = s.now + 900; s.w.heartBurstUntilMs = s.now + 900; s.w.feedCaughtMs = s.now - 500; s.w.pose = BuddyPose::BellyPat; });
    shot("feed_giant", [&](Shot &s) { feed(s); showSecret(s, SecretId::GoldenApple, 900); s.w.giantUntilMs = s.w.secretUntilMs; });

    // ---- Music ----
    // `at`: eighths of the song that have gone by; without `on` it waits there for a press.
    const auto music = [](Shot &s, uint8_t song = 0, float at = 8, bool on = false) {
        s.w.mode = WorldMode::GameMusicEcho;
        s.w.songIdx = song;
        s.w.songOriginMs = s.now - static_cast<uint32_t>(at * static_cast<float>(EIGHTH_MS));
        s.w.songUntil = on ? songEighths(song) : static_cast<uint8_t>(at);
        s.w.songStep = songStepAt(song, static_cast<uint8_t>(on ? at + 1 : at));
    };
    const auto band = [&](Shot &s, uint8_t friends, uint8_t rank, uint8_t song, float at) {
        music(s, song, at, true);
        withFriends(s, friends);
        s.w.bandPlaying = true;
        s.w.bandSize = static_cast<uint8_t>(friends + 1U);
        s.w.bandRank = rank;
        for (uint8_t k = 0; k < friends; ++k) s.w.bandRankOf[k] = static_cast<uint8_t>(k < rank ? k : k + 1);
        s.w.songUntil = bandSongCycle(song);
        s.w.songStep = songStepAt(song, static_cast<uint8_t>(std::max(0.0f, at + 1 - s.w.songEntry())));
        s.w.pose = BuddyPose::DancingSway;
    };
    shot("music", [&](Shot &s) { music(s); });
    shot("music_note", [&](Shot &s) { music(s, 0, 8.3f, true); s.w.noteHitMs = s.now - 90; s.w.noteHitDegree = 6; s.w.activeNotePad = PAD_UP; s.w.noteHighlightUntilMs = s.now + 200; s.w.pose = BuddyPose::HappyBounce; });
    shot("music_quick_and_long", [&](Shot &s) { music(s, 3, 57.5f, true); });
    shot("music_two_tigers", [&](Shot &s) { music(s, SONG_TWO_TIGERS, 46); });
    shot("music_spell", [&](Shot &s) { music(s); const uint8_t pads[4] = {PAD_RIGHT, PAD_UP, PAD_LEFT, PAD_RIGHT}; s.w.melody = matchSecretMelody(pads, 4); });
    shot("band_my_melody", [&](Shot &s) { band(s, 2, 1, 0, 33.2f); s.w.noteHitMs = s.now - 60; s.w.noteHitDegree = 5; });
    shot("band_my_bass", [&](Shot &s) { band(s, 2, 1, 2, 4.6f); });
    shot("band_two", [&](Shot &s) { band(s, 1, 0, 1, 18.6f); s.w.phraseClearUntilMs = s.now + 500; });
    shot("band_round", [&](Shot &s) { band(s, 2, 1, SONG_TWO_TIGERS, 29.5f); });
    shot("band_round_my_turn_comes", [&](Shot &s) { band(s, 2, 2, SONG_TWO_TIGERS, 28.0f); });
    shot("band_five", [&](Shot &s) { band(s, 4, 2, 3, 3.5f); });
    shot("band_applause", [&](Shot &s) { band(s, 2, 1, 1, 66); s.w.heartBurstUntilMs = s.now + 900; s.w.phraseClearUntilMs = s.now + 900; s.w.pose = BuddyPose::HappyBounce; });
    shot("band_waits", [&](Shot &s) { band(s, 2, 0, 0, 16); s.w.bandPlaying = false; s.w.songUntil = 16; s.w.songStep = songStepAt(0, 16); });

    // ---- Me ----
    const auto me = [](Shot &s, uint8_t page) { s.w.mode = WorldMode::AlbumCard; s.w.mePage = page; s.w.mePageMs = 1; };
    shot("me_card", [&](Shot &s) { me(s, ME_PAGE_CARD); s.save.stage = 2; s.save.stars = 24; });
    shot("me_stickers_found", [&](Shot &s) { me(s, ME_PAGE_STICKERS); s.w.stickerCursor = 2; });
    shot("me_stickers_hint", [&](Shot &s) { me(s, ME_PAGE_STICKERS); s.w.stickerCursor = 7; });
    shot("me_stickers_melody_hint", [&](Shot &s) { me(s, ME_PAGE_STICKERS); s.w.stickerCursor = 1; });
    shot("me_friends", [&](Shot &s) { me(s, ME_PAGE_FRIENDS); withFriends(s, 1); });
    shot("me_no_friends", [&](Shot &s) { me(s, ME_PAGE_FRIENDS); s.save.friendCount = 0; for (FriendRecord &r : s.save.friends) r = FriendRecord{}; });
    shot("me_reset_hold", [&](Shot &s) { me(s, ME_PAGE_CARD); s.w.resetHoldPct = 60; });
    shot("reset_confirm", [](Shot &s) { s.w.mode = WorldMode::ResetConfirm; });

    // ---- Secrets: early and late in every show ----
    static const char *const kSecretNames[SECRET_COUNT] = {
        "tigers", "lambs", "meteors", "fireflies", "shades", "supernova",
        "snow",   "mole",  "peekers", "whale",     "giant",  "fireworks",
    };
    for (uint8_t raw = 1; raw <= SECRET_COUNT; ++raw) {
        const SecretId id = static_cast<SecretId>(raw);
        for (int part = 0; part < 2; ++part) {
            char name[40];
            std::snprintf(name, sizeof(name), "secret_%02u_%s_%c", raw, kSecretNames[raw - 1], 'a' + part);
            shot(name, [&](Shot &s) {
                showSecret(s, id, part == 0 ? 700U : secretInfo(id).showMs * 6U / 10U);
                s.w.pose = BuddyPose::HappyBounce;
                if (id == SecretId::CoolShadesParty) s.w.pose = BuddyPose::DancingSway;
                if (id == SecretId::MoleKnock) { s.w.moleSpot = part == 0 ? 0 : 2; s.w.moleSpotMs = s.now - (part == 0 ? 70 : 600); s.w.pose = BuddyPose::CuriousTilt; }
                if (id == SecretId::DreamWhale) { s.w.sleeping = true; s.w.pose = BuddyPose::SleepingZzz; s.w.sky = SkyPhase::Night; }
                if (id == SecretId::GoldenApple) s.w.giantUntilMs = s.w.secretUntilMs;
                if (id == SecretId::FriendFireworks) { withFriends(s, 1); s.w.interactionHeat = 90; s.w.heatLevel = 2; s.now += static_cast<uint32_t>(part) * 700U; }
            });
        }
    }
    shot("sticker_card", [](Shot &s) { showSecret(s, SecretId::MeteorShower, 600); s.w.cardSecret = SecretId::MeteorShower; s.w.cardStartMs = s.now - 600; s.w.pose = BuddyPose::HappyBounce; });

    // ---- Every kind of Buddy: at rest, and in the poses that change its drawing ----
    const auto kind = [](Shot &s, uint8_t sp, BuddyPose pose) {
        s.save.dna.species = sp;
        s.save.dna.paletteIdx = (sp * 5U + sp / 8U) % BUDDY_PALETTE_COUNT;
        s.save.dna.headTrait = sp % 6;
        s.save.dna.eyeStyle = sp % 3;
        s.w.pose = pose;
        s.w.sleeping = pose == BuddyPose::SleepingZzz;
    };
    struct Act { const char *name; BuddyPose pose; bool shades; };
    for (const Act &act : {Act{"jump", BuddyPose::HappyBounce, false}, Act{"sing", BuddyPose::SingingNote, false},
                           Act{"eat", BuddyPose::EatingOpen, false}, Act{"hide", BuddyPose::CoverEyes, false},
                           Act{"dizzy", BuddyPose::DizzyStars, false}, Act{"sleep", BuddyPose::SleepingZzz, false},
                           Act{"shades", BuddyPose::DancingSway, true}}) {
        for (uint8_t sp = 0; sp < BUDDY_SPECIES_COUNT; ++sp) {
            char name[40];
            std::snprintf(name, sizeof(name), "act_%s_%02u", act.name, static_cast<unsigned>(sp));
            shot(name, [&](Shot &s) { kind(s, sp, act.pose); if (act.shades) showSecret(s, SecretId::CoolShadesParty, 1500); });
        }
    }
    // Animals seen from the side turn towards their friends.
    const auto party = [&](const char *name, uint8_t me, std::vector<uint8_t> others) {
        shot(name, [&](Shot &s) {
            withFriends(s, static_cast<uint8_t>(others.size()));
            for (size_t i = 0; i < others.size(); ++i) s.w.coPlayPeers[i].dna.species = others[i];
            s.save.dna.species = me;
            s.save.dna.paletteIdx = 4;
            s.w.gazeX = 2;
        });
    };
    party("duo_duck_goose", 11, {12});
    party("duo_snail_turtle", 16, {17});
    party("trio_slime_owl_mushroom", 7, {15, 13});
    party("trio_octopus_snail_axolotl", 14, {16, 6});
    party("five_new_faces", 9, {8, 10, 12, 17});
    for (uint8_t sp = 0; sp < BUDDY_SPECIES_COUNT; ++sp) {
        char name[40];
        std::snprintf(name, sizeof(name), "kind_%02u", static_cast<unsigned>(sp));
        shot(name, [&](Shot &s) { kind(s, sp, BuddyPose::IdleBreathe); });
    }
    if (failures != 0) {
        std::fprintf(stderr, "%d empty screens\n", failures);
    }
    return failures == 0 ? 0 : 1;
}
