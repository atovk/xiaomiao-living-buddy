// Several consoles together. Table tests go through the real beacon code with 72 % packet loss.

#include <set>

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
    c.hear(c.peers[0], PeerAction::SingNote, 0x40 | 3);
    c.press(Btn::Down); // both in the same frame: nobody is swallowed
    CHECK(c.out.friendSfx == SoundEffect::NoteMi);
    CHECK_EQ(c.out.friendTimbre, buddyChordTimbre(c.peers[0].dna));
    CHECK(c.out.sfx == SoundEffect::NoteDo);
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

// Defect 5: one lost beacon left the friend's cursor behind for the rest of the song.
void a_song_stays_together_when_beacons_get_lost() {
    Table t;
    Console &a = t.sit(0x111111, 11);
    Console &b = t.sit(0x222222, 22);
    t.meet();
    a.w.dockIdx = DOCK_MUSIC;
    t.tap(a, Btn::A, 1500);
    if (b.w.mode != Mode::GameMusicEcho) { // the invitation can get lost as well
        b.w.dockIdx = DOCK_MUSIC;
        t.tap(b, Btn::A, 500);
    }
    CHECK(b.w.mode == Mode::GameMusicEcho);
    int worst = 0;
    for (int i = 0; i < 30; ++i) {
        t.tap(a, Btn::A, 420);
        if (i > 3) worst = std::max(worst, std::abs(int(a.w.songIdx * 64 + a.w.songStep) - int(b.w.songIdx * 64 + b.w.songStep)));
    }
    t.run(800);
    std::printf("  cursor at most %d notes behind\n", worst);
    CHECK(worst <= 6);
    CHECK(std::abs(int(a.w.songStep) - int(b.w.songStep)) <= 2);
    CHECK(b.count(SoundEffect::NoteSol) + b.count(SoundEffect::NoteLa) + b.count(SoundEffect::NoteFa) > 5);
}

// Taking turns: whoever presses A plays the next note, whichever console it is.
void taking_turns_on_one_song() {
    Table t;
    t.heard = 1.0;
    Console &a = t.sit(0x111111, 11);
    Console &b = t.sit(0x222222, 22);
    t.meet();
    a.w.dockIdx = DOCK_MUSIC;
    t.tap(a, Btn::A, 1000);
    CHECK(b.w.mode == Mode::GameMusicEcho);
    for (int i = 0; i < 14; ++i) {
        Console &who = i % 2 ? b : a;
        const uint8_t step = who.w.songStep;
        CHECK_EQ(step, i);
        t.tap(who, Btn::A, 500);
    }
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
    CHECK_EQ(a.count(SoundEffect::NoteSol), 0);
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
    RUN(a_song_stays_together_when_beacons_get_lost);
    RUN(taking_turns_on_one_song);
    RUN(secrets_spread_to_the_whole_table);
    RUN(a_party_ends_in_fireworks_for_all);
    RUN(leaving_the_circle_is_seen_by_the_others);
    return finish();
}
