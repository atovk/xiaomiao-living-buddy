// Several consoles together. Table tests go through the real beacon code with 72 % packet loss.

#include <algorithm>
#include <set>
#include <string>

#include "check.h"
#include "sim.h"
#include "ui_theme.h"

namespace {

using Mode = WorldMode;

void friends_meet_flash_and_settle() {
    Console c = Console::adopted();
    c.peers = {friendBuddy(0x4A4A4A, 9)};
    c.step();
    CHECK(c.w.hasLiveBlePeer);
    CHECK_EQ(c.save.friendCount, 1);
    CHECK(c.out.ledMode == LedMode::PeerNewlyJoined && c.out.sfx == SoundEffect::PeerHelloHarmony);
    const uint8_t dock = c.w.dockIdx;
    c.run(3000);
    CHECK_EQ(c.w.dockIdx, dock); // a friend arriving does not move the selection
    c.run(3000);
    CHECK(c.out.ledMode == LedMode::FireflyPeer);
    // The third one is greeted just the same.
    c.peers.push_back(friendBuddy(0x7B7B7B, 10));
    c.step();
    CHECK_EQ(c.w.coPlayPeerCount, 2);
    CHECK(c.out.ledMode == LedMode::PeerNewlyJoined && c.out.sfx == SoundEffect::PeerHelloHarmony);
    CHECK_EQ(c.save.friendCount, 2);
    // A visit does not count as a new friend again and again.
    const uint16_t stars = c.save.stars;
    c.peers.clear();
    c.run(3000);
    c.peers = {friendBuddy(0x4A4A4A, 9)};
    c.run(3000);
    CHECK_EQ(c.save.friendCount, 2);
    CHECK_EQ(c.save.stars, stars);
}

// With friends around it used to stay awake for ever.
void it_naps_among_friends_and_wakes_for_them() {
    Console c = Console::adopted();
    c.peers = {friendBuddy(0x4A4A4A, 9)};
    c.run(100000);
    c.hear(c.peers[0], PeerAction::GiftBerry, 1); // the friend is still playing
    c.run(100000);
    CHECK(!c.w.sleeping);
    c.run(90000);
    CHECK(c.w.sleeping);
    CHECK(c.out.ledMode == LedMode::Off);
    // The friend's beacons fade away and come back: no reunion, no fanfare, nobody wakes up.
    const int hellos = c.count(SoundEffect::PeerHelloHarmony);
    const std::vector<NearbyPeer> here = c.peers;
    for (int i = 0; i < 5; ++i) {
        c.peers.clear();
        c.run(6000);
        c.peers = here;
        c.run(20000);
    }
    CHECK(c.w.sleeping);
    CHECK_EQ(c.count(SoundEffect::PeerHelloHarmony), hellos);
    c.hear(c.peers[0], PeerAction::Wave);
    c.step();
    CHECK(!c.w.sleeping && c.out.sfx == SoundEffect::PetHappyCoo);
    // Somebody else, or the same friend much later, is greeted.
    c.run(200000);
    CHECK(c.w.sleeping);
    c.peers.clear();
    c.run(200000);
    c.peers = here;
    c.step();
    CHECK(!c.w.sleeping && c.out.sfx == SoundEffect::PeerHelloHarmony);
}

void gifts_go_where_you_tilt() {
    Console c = Console::adopted();
    c.peers = {friendBuddy(0x4A4A4A, 9), friendBuddy(0x7B7B7B, 10)};
    c.run(6000);
    c.sens.pourLeft = true;
    c.sens.rollDeg = -40;
    c.step();
    CHECK(c.out.txPeerAction == PeerAction::GiftBerry);
    CHECK_EQ(c.out.txPeerTargetId, 0x4A4A4A);
    c.run(3000);
    c.sens.pourLeft = false;
    c.sens.pourRight = true;
    c.sens.rollDeg = 40;
    c.step();
    CHECK_EQ(c.out.txPeerTargetId, 0x7B7B7B);
    CHECK_EQ(c.w.flyingGift.peerSlot, 1);
    // From the dock everybody gets one.
    c.sens = SensorSnapshot{};
    c.run(3000);
    c.w.dockIdx = DOCK_FRIENDS;
    c.press(Btn::A);
    CHECK(c.out.txPeerAction == PeerAction::GiftBerry);
    CHECK_EQ(c.out.txPeerTargetId, 0);
    c.run(3000);
    // One arrives: it rolls in and is eaten.
    c.save.fullness = 40;
    c.hear(c.peers[0], PeerAction::GiftBerry, 1);
    c.step();
    CHECK(c.w.flyingGift.active && c.w.flyingGift.incoming);
    CHECK(c.out.txPeerAction == PeerAction::HeartReply);
    c.run(2000);
    CHECK(c.save.fullness > 50);
}

void friends_notes_sound_in_their_own_voice() {
    Console c = Console::adopted();
    c.peers = {friendBuddy(0x4A4A4A, 9)};
    c.run(6000);
    c.w.dockIdx = DOCK_MUSIC;
    c.tap(Btn::A);
    CHECK_EQ(c.count(PeerAction::DanceDuet), 1);
    c.notes.clear();
    c.hear(c.peers[0], PeerAction::SingNote, 0x40 | 3);
    c.press(Btn::Up); // both in the same frame: nobody is swallowed
    CHECK_EQ(c.notes.size(), 2);
    int mine = 0, theirs = 0;
    for (const Heard &h : c.notes) {
        if (h.tone.lead) {
            ++mine;
            CHECK_EQ(h.tone.timbre, buddyChordTimbre(c.save.dna));
            CHECK_EQ(h.pitch() % 12, 7); // Sol
        } else {
            ++theirs;
            CHECK_EQ(h.tone.timbre, buddyChordTimbre(c.peers[0].dna));
            CHECK_EQ(h.pitch() % 12, 4); // Mi
        }
    }
    CHECK(mine == 1 && theirs == 1);
}

void playing_the_same_chord_is_magic() {
    Console c = Console::adopted();
    c.peers = {friendBuddy(0x4A4A4A, 9), friendBuddy(0x7B7B7B, 10)};
    c.run(6000);
    c.w.dockIdx = DOCK_MUSIC;
    c.tap(Btn::A);
    c.hear(c.peers[0], PeerAction::SingNote, 0x40 | 1);
    c.hear(c.peers[1], PeerAction::SingNote, 0x40 | 3);
    c.step();
    c.run(300);
    c.press(Btn::Up);
    CHECK(c.w.activeSecret == SecretId::SyncSupernova);
    CHECK(c.out.txPeerAction == PeerAction::SecretSpell);
}

void invitations_never_snatch_the_screen() {
    Console c = Console::adopted();
    c.peers = {friendBuddy(0x4A4A4A, 9)};
    c.run(6000);
    c.tap(Btn::Down); // looking at the album
    c.hear(c.peers[0], PeerAction::DanceDuet, 2);
    c.run(200);
    CHECK(c.w.mode == Mode::AlbumCard);
    CHECK(c.w.bandInviteUntilMs > c.now);
    c.tap(Btn::B);
    c.w.dockIdx = DOCK_MUSIC;
    c.tap(Btn::A);
    CHECK(c.w.mode == Mode::GameMusicEcho);
    CHECK_EQ(c.w.songIdx, 2); // joins the song of the friend
    c.tap(Btn::B);
    // At home there is nothing to interrupt.
    c.hear(c.peers[0], PeerAction::DanceDuet, 1);
    c.run(200);
    CHECK(c.w.mode == Mode::GameMusicEcho);
    CHECK_EQ(c.w.songIdx, 1);
    // The invitation got lost, but a friend who is on the music screen makes the icon glow as well.
    c.tap(Btn::B);
    c.w.bandInviteUntilMs = 0;
    c.peers[0].band.inMusic = true;
    c.peers[0].band.song = 4;
    c.run(200);
    CHECK(c.w.mode == Mode::MainStage && c.w.bandInviteUntilMs > c.now);
    c.w.dockIdx = DOCK_MUSIC;
    c.tap(Btn::A);
    CHECK_EQ(c.w.songIdx, 4);
}

void leaving_and_rejoining_takes_five_seconds() {
    Console c = Console::adopted();
    c.peers = {friendBuddy(0x4A4A4A, 9)};
    CHECK(c.w.socialJoined);
    c.run(6000);
    c.down(Btn::B);
    c.run(4900);
    CHECK(c.w.socialJoined && c.w.socialHoldPct > 90);
    c.run(200);
    CHECK(!c.w.socialJoined && !c.w.hasLiveBlePeer);
    c.run(1000);
    c.release(Btn::B);
    c.run(3000);
    CHECK(!c.w.socialJoined);
    CHECK(c.out.ledMode == LedMode::Off);

    // Alone, but the party next door is catching.
    c.commotion.level = 2;
    c.commotion.kind = AmbientBuzzKind::GroupParty;
    c.run(3000);
    CHECK_EQ(c.w.ambientBuzzLevel, 2);
    CHECK(c.w.pose == BuddyPose::DancingSway || c.w.pose == BuddyPose::HappyBounce);
    CHECK(c.out.ledMode == LedMode::Off);

    // A short press of A opens the menu item once it is let go, a long one comes back.
    c.w.dockIdx = DOCK_FEED;
    c.press(Btn::A);
    CHECK(c.w.mode == Mode::MainStage);
    c.step();
    CHECK(c.w.mode == Mode::GameFeedCount);
    c.tap(Btn::B);
    CHECK(c.w.mode == Mode::MainStage);
    c.down(Btn::A);
    c.run(3000);
    CHECK(c.w.mode == Mode::MainStage && c.w.socialHoldPct > 50);
    c.run(2100);
    CHECK(c.w.socialJoined);
    c.release(Btn::A);
    c.run(200);
    CHECK(c.w.hasLiveBlePeer && c.out.ledMode == LedMode::PeerNewlyJoined);
    CHECK(c.w.mode == Mode::MainStage); // letting go does not open anything
}

void a_visitor_comes_when_nobody_is_there() {
    Console c = Console::adopted();
    c.w.dockIdx = DOCK_FRIENDS;
    c.tap(Btn::A);
    CHECK(c.w.soloVisitorActive);
    CHECK(c.w.soloVisitorDna.species != c.save.dna.species);
    c.run(2000);
    c.tap(Btn::Up, 700);
    CHECK(c.w.peerPose == BuddyPose::WavingFriend); // it waves back
    CHECK(c.count(SoundEffect::PetHappyCoo) >= 2);
    c.tap(Btn::A, 2000);
    CHECK(c.w.interactionHeat > 20.0f);
    c.tap(Btn::B);
    CHECK(!c.w.soloVisitorActive);
    // Real friends take the stage.
    c.tap(Btn::A);
    c.peers = {friendBuddy(0x4A4A4A, 9)};
    c.step();
    CHECK(!c.w.soloVisitorActive && c.w.hasLiveBlePeer);
}

void liveliness_rises_and_calms_down() {
    Console c = Console::adopted();
    c.peers = {friendBuddy(0x4A4A4A, 9)};
    c.run(6000);
    for (int i = 0; i < 3; ++i) {
        c.hear(c.peers[0], PeerAction::Wave);
        c.run(300);
    }
    CHECK_EQ(c.w.heatLevel, 2);
    c.run(1000);
    CHECK(c.out.ledMode == LedMode::Celebrate && c.w.pose == BuddyPose::DancingSway);
    c.run(12000);
    CHECK_EQ(c.w.heatLevel, 0);
}

// ---- On the air ----

void a_table_of_three_finds_together() {
    Table t;
    Console &a = t.sit(0x111111, 11);
    Console &b = t.sit(0x222222, 22);
    Console &c = t.sit(0x333333, 33);
    t.meet();
    for (Console *x : {&a, &b, &c}) {
        CHECK_EQ(x->w.coPlayPeerCount, 2);
        CHECK_EQ(x->save.friendCount, 2);
    }
    // A wave reaches the others most of the time; hearts come back.
    int seen = 0;
    for (int i = 0; i < 10; ++i) {
        const int before = b.count(PeerAction::HeartReply) + c.count(PeerAction::HeartReply);
        t.tap(a, Btn::Up, 2500);
        seen += b.count(PeerAction::HeartReply) + c.count(PeerAction::HeartReply) - before;
    }
    std::printf("  %d of 20 waves arrived\n", seen);
    CHECK(seen >= 14);
}

// Defect 14, measured on the real consoles: the third one stood a little apart (-78 dBm). One of the two
// others showed it as a friend, but it saw nobody itself.
void friendship_is_mutual_at_a_distance() {
    Table t;
    t.signal = [](size_t from, size_t to) {
        const bool apart = from == 2 || to == 2;
        return !apart ? -56 : (from == 2 && to == 1) ? -66 : -71;
    };
    Console &a = t.sit(0x111111, 11);
    Console &b = t.sit(0x222222, 22);
    Console &c = t.sit(0x333333, 33);
    t.meet();
    // Once in, nobody flickers in and out.
    int missing = 0;
    for (int i = 0; i < 3000; ++i) {
        t.step();
        for (Console *x : {&a, &b, &c}) missing += x->w.coPlayPeerCount != 2 ? 1 : 0;
    }
    std::printf("  a friend was missing in %.1f %% of the frames\n", missing / 90.0);
    CHECK(missing < 90);

    // Without company the door is narrower: at -74 to -89 dBm two strangers leave each other alone.
    Table far;
    far.signal = [](size_t, size_t) { return -74; };
    Console &d = far.sit(0x444444, 44);
    Console &e = far.sit(0x555555, 55);
    far.meet();
    CHECK_EQ(d.w.coPlayPeerCount + e.w.coPlayPeerCount, 0);
}

// Defect 4: waving at the same moment paid ten stars, every time.
void waving_together_is_one_show() {
    Table t;
    t.heard = 1.0;
    Console &a = t.sit(0x111111, 11);
    Console &b = t.sit(0x222222, 22);
    t.meet();
    const uint16_t sa = a.save.stars, sb = b.save.stars;
    a.down(Btn::Up);
    b.down(Btn::Up);
    t.run(80);
    a.release(Btn::Up);
    b.release(Btn::Up);
    t.run(3000);
    CHECK(a.found(SecretId::SyncSupernova) && b.found(SecretId::SyncSupernova));
    CHECK(a.save.stars <= sa + 6 && b.save.stars <= sb + 6);
    CHECK_EQ(a.count(SoundEffect::SecretSupernova), 1);
    CHECK_EQ(b.count(SoundEffect::SecretSupernova), 1);
}

// ---- The band ----

// A table where everybody is on the music screen, and time as somebody standing next to it would tell it.
struct BandTable : Table {
    void enter(uint8_t song = 0) {
        meet();
        for (auto &s : seats) {
            s->w.dockIdx = DOCK_MUSIC;
            s->w.bandInviteUntilMs = s->now + 5000;
            s->w.bandInviteSong = song;
            s->down(Btn::A);
        }
        step();
        for (auto &s : seats) s->release(Btn::A);
        run(4000);
        for (auto &s : seats) {
            CHECK(s->w.mode == Mode::GameMusicEcho);
            CHECK_EQ(s->w.songIdx, song);
            CHECK_EQ(s->w.bandSize, seats.size());
        }
        listen();
    }
    void listen() {
        for (auto &s : seats) s->notes.clear();
    }
    void pressFor(Console &c, uint32_t ms, uint32_t gapMs = 600) {
        for (uint32_t t = 0; t < ms; t += gapMs) tap(c, Btn::A, gapMs - 80);
    }
    // When a note sounds on the shared clock, taking the first console as the reference.
    int64_t heardAt(const Console &c, const Heard &h) const { return static_cast<int64_t>(h.atMs) + seats[0]->now - c.now; }
    int spread() {
        int worst = 0;
        for (auto &s : seats) {
            for (auto &o : seats) {
                const int d = std::abs(int(peerTrackerSyncedClockMs(s->tracker, s->now) % 4800U) -
                                       int(peerTrackerSyncedClockMs(o->tracker, o->now) % 4800U));
                worst = std::max(worst, std::min(d, 4800 - d));
            }
        }
        return worst;
    }
};

int melodyPitch(uint8_t degree, Harmony h) {
    return Heard{0, Tone{melodyVoicing(degree, h).root, melodyVoicing(degree, h).mid, melodyVoicing(degree, h).top}}.pitch();
}

const char *partName(const Console &c) {
    static const char *kNames[] = {"melody", "backing", "bass", "bells", "second"};
    return kNames[static_cast<int>(bandPart(c.w.songIdx, c.w.bandRank, c.w.bandSize, static_cast<uint8_t>(c.w.songSounded ? c.w.songSounded - 1 : 0)))];
}

// Defect 5 used to be a cursor that stayed behind after one lost beacon. Now one child presses, and the
// whole table plays: the same song, at the same moment, everybody a part of their own.
void one_child_presses_and_the_table_plays() {
    BandTable t;
    Console &a = t.sit(0x111111, 11);
    Console &b = t.sit(0x222222, 22, 1500);
    Console &c = t.sit(0x333333, 33, 3100);
    t.enter();
    CHECK(!a.w.bandPlaying && !b.w.bandPlaying && !c.w.bandPlaying);
    CHECK(a.notes.empty() && b.notes.empty() && c.notes.empty()); // nobody plays by themselves
    int apart = 0, elsewhere = 0, frames = 0;
    std::set<std::string> parts[3];
    Console *all[3] = {&a, &b, &c};
    for (int i = 0; i < 48; ++i) { // the one with the highest id, whom the others have to follow
        c.down(Btn::A);
        for (int f = 0; f < 30; ++f) {
            if (f == 4) c.release(Btn::A);
            t.step();
            if (i < 4) continue; // the word has to get round first
            ++frames;
            apart = std::max(apart, t.spread());
            for (int k = 0; k < 3; ++k) {
                elsewhere += !all[k]->w.bandPlaying || all[k]->w.songIdx != c.w.songIdx;
                parts[k].insert(partName(*all[k]));
            }
        }
    }
    std::printf("  clocks at most %d ms apart, %.1f %% of the time not together\n", apart, 100.0 * elsewhere / (3 * frames));
    CHECK(apart <= 45);
    CHECK(elsewhere < 3 * frames / 50);
    for (int k = 0; k < 3; ++k) {
        CHECK(!all[k]->notes.empty());
        CHECK(parts[k].count("melody") && parts[k].count("bass") && parts[k].count("bells")); // the parts go round
    }
    // One melody, no gaps, no doubles: together they play the song as it is written.
    std::vector<std::pair<int64_t, int>> tune;
    for (Console *x : all) {
        for (const Heard &h : x->melody()) tune.push_back({t.heardAt(*x, h), h.pitch()});
    }
    std::sort(tune.begin(), tune.end());
    int close = 0;
    for (size_t i = 1; i < tune.size(); ++i) close += tune[i].first - tune[i - 1].first < 200;
    const size_t written = songLength(0);
    size_t right = 0;
    for (size_t i = 0; i < written && i < tune.size(); ++i) {
        const uint8_t degree = songNoteAt(0, static_cast<uint8_t>(i)).degree;
        right += tune[i].second == melodyPitch(degree, songHarmonyAt(0, songNoteAt(0, static_cast<uint8_t>(i)).at));
    }
    std::printf("  %zu melody notes for %zu written, %zu in place, %d doubled\n", tune.size(), written, right, close);
    CHECK_EQ(close, 0);
    CHECK(right + 1 >= written);
}

// Nobody presses any more: the phrase is finished, then everybody waits at the same place.
void the_band_waits_when_nobody_presses() {
    BandTable t;
    Console &a = t.sit(0x111111, 11);
    Console &b = t.sit(0x222222, 22, 900);
    Console &c = t.sit(0x333333, 33, 2500);
    t.enter();
    t.tap(b, Btn::A); // a single press is worth a phrase
    t.run(9000);
    for (Console *x : {&a, &b, &c}) {
        CHECK(!x->w.bandPlaying);
        CHECK_EQ(x->w.songUntil, PHRASE);
        CHECK(!x->notes.empty());
    }
    t.listen();
    t.run(4000);
    CHECK(a.notes.empty() && b.notes.empty() && c.notes.empty());
    // On they go, from where they stopped, and it is another one who leads.
    t.tap(a, Btn::A);
    t.run(2500);
    for (Console *x : {&a, &b, &c}) {
        CHECK(x->w.bandPlaying && x->w.songIdx == 0);
        CHECK(x->w.songSounded > PHRASE && x->w.songSounded < 2 * PHRASE);
    }
}

// Every press is heard at once, by the child who made it, however fast.
void in_a_band_every_press_is_answered() {
    BandTable t;
    Console &a = t.sit(0x111111, 11);
    Console &b = t.sit(0x222222, 22);
    t.enter();
    t.pressFor(a, 2400);
    int silent = 0;
    for (int i = 0; i < 40; ++i) {
        const uint32_t at = b.now;
        const Btn which = i % 3 == 0 ? Btn::Left : i % 3 == 1 ? Btn::A : Btn::Up;
        b.down(which);
        t.run(80);
        b.release(which);
        t.run(80);
        bool heard = false;
        for (const Heard &h : b.notes) heard |= h.atMs == at;
        silent += !heard;
    }
    CHECK_EQ(silent, 0);
    CHECK(a.w.bandPlaying && b.w.bandPlaying);
}

// Two Tigers: every voice comes in two bars after the one before, and all of them sing the same.
void two_tigers_is_a_round() {
    BandTable t;
    Console &a = t.sit(0x111111, 11);
    Console &b = t.sit(0x222222, 22, 1500);
    Console &c = t.sit(0x333333, 33, 3100);
    t.enter(SONG_TWO_TIGERS);
    t.pressFor(a, 31200);
    int64_t begins[3] = {};
    int k = 0;
    for (Console *x : {&a, &b, &c}) {
        const std::vector<Heard> tune = x->melody();
        CHECK(tune.size() >= songLength(SONG_TWO_TIGERS));
        if (tune.size() < songLength(SONG_TWO_TIGERS)) return;
        int wrong = 0;
        for (uint8_t i = 0; i < songLength(SONG_TWO_TIGERS); ++i) {
            const SongNote n = songNoteAt(SONG_TWO_TIGERS, i);
            wrong += tune[i].pitch() != melodyPitch(n.degree, Harmony::C);
            wrong += std::abs(int(tune[i].atMs - tune[0].atMs) - int(n.at * EIGHTH_MS)) > 60;
        }
        CHECK_EQ(wrong, 0);
        begins[k++] = t.heardAt(*x, tune[0]);
    }
    const int second = static_cast<int>(begins[1] - begins[0]), third = static_cast<int>(begins[2] - begins[0]);
    std::printf("  the voices come in after %d and %d ms\n", second, third);
    CHECK(std::abs(second - 4800) <= 50 && std::abs(third - 9600) <= 50);
}

// The end of the song is a party for the whole table, and it starts on the same beat.
void a_song_ends_in_applause_for_all() {
    BandTable t;
    Console &a = t.sit(0x111111, 11);
    Console &b = t.sit(0x222222, 22, 1500);
    Console &c = t.sit(0x333333, 33, 3100);
    t.enter(2);
    uint32_t cheer[3] = {}, show[3] = {};
    const uint16_t stars = b.save.stars;
    Console *all[3] = {&a, &b, &c};
    const uint32_t start = a.now;
    for (int i = 0; i < 90; ++i) {
        Console &who = i % 2 ? b : c;
        who.down(Btn::A);
        for (int f = 0; f < 15; ++f) {
            if (f == 4) who.release(Btn::A);
            t.step();
            for (int k = 0; k < 3; ++k) {
                if (cheer[k] == 0 && all[k]->w.songSounded >= bandSongEnd(2) && all[k]->w.songIdx == 2) cheer[k] = a.now;
                if (show[k] == 0 && all[k]->w.activeSecret == SecretId::FriendFireworks) show[k] = a.now;
            }
        }
    }
    std::printf("  applause after %.1f, %.1f and %.1f s\n", (cheer[0] - start) / 1000.0, (cheer[1] - start) / 1000.0,
                (cheer[2] - start) / 1000.0);
    for (int k = 0; k < 3; ++k) {
        CHECK(cheer[k] != 0 && std::abs(int(cheer[k] - cheer[0])) <= 60);
        CHECK(show[k] != 0 && std::abs(int(show[k] - show[0])) <= 60); // two of them pressed
        CHECK_EQ(all[k]->count(SoundEffect::SecretFireworks), 1);
    }
    CHECK_EQ(b.save.stars - stars >= 3, true);
    CHECK_EQ(a.w.songIdx, 3); // straight on
    CHECK(a.w.songIdx == b.w.songIdx && b.w.songIdx == c.w.songIdx);
}

// Coming and going never stops the music.
void the_band_grows_and_shrinks() {
    BandTable t;
    Console &a = t.sit(0x111111, 11);
    Console &b = t.sit(0x222222, 22, 1500);
    Console &c = t.sit(0x333333, 33, 3100);
    t.meet();
    // a plays alone; its invitation takes the others along, or their icon glows.
    a.w.dockIdx = DOCK_MUSIC;
    t.tap(a, Btn::A, 1200);
    for (Console *x : {&b, &c}) {
        if (x->w.mode == Mode::GameMusicEcho) continue;
        CHECK(x->w.bandInviteUntilMs > x->now);
        x->w.dockIdx = DOCK_MUSIC;
        t.tap(*x, Btn::A, 300);
        CHECK(x->w.mode == Mode::GameMusicEcho);
    }
    t.pressFor(a, 6000);
    CHECK(a.w.bandPlaying && b.w.bandPlaying && c.w.bandPlaying);
    CHECK_EQ(a.w.bandSize, 3);
    // b goes home in the middle of the song.
    t.tap(b, Btn::B, 1200);
    CHECK(b.w.mode == Mode::MainStage && !b.w.bandPlaying);
    CHECK(a.w.bandSize == 2 && c.w.bandSize == 2);
    t.pressFor(a, 1800);
    CHECK(a.w.bandPlaying && c.w.bandPlaying && a.w.songIdx == c.w.songIdx);
    const uint8_t song = a.w.songIdx, at = a.w.songSounded;
    t.tap(c, Btn::B, 1200);
    CHECK(a.w.bandSize == 0 && !a.w.bandPlaying);
    // a is on its own again, in the same place, and the song waits for its presses.
    CHECK(a.w.songIdx == song && std::abs(int(songNoteAt(song, a.w.songStep).at) - int(at)) <= 6);
    t.run(3000);
    t.listen();
    t.run(2000);
    CHECK(a.notes.empty());
    t.tap(a, Btn::A, 500);
    CHECK(!a.melody().empty());
    // And b comes back.
    CHECK_EQ(b.w.dockIdx, DOCK_MUSIC);
    t.tap(b, Btn::A, 600);
    CHECK(b.w.mode == Mode::GameMusicEcho);
    t.pressFor(b, 3000);
    CHECK(a.w.bandPlaying && b.w.bandPlaying && a.w.songIdx == b.w.songIdx);
}

// Defect 8 again, end to end: a secret found by one child is shown on every console.
void secrets_spread_to_the_whole_table() {
    Table t;
    Console &a = t.sit(0x111111, 11);
    Console &b = t.sit(0x222222, 22);
    Console &c = t.sit(0x333333, 33);
    t.meet();
    int arrived = 0;
    for (int round = 0; round < 6; ++round) {
        a.shake();
        t.run(700);
        a.sens.strongShake = true;
        t.step();
        CHECK(a.w.activeSecret == SecretId::SnowGlobe);
        t.run(1500);
        arrived += b.w.activeSecret == SecretId::SnowGlobe;
        arrived += c.w.activeSecret == SecretId::SnowGlobe;
        t.run(14000);
    }
    std::printf("  %d of 12 shows arrived\n", arrived);
    CHECK(arrived >= 9);
}

void a_party_ends_in_fireworks_for_all() {
    Table t;
    t.heard = 0.6;
    Console &a = t.sit(0x111111, 11);
    Console &b = t.sit(0x222222, 22);
    t.meet();
    for (int i = 0; i < 16 && !(a.found(SecretId::FriendFireworks) && b.found(SecretId::FriendFireworks)); ++i) {
        t.tap(i % 2 ? a : b, Btn::Up, 1100);
    }
    CHECK(a.found(SecretId::FriendFireworks));
    CHECK(b.found(SecretId::FriendFireworks));
}

void leaving_the_circle_is_seen_by_the_others() {
    Table t;
    t.heard = 0.5;
    Console &a = t.sit(0x111111, 11);
    Console &b = t.sit(0x222222, 22);
    t.meet();
    a.down(Btn::B);
    t.run(5200);
    a.release(Btn::B);
    t.run(1500);
    CHECK(!a.w.socialJoined);
    CHECK_EQ(b.w.coPlayPeerCount, 0);
    // The one that left hears nothing but notices the fun: b makes music by itself.
    b.w.dockIdx = DOCK_MUSIC;
    t.tap(b, Btn::A, 500);
    for (int i = 0; i < 24; ++i) t.tap(b, Btn::A, 250);
    CHECK(!b.notes.empty() && a.notes.empty());
    CHECK(a.w.ambientBuzzLevel >= 1);
    a.down(Btn::A);
    t.run(5200);
    a.release(Btn::A);
    t.run(3000);
    CHECK(a.w.socialJoined && a.w.hasLiveBlePeer && b.w.hasLiveBlePeer);
}

} // namespace

int main() {
    RUN(friends_meet_flash_and_settle);
    RUN(it_naps_among_friends_and_wakes_for_them);
    RUN(gifts_go_where_you_tilt);
    RUN(friends_notes_sound_in_their_own_voice);
    RUN(playing_the_same_chord_is_magic);
    RUN(invitations_never_snatch_the_screen);
    RUN(leaving_and_rejoining_takes_five_seconds);
    RUN(a_visitor_comes_when_nobody_is_there);
    RUN(liveliness_rises_and_calms_down);
    RUN(a_table_of_three_finds_together);
    RUN(friendship_is_mutual_at_a_distance);
    RUN(waving_together_is_one_show);
    RUN(one_child_presses_and_the_table_plays);
    RUN(the_band_waits_when_nobody_presses);
    RUN(in_a_band_every_press_is_answered);
    RUN(two_tigers_is_a_round);
    RUN(a_song_ends_in_applause_for_all);
    RUN(the_band_grows_and_shrinks);
    RUN(secrets_spread_to_the_whole_table);
    RUN(a_party_ends_in_fireworks_for_all);
    RUN(leaving_the_circle_is_seen_by_the_others);
    return finish();
}
