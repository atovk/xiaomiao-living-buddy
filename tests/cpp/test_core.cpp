// DNA, saving, sensors, beacons, clock sync, songs and secret melodies.

#include <cmath>
#include <set>

#include "check.h"
#include "sim.h"
#include "ui_theme.h"

namespace {

void dna_mixes_packs_and_unpacks() {
    const HardwareEntropy e1{0x0200C0A81E42ULL, 0x12345678U, 1800, 2040, 12, -8, -1020, 98765U};
    HardwareEntropy e2 = e1;
    e2.humanTimingJitterUs += 1;
    const uint32_t s1 = mixHardwareEntropy(e1);
    CHECK(s1 != 0 && s1 != mixHardwareEntropy(e2));

    std::set<int> species, palettes, timbres, eyes;
    for (uint32_t i = 1; i <= 128; ++i) {
        const BuddyDNA d = generateBuddyDna(s1 ^ (i * 2654435761U));
        species.insert(d.species);
        palettes.insert(d.paletteIdx);
        timbres.insert(buddyChordTimbre(d));
        eyes.insert(d.eyeStyle);
        const BuddyDNA u = unpackBuddyDna(packBuddyDna(d));
        CHECK_EQ(u.species, d.species);
        CHECK_EQ(u.paletteIdx, d.paletteIdx);
        CHECK_EQ(u.eyeStyle, d.eyeStyle);
        CHECK_EQ(u.headTrait, d.headTrait);
        CHECK_EQ(u.temperament, d.temperament);
        CHECK_EQ(u.voicePitchStep, d.voicePitchStep);
        CHECK_EQ(u.birthSig, d.birthSig);
    }
    CHECK_EQ(species.size(), 6);
    CHECK_EQ(palettes.size(), 8);
    CHECK_EQ(timbres.size(), 4);
    CHECK_EQ(eyes.size(), 3);
}

void friends_are_remembered() {
    PersistentSave save{};
    CHECK(upsertFriendRecord(save, 0x112233, 0x50001234, 2));
    CHECK(!upsertFriendRecord(save, 0x112233, 0x50001234, 3));
    CHECK_EQ(save.friendCount, 1);
    CHECK_EQ(save.friends[0].meetCount, 2);
    CHECK_EQ(save.friends[0].stage, 3);
    CHECK_EQ(sizeof(PersistentSave), 148); // on-flash format of every pet out there
}

void sensors_recognise_gestures() {
    SensorFilterState st{};
    RawSensorSample raw{};
    raw.imuOk = true;
    raw.accZ = -1024;
    raw.lightAdc = 2000;
    SensorSnapshot snap{};
    updateSensorFilter(st, raw, 100, snap);
    CHECK(!snap.faceDown && !snap.peekabooHidden);

    raw.accY = -650; // tilted right
    raw.accZ = -800;
    for (uint32_t i = 0; i < 10; ++i) updateSensorFilter(st, raw, 200 + i * 30, snap);
    CHECK(snap.rollDeg > 25.0f);
    CHECK_EQ(snap.tiltDir, 1);
    CHECK(snap.pourRight && !snap.pourLeft);

    raw.accY = 0;
    raw.accZ = -1024;
    raw.lightAdc = 60; // a hand over the light sensor
    for (uint32_t i = 0; i < 18; ++i) updateSensorFilter(st, raw, 600 + i * 40, snap);
    CHECK(snap.lightCovered && snap.peekabooHidden);

    raw.lightAdc = 2000;
    raw.accX = 1900;
    updateSensorFilter(st, raw, 2000, snap);
    CHECK(snap.strongShake);
}

void beacons_survive_the_air() {
    ProximityPacket tx{};
    tx.deviceId24 = 0xABCDEF;
    tx.dnaPacked = packBuddyDna(generateBuddyDna(0xCAFEBABEU));
    tx.stage = 2;
    tx.mood = 5;
    tx.inCoPlay = true;
    tx.stars = 19;
    tx.actSeq = 7;
    tx.actType = PeerAction::GiftBerry;
    tx.actParam = 2;
    tx.targetId24 = 0x123456;
    tx.friendsMet = 3;
    uint8_t adv[31];
    const size_t len = encodeBleAdvPayload(tx, adv);
    CHECK_EQ(len, 25);
    ProximityPacket rx{};
    CHECK(decodeBleAdvPayload(adv, len, rx));
    CHECK_EQ(rx.deviceId24, tx.deviceId24);
    CHECK_EQ(rx.dnaPacked, tx.dnaPacked);
    CHECK_EQ(rx.stage, 2);
    CHECK_EQ(rx.mood, 5);
    CHECK(rx.inCoPlay && !rx.sleeping && !rx.socialOptOut);
    CHECK_EQ(rx.stars, 19);
    CHECK_EQ(rx.actSeq, 7);
    CHECK(rx.actType == PeerAction::GiftBerry);
    CHECK_EQ(rx.actParam, 2);
    CHECK_EQ(rx.targetId24, 0x123456);
    CHECK_EQ(rx.friendsMet, 3);
    adv[14] ^= 0x01;
    CHECK(!decodeBleAdvPayload(adv, len, rx));

    // Poses above 15 do not fit the 4 bits and must not turn into an egg.
    tx.mood = static_cast<uint8_t>(BuddyPose::WavingFriend);
    CHECK(decodeBleAdvPayload(adv, encodeBleAdvPayload(tx, adv), rx));
    CHECK_EQ(rx.mood, static_cast<int>(BuddyPose::HappyBounce));
}

void friends_join_with_hysteresis_and_actions_fire_once() {
    PeerTracker t{};
    peerTrackerInit(t, 0x123456);
    ProximityPacket p{};
    p.deviceId24 = 0xABCDEF;
    p.stage = 2;
    CHECK(!peerTrackerIngest(t, p, -64, 1000).newlyJoinedCoPlay);
    CHECK(peerTrackerIngest(t, p, -65, 1080).newlyJoinedCoPlay);
    peerTrackerIngest(t, p, -78, 1160);
    CHECK(peerTrackerPrimaryCoPlay(t) != nullptr);
    p.actSeq = 2;
    p.actType = PeerAction::Wave;
    CHECK(peerTrackerIngest(t, p, -66, 1240).valid);
    CHECK(!peerTrackerIngest(t, p, -66, 1320).valid);
    // Leaving the circle takes effect at once.
    p.socialOptOut = true;
    peerTrackerIngest(t, p, -60, 1400);
    CHECK_EQ(peerTrackerCloseCount(t), 0);
}

// Defect 8 of the review: a heart reply 40 ms later used to wipe a secret off the air.
void important_actions_stay_on_the_air() {
    PeerTracker t{};
    peerTrackerInit(t, 0x123456);
    peerTrackerQueueAction(t, PeerAction::SecretSpell, 3, 0, 1000);
    peerTrackerQueueAction(t, PeerAction::HeartReply, 0, 0xABCDEF, 1040);
    CHECK(t.txActType == PeerAction::SecretSpell);
    CHECK_EQ(t.txActParam, 3);
    peerTrackerPrune(t, 1500);
    CHECK(t.txActType == PeerAction::SecretSpell);
    peerTrackerPrune(t, 1720); // guard over: now the heart
    CHECK(t.txActType == PeerAction::HeartReply);
    CHECK_EQ(t.txTargetId24, 0xABCDEF);
    // Something more important never waits.
    peerTrackerQueueAction(t, PeerAction::Wave, 0, 0, 1800);
    CHECK(t.txActType == PeerAction::Wave);
    const uint8_t seq = t.txActSeq;
    peerTrackerQueueAction(t, PeerAction::Wave, 0, 0, 1900);
    CHECK(t.txActSeq != seq);
}

void three_clocks_become_one() {
    Table table;
    Console &a = table.sit(0x111111, 1);
    Console &b = table.sit(0x4A4A4A, 2, 1900);
    Console &c = table.sit(0x7B7B7B, 3, 3700);
    table.run(20000);
    const auto phase = [](Console &x) { return static_cast<int>(peerTrackerSyncedClockMs(x.tracker, x.now) % SYNC_SUPER_PERIOD_MS); };
    const auto apart = [&](Console &x, Console &y) {
        const int d = std::abs(phase(x) - phase(y));
        return d > 2400 ? 4800 - d : d;
    };
    std::printf("  clocks are %d and %d ms apart\n", apart(a, b), apart(a, c));
    CHECK(apart(a, b) < 70 && apart(a, c) < 70);
    CHECK_EQ(a.tracker.clockOffsetMs, 0); // the lowest id keeps the time
}

void neighbours_commotion_is_noticed() {
    PeerTracker quiet{};
    peerTrackerInit(quiet, 0x112233);
    ProximityPacket p{};
    p.deviceId24 = 0x556677;
    p.stage = 2;
    peerTrackerIngest(quiet, p, -60, 1000);
    CHECK_EQ(peerTrackerGetCommotion(quiet).level, 0);

    p.mood = static_cast<uint8_t>(BuddyPose::DancingSway);
    p.actType = PeerAction::SingNote;
    for (uint8_t k = 0; k < 5; ++k) {
        p.actSeq = static_cast<uint8_t>(k + 1);
        peerTrackerIngest(quiet, p, -62, 2000 + k * 400U);
    }
    CHECK(peerTrackerGetCommotion(quiet).level >= 2);
    CHECK(peerTrackerGetCommotion(quiet).kind == AmbientBuzzKind::MusicJam);

    PeerTracker party{};
    peerTrackerInit(party, 0x999999);
    ProximityPacket a{}, b{};
    a.deviceId24 = 0x222222;
    b.deviceId24 = 0x333333;
    a.stage = b.stage = 2;
    a.inCoPlay = b.inCoPlay = true;
    for (uint8_t k = 1; k <= 3; ++k) {
        a.actSeq = b.actSeq = k;
        a.actType = PeerAction::GiftBerry;
        b.actType = PeerAction::Wave;
        peerTrackerIngest(party, a, -64, 3000 + k * 250U);
        peerTrackerIngest(party, b, -65, 3050 + k * 250U);
    }
    CHECK(peerTrackerGetCommotion(party).level >= 2);
    CHECK(peerTrackerGetCommotion(party).kind == AmbientBuzzKind::GroupParty);
}

void songbook_is_consistent() {
    CHECK_EQ(songLength(0), 42);
    CHECK_EQ(songPhraseCount(0), 6);
    CHECK_EQ(songPhrasesDone(0, 7), 1);
    CHECK_EQ(songNoteAt(0, 42).degree, 0);
    for (uint8_t s = 0; s < SONG_COUNT; ++s) {
        for (uint8_t i = 0; i < songLength(s); ++i) {
            const SongNote n = songNoteAt(s, i);
            CHECK(n.degree >= 1 && n.degree <= 7);
            CHECK(degreeToPad(n.degree) <= PAD_UP); // there is always an arrow to press
            CHECK(degreeSound(n.degree, n.phraseEnd) != SoundEffect::None);
        }
        CHECK(songNoteAt(s, static_cast<uint8_t>(songLength(s) - 1)).phraseEnd);
    }
    for (uint8_t pad = 0; pad < 4; ++pad) CHECK_EQ(degreeToPad(padToDegree(pad)), pad);
}

void secret_melodies_match_and_give_hints() {
    const uint8_t twinkle[] = {PAD_DOWN, PAD_DOWN, PAD_UP, PAD_UP};
    MelodyMatch m = matchSecretMelody(twinkle, 4);
    CHECK(m.complete == SecretId::None && m.candidate == SecretId::MeteorShower);
    CHECK_EQ(m.matched, 4);
    CHECK_EQ(m.nextPad, PAD_RIGHT);
    CHECK(matchSecretMelody(twinkle, 2).candidate == SecretId::None);
    int melodies = 0;
    for (uint8_t id = 1; id <= SECRET_COUNT; ++id) {
        const SecretInfo &info = secretInfo(static_cast<SecretId>(id));
        if (info.hint != SecretHint::Melody) continue;
        ++melodies;
        uint8_t buf[8] = {PAD_UP, PAD_UP}; // whatever came before does not matter
        std::memcpy(buf + 2, info.seq, 6);
        CHECK_EQ(static_cast<int>(matchSecretMelody(buf, 8).complete), id);
    }
    CHECK_EQ(melodies, 4);
}

void hints_cover_everything_still_hidden() {
    for (bool together : {false, true}) {
        uint16_t mask = 0;
        SecretId last = SecretId::None;
        std::set<int> seen;
        for (int i = 0; i < SECRET_COUNT * 2; ++i) {
            last = nextSecretToHint(mask, last, together);
            if (last == SecretId::None) break;
            seen.insert(static_cast<int>(last));
        }
        CHECK_EQ(seen.size(), together ? SECRET_COUNT : SECRET_COUNT - 1); // fireworks take a friend
        CHECK(nextSecretToHint(ALL_SECRETS_MASK, SecretId::None, together) == SecretId::None);
    }
}

// Everything that moves on the shared clock must be seamless when the clock wraps.
void rhythms_divide_the_shared_period() {
    for (uint32_t ms : {BEAT_MS, BLINK_MS, BREATH_MS}) CHECK_EQ(SYNC_SUPER_PERIOD_MS % (2 * ms), 0);
}

} // namespace

int main() {
    RUN(dna_mixes_packs_and_unpacks);
    RUN(friends_are_remembered);
    RUN(sensors_recognise_gestures);
    RUN(beacons_survive_the_air);
    RUN(friends_join_with_hysteresis_and_actions_fire_once);
    RUN(important_actions_stay_on_the_air);
    RUN(three_clocks_become_one);
    RUN(neighbours_commotion_is_noticed);
    RUN(songbook_is_consistent);
    RUN(secret_melodies_match_and_give_hints);
    RUN(hints_cover_everything_still_hidden);
    RUN(rhythms_divide_the_shared_period);
    return finish();
}
