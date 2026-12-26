// Plays with one console like a child would. "Defect n" refers to the numbered list "审查发现" in docs/DESIGN.md.

#include <algorithm>
#include <cmath>
#include <set>

#include "check.h"
#include "sim.h"
#include "ui_theme.h"

namespace {

using Mode = WorldMode;

void play(Console &c, std::initializer_list<uint8_t> pads) {
    for (uint8_t p : pads) {
        c.tap(p == PAD_LEFT ? Btn::Left : p == PAD_DOWN ? Btn::Down : p == PAD_RIGHT ? Btn::Right : Btn::Up, 220);
    }
}

void openMusic(Console &c) {
    c.w.dockIdx = DOCK_MUSIC;
    c.tap(Btn::A);
    CHECK(c.w.mode == Mode::GameMusicEcho);
}

// ---- Egg ----

void egg_hatches_by_tapping_or_shaking() {
    Console tapped = Console::egg();
    for (int i = 0; i < 4; ++i) {
        CHECK(tapped.tap(Btn::A) == SoundEffect::EggCrackTap);
        CHECK(tapped.w.mode == Mode::HatchingEgg);
    }
    CHECK(tapped.tap(Btn::A) == SoundEffect::HatchBloom);
    CHECK(tapped.save.adopted && tapped.w.mode == Mode::MainStage);
    CHECK_EQ(tapped.save.stars, 1);

    Console shaken = Console::egg();
    for (int i = 0; i < 5; ++i) {
        shaken.shake();
        shaken.run(700);
    }
    CHECK(shaken.save.adopted);

    Console alone = Console::egg();
    alone.run(8000);
    const int beats = alone.count(SoundEffect::EggHeartbeat);
    alone.run(60000);
    CHECK_EQ(alone.count(SoundEffect::EggHeartbeat), beats); // silent on the desk
}

// ---- Home ----

void buttons_at_home() {
    Console c = Console::adopted();
    // Menu steps climb the scale.
    float last = 0.0f;
    c.w.dockIdx = DOCK_FRIENDS;
    for (int i = 0; i < DOCK_COUNT; ++i) {
        c.press(Btn::Right);
        CHECK(c.out.sfx == SoundEffect::UiMove);
        CHECK_EQ(c.w.dockIdx, i);
        CHECK(c.out.sfxPitchMul > last);
        last = c.out.sfxPitchMul;
        c.run(100);
    }
    CHECK(c.tap(Btn::Up) == SoundEffect::PetHappyCoo);
    // B answers when it is let go, because holding it means something else.
    c.down(Btn::B);
    c.step();
    CHECK(c.out.sfx == SoundEffect::None);
    c.release(Btn::B);
    c.step();
    CHECK(c.out.sfx == SoundEffect::PetCuriousTilt);
    c.run(1500);
    c.hold(Btn::B, 2000);
    CHECK(c.out.sfx == SoundEffect::None);
    CHECK(c.w.socialJoined);
    // Holding UP strokes it.
    c.run(1500);
    c.hold(Btn::Up, 3000);
    CHECK(c.count(SoundEffect::PetWarmPurr) >= 2);
    // DOWN opens the pages, B closes them.
    c.tap(Btn::Down);
    CHECK(c.w.mode == Mode::AlbumCard);
    c.tap(Btn::B);
    CHECK(c.w.mode == Mode::MainStage);
}

// Defect 1: 35 taps on the heart used to raise a baby to the last stage in 8 seconds.
void growing_up_takes_real_play() {
    Console c = Console::adopted(4321, 1);
    c.w.dockIdx = DOCK_CARE;
    for (int i = 0; i < 60; ++i) c.tap(Btn::A, 140);
    CHECK(c.save.stars <= 3);
    CHECK_EQ(c.save.stage, 1);
    // Playing for real pays.
    const uint16_t before = c.save.stars;
    c.w.dockIdx = DOCK_FEED;
    c.tap(Btn::A);
    CHECK(c.w.mode == Mode::GameFeedCount);
    for (int f = 0; f < 6000 && c.w.ordersDone < 1; ++f) {
        c.sens.rollDeg = 0.0f;
        const FallingBerry *want = nullptr;
        for (const FallingBerry &b : c.w.berries) {
            if (b.active && b.bounceUntilMs == 0 && b.colorIdx == c.w.targetBerryColor) want = &b;
        }
        c.btn.left = want != nullptr && want->x < c.w.buddyX - 4.0f;
        c.btn.right = want != nullptr && want->x > c.w.buddyX + 4.0f;
        c.step();
    }
    CHECK_EQ(c.w.ordersDone, 1);
    CHECK(c.save.stars >= before + 3);
}

// Defect 6: in a cool room it shivered half the time, even right after a hug.
void a_hug_lasts() {
    Console c = Console::adopted();
    c.sens.tempCelsius = 17.0f;
    c.run(3000);
    CHECK(c.w.needCue == NeedCue::WantHug);
    c.w.dockIdx = DOCK_CARE;
    c.tap(Btn::A);
    int shivering = 0, frames = 0;
    c.everyFrame = [&](Console &x) {
        ++frames;
        shivering += x.w.pose == BuddyPose::ChillyShiver;
    };
    for (int i = 0; i < 6; ++i) {
        c.run(20000);
        c.tap(Btn::Left);
    }
    CHECK_EQ(shivering, 0);
    CHECK(c.w.needCue != NeedCue::WantHug);
    // Hours later it may ask again, but shows it only now and then.
    c.everyFrame = nullptr;
    c.run(150000);
}

// In a warm room it used to ask for a hug never at all.
void it_misses_you_after_a_while() {
    Console c = Console::adopted();
    c.save.fullness = c.save.happiness = 100;
    int asked = 0, shivering = 0;
    c.everyFrame = [&](Console &x) {
        x.save.fullness = x.save.happiness = 100;
        asked += x.w.needCue == NeedCue::WantHug;
        shivering += x.w.pose == BuddyPose::ChillyShiver;
    };
    for (int i = 0; i < 9; ++i) { // somebody plays, but nobody cuddles
        c.run(60000);
        c.tap(Btn::Left);
    }
    CHECK_EQ(asked, 0);
    for (int i = 0; i < 2; ++i) {
        c.run(60000);
        c.tap(Btn::Left);
    }
    CHECK(c.w.needCue == NeedCue::WantHug);
    CHECK_EQ(shivering, 0); // it is not cold
    c.w.dockIdx = DOCK_CARE;
    c.tap(Btn::A);
    asked = 0;
    for (int i = 0; i < 9; ++i) {
        c.run(60000);
        c.tap(Btn::Left);
    }
    CHECK_EQ(asked, 0);
}

// Defect 7: in a dim room the waking Buddy looked asleep most of the time.
void a_dim_room_makes_it_yawn_not_sleep() {
    Console c = Console::adopted();
    c.sens.ambientLightPct = 14;
    int asleep = 0, yawning = 0, frames = 0;
    c.everyFrame = [&](Console &x) {
        ++frames;
        asleep += x.w.pose == BuddyPose::SleepingZzz;
        yawning += x.w.pose == BuddyPose::YawnStretch;
    };
    for (int i = 0; i < 12; ++i) {
        c.run(5000);
        c.tap(Btn::Right);
    }
    CHECK_EQ(asleep, 0);
    CHECK(yawning > 0 && yawning < frames / 4);
}

void it_sleeps_when_tucked_in_or_left_alone() {
    Console c = Console::adopted();
    c.w.dockIdx = DOCK_SLEEP;
    CHECK(c.tap(Btn::A) == SoundEffect::PetSleepYawn);
    CHECK(c.w.sleeping);
    c.run(2000);
    CHECK(c.out.ledMode == LedMode::Off);
    c.tap(Btn::Left);
    CHECK(!c.w.sleeping);
    CHECK_EQ(c.w.dockIdx, DOCK_SLEEP); // the button that woke it does nothing else
    c.run(200000);
    CHECK(c.w.sleeping);
    // Put down in the middle of a game it goes home by itself and takes its nap there.
    for (uint8_t item : {DOCK_FEED, DOCK_MUSIC}) {
        c.tap(Btn::B);
        c.w.dockIdx = item;
        c.tap(Btn::A);
        CHECK(c.w.mode != Mode::MainStage);
        c.run(200000);
        CHECK(c.w.mode == Mode::MainStage && c.w.sleeping);
    }
}

void peekaboo_and_warm_hands() {
    Console c = Console::adopted();
    c.sens.peekabooHidden = true;
    c.step();
    CHECK(c.w.pose == BuddyPose::CoverEyes && c.out.sfx == SoundEffect::PetPeekabooHide);
    c.run(500);
    c.sens.peekabooHidden = false;
    c.step();
    CHECK(c.w.pose == BuddyPose::PeekabooJump && c.out.sfx == SoundEffect::PetPeekabooPop);
    c.run(3000);
    c.sens.handWarming = true;
    c.step();
    CHECK(c.w.pose == BuddyPose::WarmGlow && c.out.sfx == SoundEffect::PetWarmPurr);
}

void it_grows_up_and_never_shrinks() {
    Console c = Console::adopted(4321, 1);
    c.save.stars = 13;
    c.shake();
    c.run(800);
    c.shake(); // a new secret: 5 stars
    CHECK_EQ(c.save.stage, 2);
    CHECK(c.out.sfx == SoundEffect::PetEvolveStar && c.w.pose == BuddyPose::EvolvingHalo);
    CHECK(c.w.activeSecret == SecretId::SnowGlobe);
    c.save.stage = 3; // a pet from a firmware with other thresholds
    c.save.stars = 20;
    c.w.lastCareStarMs = 0;
    c.run(12000);
    c.peekaboo();
    CHECK_EQ(c.save.stage, 3);
    CHECK(c.out.sfx == SoundEffect::PetPeekabooPop);
}

// ---- Feeding ----

void feeding_game() {
    Console c = Console::adopted();
    c.w.dockIdx = DOCK_FEED;
    c.tap(Btn::A);
    CHECK(c.w.mode == Mode::GameFeedCount);
    // What it is waiting for is always on its way.
    for (int f = 0; f < 2000; ++f) {
        c.step();
        if (c.w.feedCelebrateUntilMs != 0) continue;
        const bool coming = std::any_of(std::begin(c.w.berries), std::end(c.w.berries), [&](const FallingBerry &b) {
            return b.active && b.colorIdx == c.w.targetBerryColor;
        });
        const bool bouncing = std::any_of(std::begin(c.w.berries), std::end(c.w.berries),
                                          [](const FallingBerry &b) { return b.bounceUntilMs != 0; });
        CHECK(coming || bouncing);
    }
    // A jump reaches further: 26 px away is missed standing and caught jumping.
    for (bool jump : {false, true}) {
        c.w.feedCelebrateUntilMs = 0;
        c.w.targetBerryCount = 5;
        c.w.fedBerryCount = 0;
        c.w.buddyX = 80.0f;
        c.w.feedJumpMs = 0;
        c.w.giantUntilMs = 0;
        for (FallingBerry &b : c.w.berries) b.active = false;
        c.w.golden.active = false;
        c.w.berries[0].active = true;
        c.w.berries[0].bounceUntilMs = 0;
        c.w.berries[0].colorIdx = c.w.targetBerryColor;
        c.w.berries[0].x = 106.0f;
        c.w.berries[0].y = 70.0f;
        if (jump) {
            c.press(Btn::A);
        } else {
            c.step();
        }
        CHECK_EQ(c.w.fedBerryCount, jump ? 1 : 0);
    }
    c.tap(Btn::B);
    CHECK(c.w.mode == Mode::MainStage);
}

// ---- Music ----

// Melody notes of a song as MIDI, in order.
std::vector<int> tuneOf(uint8_t song) {
    std::vector<int> tune;
    for (uint8_t i = 0; i < songLength(song); ++i) {
        const SongNote n = songNoteAt(song, i);
        const Voicing v = melodyVoicing(n.degree, songHarmonyAt(song, n.at));
        tune.push_back(v.top ? v.top : v.mid ? v.mid : v.root);
    }
    return tune;
}

void check_melody(const std::vector<Heard> &heard, uint8_t song, size_t from = 0) {
    const std::vector<int> tune = tuneOf(song);
    CHECK(heard.size() >= from + tune.size());
    for (size_t i = 0; i < tune.size() && from + i < heard.size(); ++i) CHECK_EQ(heard[from + i].pitch(), tune[i]);
}

// Somebody who takes her time: every press brings the next note, and the song waits in between.
void pressing_a_plays_whole_songs() {
    Console c = Console::adopted();
    openMusic(c);
    c.notes.clear();
    int presses = 0;
    while (c.w.songIdx == 0 && presses < 100) {
        const size_t before = c.melody().size();
        c.press(Btn::A);
        CHECK_EQ(c.melody().size(), before + 1);
        if (c.melody().size() > before) CHECK(c.now - c.melody().back().atMs <= 40); // at once
        c.run(1400);
        ++presses;
        CHECK(c.w.activeSecret == SecretId::None); // nothing ever interrupts the song
        CHECK(c.w.songIdx == 1 || c.w.songSounded == c.w.songUntil);
    }
    CHECK_EQ(presses, songLength(0));
    check_melody(c.melody(), 0);
    CHECK_EQ(c.w.songIdx, 1); // straight on to the next one
    CHECK_EQ(c.w.songStep, 0);
    CHECK_EQ(c.count(PeerAction::SingNote), songLength(0));
    c.press(Btn::A);
    CHECK_EQ(c.melody().back().pitch(), 76); // Freude, ...
}

// Measured on the consoles: children press A four or five times a second. The song used to be over in nine
// seconds; now it keeps its time, and the presses in between sprinkle bells over it.
void mashing_a_keeps_the_beat() {
    for (uint32_t gap : {100U, 140U, 200U, 220U, 260U, 320U}) {
        Console c = Console::adopted();
        openMusic(c);
        c.notes.clear();
        int presses = 0;
        while (c.w.songIdx == 0 && presses < 400) {
            const size_t before = c.notes.size();
            c.down(Btn::A);
            c.step();
            c.step();
            c.release(Btn::A);
            c.run(gap - 40);
            ++presses;
            // Something always sounds in answer: a bell, or the note the press was meant for.
            CHECK(c.notes.size() > before || std::abs(int(c.melody().back().atMs - (c.now - gap))) <= 80);
        }
        const std::vector<Heard> tune = c.melody();
        check_melody(tune, 0);
        for (size_t i = 1; i < tune.size() && i < songLength(0); ++i) {
            const int length = static_cast<int>(tune[i].atMs - tune[i - 1].atMs), written = songNoteAt(0, static_cast<uint8_t>(i - 1)).eighths * 300;
            CHECK(std::abs(length - written) <= 62);
        }
        if (gap == 220) std::printf("  %d presses, %.1f s for 28.8 s of music, %zu bells\n", presses,
                                    (tune.back().atMs - tune.front().atMs + 1200) / 1000.0, c.notes.size() - tune.size());
    }
}

// Tapping along with the music, not exactly in time.
void tapping_along_keeps_the_time_of_the_child() {
    for (uint32_t gap : {520U, 600U, 700U, 900U}) {
        Console c = Console::adopted();
        openMusic(c);
        c.notes.clear();
        uint32_t r = gap;
        for (int i = 0; i < 24; ++i) {
            r = r * 1664525U + 1013904223U;
            c.press(Btn::A);
            c.run(gap - 20 + ((r >> 28) % 5) * 20 - 40);
        }
        const std::vector<Heard> tune = c.melody();
        const std::vector<int> want = tuneOf(0);
        CHECK(tune.size() >= 18);
        for (size_t i = 0; i < tune.size(); ++i) CHECK_EQ(tune[i].pitch(), want[i]);
    }
}

// The quick notes belong to the beat before them: a child who taps the beat hears the song as it is written.
void one_press_brings_a_whole_beat() {
    Console c = Console::adopted();
    c.w.songIdx = 3; // Jasmine
    openMusic(c);
    c.notes.clear();
    for (int i = 0; i < 4; ++i) {
        c.press(Btn::A);
        c.run(580);
    }
    const std::vector<Heard> tune = c.melody();
    CHECK_EQ(tune.size(), 7);
    const uint32_t at[7] = {0, 600, 900, 1200, 1500, 1800, 2100};
    for (size_t i = 0; i < 7 && i < tune.size(); ++i) CHECK(std::abs(int(tune[i].atMs - tune[0].atMs) - int(at[i])) <= 20);
    // And the music box plays underneath, softer.
    int under = 0;
    for (const Heard &h : c.notes) {
        under += h.tone.lead ? 0 : 1;
        if (!h.tone.lead) CHECK(h.tone.level <= 40);
    }
    CHECK_EQ(under, 8);
}

void holding_a_is_a_music_box() {
    Console c = Console::adopted();
    openMusic(c);
    c.notes.clear();
    c.down(Btn::A);
    c.run(31000); // Twinkle takes 28.8 s, and on it goes
    c.release(Btn::A);
    CHECK_EQ(c.w.songIdx, 1);
    const std::vector<Heard> tune = c.melody();
    check_melody(tune, 0);
    CHECK(tune.size() > songLength(0));
    CHECK_EQ(tune[songLength(0)].atMs - tune[0].atMs, 28800);
    const size_t sounded = c.notes.size();
    c.run(5000);
    CHECK(c.notes.size() <= sounded + 3); // let go: it finishes the beat and waits
}

void wrong_arrows_are_music_too() {
    Console c = Console::adopted();
    openMusic(c);
    c.notes.clear();
    CHECK_EQ(c.w.songStep, 0); // expects Do = DOWN
    c.press(Btn::Left);
    CHECK_EQ(c.notes.back().pitch(), 74); // Re
    CHECK(c.out.txPeerAction == PeerAction::SingNote);
    CHECK_EQ(c.out.txPeerParam, 0x40 | 2);
    CHECK_EQ(c.w.songStep, 0);
    CHECK(c.w.pose == BuddyPose::SingingNote);
    c.run(300);
    c.press(Btn::Down);
    CHECK_EQ(c.melody().back().pitch(), 72);
    CHECK_EQ(c.out.txPeerParam, 0x40 | 1);
    CHECK_EQ(c.w.songStep, 1);
    CHECK(c.w.pose == BuddyPose::HappyBounce);
    CHECK_EQ(c.w.noteHitDegree, 1);
    // The right arrows play a whole song as well, as fast or as slow as the child likes.
    int guard = 0;
    while (c.w.songIdx == 0 && ++guard < 200) {
        if (c.w.songStep >= songLength(0)) {
            c.step();
            continue;
        }
        const uint8_t pad = degreeToPad(songNoteAt(0, c.w.songStep).degree);
        c.run(guard % 2 ? 260 : 700);
        play(c, {pad});
    }
    CHECK(guard < 200);
}

// ---- Me ----

void me_pages_and_volume() {
    Console c = Console::adopted();
    c.tap(Btn::Down);
    CHECK_EQ(c.w.mePage, ME_PAGE_CARD);
    const uint8_t expected[] = {3, 1, 0, 3};
    for (uint8_t v : expected) {
        c.press(Btn::Up);
        CHECK(c.out.volumeChanged && c.out.saveImmediate);
        CHECK_EQ(c.save.volumeMode, v); // loud, soft, standard ... never mute
        c.run(100);
    }
    CHECK_EQ(volumeBars(1), 1);
    CHECK_EQ(volumeBars(0), 2);
    CHECK_EQ(volumeBars(3), 3);
    c.tap(Btn::Right);
    CHECK_EQ(c.w.mePage, ME_PAGE_STICKERS);
    c.press(Btn::Up);
    CHECK(!c.out.volumeChanged);
    c.w.stickerCursor = STICKER_COLS - 1;
    c.tap(Btn::Right);
    CHECK_EQ(c.w.mePage, ME_PAGE_FRIENDS);
    c.tap(Btn::A);
    CHECK(c.w.mode == Mode::MainStage);
}

void a_found_sticker_replays_its_show() {
    Console c = Console::adopted();
    c.w.secretsMask = secretBit(SecretId::TigerSprint);
    const uint16_t stars = c.save.stars;
    c.tap(Btn::Down);
    c.tap(Btn::Right);
    CHECK_EQ(c.w.stickerCursor, 0);
    c.press(Btn::A);
    CHECK(c.out.sfx == SoundEffect::SecretTiger);
    CHECK(c.w.mode == Mode::MainStage && c.w.activeSecret == SecretId::TigerSprint);
    CHECK_EQ(c.save.stars, stars);
    CHECK_EQ(c.count(PeerAction::SecretSpell), 0);
    // An empty slot shows how to find it instead.
    c.run(6000);
    c.tap(Btn::Down);
    c.tap(Btn::Right);
    c.tap(Btn::Right);
    CHECK(c.tap(Btn::A) == SoundEffect::PetCuriousTilt);
    CHECK(c.w.mode == Mode::AlbumCard && c.w.stickerCursorMs != 0);
}

void starting_over_needs_intent() {
    Console c = Console::adopted();
    c.tap(Btn::Down);
    c.down(Btn::B);
    c.btn.bPressed = false;
    c.down(Btn::Left);
    c.btn.leftPressed = false;
    c.run(2500);
    CHECK(c.w.mode == Mode::AlbumCard);
    CHECK(c.w.resetHoldPct > 70);
    c.run(700);
    CHECK(c.w.mode == Mode::ResetConfirm);
    c.release(Btn::B);
    c.release(Btn::Left);
    c.run(200);
    c.tap(Btn::B); // no, keep it
    CHECK(c.save.adopted && c.w.mode == Mode::AlbumCard);
    CHECK(c.w.socialJoined);
}

// ---- The twelve secrets ----

void all_twelve_secrets_can_be_found() {
    Console c = Console::adopted(4321, 3); // grown up, so no evolution fanfare gets in between
    const auto fresh = [&](SecretId id) {
        CHECK(c.found(id));
        CHECK(c.w.cardSecret == id || id == SecretId::DreamWhale);
        CHECK_EQ(c.count(secretInfo(id).sfx), id == SecretId::DreamWhale ? 0 : 1);
        if (!c.found(id)) std::printf("  missing: secret %d\n", static_cast<int>(id));
        c.run(16000);
        c.tap(Btn::B, 900); // wake, or poke
        if (c.w.mode != Mode::MainStage) c.tap(Btn::B, 900);
        c.run(700);
    };
    openMusic(c);
    play(c, {PAD_DOWN, PAD_LEFT, PAD_RIGHT, PAD_DOWN, PAD_DOWN, PAD_LEFT});
    fresh(SecretId::TigerSprint);
    openMusic(c);
    play(c, {PAD_RIGHT, PAD_LEFT, PAD_DOWN, PAD_LEFT, PAD_RIGHT, PAD_RIGHT});
    fresh(SecretId::LambParade);
    openMusic(c);
    play(c, {PAD_DOWN, PAD_DOWN, PAD_UP, PAD_UP, PAD_RIGHT, PAD_DOWN});
    fresh(SecretId::MeteorShower);
    openMusic(c);
    play(c, {PAD_RIGHT, PAD_UP, PAD_LEFT, PAD_RIGHT, PAD_UP, PAD_LEFT});
    CHECK_EQ(c.save.fullness, 100);
    fresh(SecretId::FireflySpell);
    play(c, {PAD_UP, PAD_UP, PAD_LEFT, PAD_RIGHT, PAD_LEFT, PAD_RIGHT});
    fresh(SecretId::CoolShadesParty);
    for (int i = 0; i < 3; ++i) c.tap(Btn::B, 160);
    fresh(SecretId::SyncSupernova);
    c.shake();
    c.run(900);
    c.shake();
    fresh(SecretId::SnowGlobe);
    for (int i = 0; i < 3; ++i) {
        c.knock();
        c.run(500);
    }
    fresh(SecretId::MoleKnock);
    for (int i = 0; i < 3; ++i) {
        c.peekaboo();
        c.run(1500);
    }
    fresh(SecretId::PeekMaster);
    c.w.dockIdx = DOCK_SLEEP;
    c.tap(Btn::A);
    c.run(13000);
    CHECK(c.w.sleeping);
    CHECK_EQ(c.w.cardStartMs, 0); // the sticker waits until morning
    c.tap(Btn::A);
    CHECK(c.w.cardStartMs != 0);
    fresh(SecretId::DreamWhale);
    // Two orders, then catch the golden apple.
    c.w.dockIdx = DOCK_FEED;
    c.tap(Btn::A);
    for (int f = 0; f < 20000 && !c.found(SecretId::GoldenApple); ++f) {
        const FallingBerry *want = c.w.golden.active ? &c.w.golden : nullptr;
        for (const FallingBerry &b : c.w.berries) {
            if (want == nullptr && b.active && b.bounceUntilMs == 0 && b.colorIdx == c.w.targetBerryColor) want = &b;
        }
        c.btn.left = want != nullptr && want->x < c.w.buddyX - 4.0f;
        c.btn.right = want != nullptr && want->x > c.w.buddyX + 4.0f;
        c.step();
    }
    c.btn = ButtonInput{};
    CHECK(c.found(SecretId::GoldenApple));
    CHECK(c.w.giantUntilMs > c.now);
    c.run(9000);
    c.tap(Btn::B, 900);
    // The last one takes a friend.
    c.peers = {friendBuddy(0x222222, 9)};
    c.run(6000);
    for (int i = 0; i < 12 && !c.found(SecretId::FriendFireworks); ++i) {
        c.hear(c.peers[0], i % 2 ? PeerAction::Wave : PeerAction::GiftBerry);
        c.tap(Btn::Up, 900);
    }
    CHECK(c.found(SecretId::FriendFireworks));
    CHECK_EQ(c.w.secretsMask, ALL_SECRETS_MASK);
}

// Defect 2: mashing B launched a secret with every third tap, over and over.
void mashing_does_not_flood_anybody() {
    Console c = Console::adopted();
    c.peers = {friendBuddy(0x222222, 9)};
    c.run(6000);
    c.sent.clear();
    const uint16_t stars = c.save.stars;
    for (int i = 0; i < 21; ++i) c.tap(Btn::B, 120);
    CHECK(c.count(PeerAction::SecretSpell) <= 2);
    CHECK(c.save.stars <= stars + 7);
    c.sent.clear();
    c.run(8000);
    c.sens.rollDeg = 40.0f; // Defect 3: a console lying at an angle poured gifts without end
    c.sens.pourRight = true;
    c.run(20000);
    CHECK_EQ(c.count(PeerAction::GiftBerry), 1);
    c.sens.rollDeg = 0.0f;
    c.sens.pourRight = false;
    c.run(500);
    c.sens.rollDeg = 40.0f;
    c.sens.pourRight = true;
    c.run(500);
    CHECK_EQ(c.count(PeerAction::GiftBerry), 2);
}

// None of the three consoles on the desk has a motion sensor or a microphone.
void everything_works_without_a_motion_sensor() {
    Console c = Console::adopted(4321, 3);
    CHECK(!c.sens.imuOnline);
    play(c, {PAD_LEFT, PAD_RIGHT, PAD_LEFT, PAD_RIGHT, PAD_LEFT});
    CHECK(c.w.activeSecret == SecretId::None);
    play(c, {PAD_RIGHT});
    CHECK(c.w.activeSecret == SecretId::SnowGlobe);
    c.run(8000);
    const uint8_t dock = c.w.dockIdx;
    play(c, {PAD_LEFT, PAD_RIGHT, PAD_LEFT, PAD_RIGHT, PAD_LEFT, PAD_RIGHT}); // rattle on, snow on
    CHECK(c.count(SoundEffect::MaracaShake) >= 4);
    CHECK_EQ(c.w.dockIdx, dock);
    c.down(Btn::Left);
    c.run(600);
    CHECK(c.w.lean < -0.8f);
    c.release(Btn::Left);
    c.run(5000);
    CHECK(c.w.activeSecret == SecretId::SnowGlobe);
    c.run(6000);
    CHECK(c.w.activeSecret == SecretId::None);

    c.tap(Btn::Up, 1200); // patting slowly is just patting
    c.tap(Btn::Up, 1200);
    c.tap(Btn::Up, 1200);
    CHECK(c.w.activeSecret == SecretId::None);
    play(c, {PAD_UP, PAD_UP, PAD_UP});
    CHECK(c.w.activeSecret == SecretId::MoleKnock);
    const uint8_t spot = c.w.moleSpot;
    c.press(Btn::Up);
    CHECK(c.w.moleSpot != spot && c.out.sfx == SoundEffect::PetPeekabooPop);
    c.run(15000);

    // The party code shares its arrows with both and still wins.
    play(c, {PAD_UP, PAD_UP, PAD_LEFT, PAD_RIGHT, PAD_LEFT, PAD_RIGHT});
    CHECK(c.w.activeSecret == SecretId::CoolShadesParty);
    play(c, {PAD_LEFT, PAD_RIGHT});
    CHECK(c.w.activeSecret == SecretId::CoolShadesParty);
}

void snow_and_mole_keep_playing() {
    Console c = Console::adopted();
    c.shake();
    c.run(800);
    c.shake();
    CHECK(c.w.activeSecret == SecretId::SnowGlobe);
    c.run(7000);
    c.shake();
    CHECK(c.out.sfx == SoundEffect::MaracaShake);
    c.run(7000);
    CHECK(c.w.activeSecret == SecretId::SnowGlobe); // keep shaking, keep snowing
    c.run(4000);
    CHECK(c.w.activeSecret == SecretId::None);
    for (int i = 0; i < 3; ++i) {
        c.knock();
        c.run(400);
    }
    CHECK(c.w.activeSecret == SecretId::MoleKnock);
    for (int i = 0; i < 6; ++i) {
        const uint8_t spot = c.w.moleSpot;
        c.knock();
        CHECK(c.w.moleSpot != spot);
        c.run(500);
    }
}

void it_daydreams_about_what_is_still_hidden() {
    Console c = Console::adopted();
    c.sens.ambientLightPct = 70;
    c.save.fullness = c.save.happiness = 100;
    std::set<int> hinted;
    int hintFrames = 0;
    c.everyFrame = [&](Console &x) {
        if (x.w.hintSecret != SecretId::None) {
            hinted.insert(static_cast<int>(x.w.hintSecret));
            ++hintFrames;
            CHECK(!x.found(x.w.hintSecret));
        }
    };
    c.w.secretsMask = secretBit(SecretId::SnowGlobe);
    c.run(9000);
    CHECK_EQ(hintFrames, 0); // first some quiet
    c.run(60000);
    CHECK(hinted.size() >= 3);
    CHECK(hinted.count(static_cast<int>(SecretId::SnowGlobe)) == 0);
    c.tap(Btn::Left);
    CHECK(c.w.hintSecret == SecretId::None);
}

// Anything goes: ten minutes of random buttons, knocks and tilts in every state.
void random_play_never_breaks_it() {
    for (uint32_t seed = 1; seed <= 6; ++seed) {
        Console c = seed % 2 ? Console::egg() : Console::adopted(seed);
        uint32_t r = seed * 2654435761U;
        const auto rnd = [&](uint32_t n) {
            r ^= r << 13;
            r ^= r >> 17;
            r ^= r << 5;
            return r % n;
        };
        uint16_t stars = c.save.stars;
        for (int i = 0; i < 6000; ++i) {
            const Btn b = static_cast<Btn>(rnd(6));
            c.down(b);
            c.run(20 + rnd(5) * 60);
            c.release(b);
            if (rnd(12) == 0) c.shake();
            if (rnd(9) == 0) c.knock();
            if (rnd(30) == 0) c.sens.peekabooHidden = !c.sens.peekabooHidden;
            if (rnd(20) == 0) c.sens.rollDeg = static_cast<float>(rnd(120)) - 60.0f;
            c.sens.pourRight = c.sens.rollDeg > 25.0f;
            c.sens.pourLeft = c.sens.rollDeg < -25.0f;
            if (rnd(40) == 0) c.sens.ambientLightPct = static_cast<uint8_t>(rnd(100));
            if (rnd(50) == 0) {
                c.peers.clear();
                for (uint32_t k = 0; k < rnd(5); ++k) c.peers.push_back(friendBuddy(0x200000 + k, k + 1));
            }
            if (!c.peers.empty() && rnd(3) == 0) {
                c.hear(c.peers[rnd(static_cast<uint32_t>(c.peers.size()))], static_cast<PeerAction>(rnd(8)), static_cast<uint8_t>(rnd(256)));
            }
            c.run(20 + rnd(300));
            const PetWorld &w = c.w;
            const bool sane = w.dockIdx < DOCK_COUNT && w.mePage < ME_PAGE_COUNT && w.stickerCursor < SECRET_COUNT &&
                              w.songIdx < SONG_COUNT && w.songStep <= songLength(w.songIdx) && w.songSounded <= w.songUntil && w.songUntil <= SONG_MAX_EIGHTHS && w.buddyX > 0.0f && w.buddyX < 160.0f &&
                              w.fedBerryCount <= w.targetBerryCount && w.targetBerryCount <= MAX_ORDER_LEN && w.moleSpot < MOLE_SPOTS &&
                              w.interactionHeat >= 0.0f && w.interactionHeat <= 100.0f && w.partyCodeStep < 6 &&
                              w.melodyLen <= sizeof(w.melodyBuf) && c.save.fullness <= 100 && c.save.happiness <= 100 &&
                              (w.secretsMask & ~ALL_SECRETS_MASK) == 0 && c.save.volumeMode != 2;
            CHECK(sane);
            if (!sane) return;
            stars = c.save.adopted ? c.save.stars : 0;
        }
        (void)stars;
    }
}

} // namespace

int main() {
    RUN(egg_hatches_by_tapping_or_shaking);
    RUN(buttons_at_home);
    RUN(growing_up_takes_real_play);
    RUN(a_hug_lasts);
    RUN(it_misses_you_after_a_while);
    RUN(a_dim_room_makes_it_yawn_not_sleep);
    RUN(it_sleeps_when_tucked_in_or_left_alone);
    RUN(peekaboo_and_warm_hands);
    RUN(it_grows_up_and_never_shrinks);
    RUN(feeding_game);
    RUN(pressing_a_plays_whole_songs);
    RUN(mashing_a_keeps_the_beat);
    RUN(tapping_along_keeps_the_time_of_the_child);
    RUN(one_press_brings_a_whole_beat);
    RUN(holding_a_is_a_music_box);
    RUN(wrong_arrows_are_music_too);
    RUN(me_pages_and_volume);
    RUN(a_found_sticker_replays_its_show);
    RUN(starting_over_needs_intent);
    RUN(all_twelve_secrets_can_be_found);
    RUN(mashing_does_not_flood_anybody);
    RUN(everything_works_without_a_motion_sensor);
    RUN(snow_and_mole_keep_playing);
    RUN(it_daydreams_about_what_is_still_hidden);
    RUN(random_play_never_breaks_it);
    return finish();
}
