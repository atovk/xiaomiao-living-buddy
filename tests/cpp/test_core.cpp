// DNA, saving, sensors, beacons, clock sync, songs and secret melodies.

#include <cmath>
#include <cstring>
#include <set>
#include <string>

#include "buddy_art.h"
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
    for (uint32_t i = 1; i <= 256; ++i) {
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
    CHECK_EQ(species.size(), BUDDY_SPECIES_COUNT);
    CHECK_EQ(palettes.size(), 8);
    CHECK_EQ(timbres.size(), 4);
    CHECK_EQ(eyes.size(), 3);
}

// Friends met when there were six kinds are stored in this format; each must stay the animal it was.
void old_friends_stay_who_they_are() {
    for (uint32_t species = 0; species < 6; ++species) {
        const uint32_t remembered = 0x50000000U | (0x2A5U << 18) | (17U << 13) | (1U << 11) | (4U << 8) | (2U << 6) | (5U << 3) | species;
        const BuddyDNA d = unpackBuddyDna(remembered);
        CHECK_EQ(d.species, species);
        CHECK_EQ(d.paletteIdx, 5);
        CHECK_EQ(d.headTrait, 4);
        CHECK_EQ(d.birthSig, 0x2A5);
        CHECK_EQ(packBuddyDna(d), remembered);
    }
    std::set<uint32_t> packed;
    for (uint8_t species = 0; species < BUDDY_SPECIES_COUNT; ++species) {
        BuddyDNA d{};
        d.species = species;
        packed.insert(packBuddyDna(d));
        CHECK_EQ(unpackBuddyDna(packBuddyDna(d)).species, species);
    }
    CHECK_EQ(packed.size(), BUDDY_SPECIES_COUNT);
}

void every_kind_is_completely_drawn() {
    std::set<std::string> outlines, badges;
    for (const SpeciesArt &art : SPECIES_ART) {
        CHECK_EQ(std::strlen(art.badge), 5);
        badges.insert(art.badge);
        std::string outline;
        for (int f = 0; f < static_cast<int>(BuddyFrame::Count); ++f) {
            const Sprite sprite = art.frame(static_cast<BuddyFrame>(f));
            std::string all;
            for (int r = 0; r < SPRITE_ROWS; ++r) {
                CHECK(sprite[r] != nullptr && std::strlen(sprite[r]) == static_cast<size_t>(SPRITE_COLS));
                all += sprite[r];
            }
            CHECK(all.find_first_not_of(' ') != std::string::npos);
            if (f == 0) outline = all;
        }
        outlines.insert(outline);
        for (const char *row : art.paint) {
            CHECK_EQ(std::strlen(row), SPRITE_COLS);
            CHECK_EQ(std::strspn(row, " ab"), SPRITE_COLS);
        }
        // The eyes are where sunglasses, blinking and the eye shape of the DNA expect them.
        for (const uint8_t col : {art.eyeColL, art.eyeColR}) {
            CHECK_EQ(art.frame(BuddyFrame::Rest)[art.eyeRow][col], 'o');
            CHECK_EQ(art.frame(BuddyFrame::Blink)[art.eyeRow][col], '-');
            CHECK_EQ(art.frame(BuddyFrame::EatOpen)[art.eyeRow][col], 'O');
        }
        CHECK(std::strcmp(art.frame(BuddyFrame::LookLeft)[art.eyeRow], art.frame(BuddyFrame::LookRight)[art.eyeRow]) != 0);
    }
    CHECK_EQ(outlines.size(), BUDDY_SPECIES_COUNT);
    CHECK_EQ(badges.size(), BUDDY_SPECIES_COUNT);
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

// Measured on the consoles: every sound sways the temperature reading by about a degree, and the Buddy
// purred as if somebody had hugged it.
void only_a_hand_is_a_hug() {
    SensorFilterState st{};
    RawSensorSample raw{};
    SensorSnapshot snap{};
    uint32_t now = 0, rng = 7;
    const auto feel = [&](int adc, uint32_t ms, bool quiet) {
        int warm = 0;
        for (uint32_t t = 0; t < ms; t += 20, now += 20) {
            rng = rng * 1664525U + 1013904223U;
            raw.tempAdc = static_cast<uint16_t>(adc + static_cast<int>(rng >> 29) - 4);
            raw.tempFresh = quiet;
            updateSensorFilter(st, raw, now, snap);
            warm += snap.handWarming;
        }
        return warm;
    };
    const int usual = 1560;
    CHECK(ntcAdcToCelsius(usual) > 34.0f && ntcAdcToCelsius(usual) < 38.0f);
    const int swayed = usual + 30; // one degree
    CHECK(std::fabs(ntcAdcToCelsius(swayed) - ntcAdcToCelsius(usual)) > 0.7f);
    CHECK_EQ(feel(usual, 60000, true), 0);
    for (int i = 0; i < 20; ++i) { // a song, with short breaks between the notes
        CHECK_EQ(feel(swayed, 900, false), 0);
        CHECK_EQ(feel(usual, 300, true), 0);
    }
    CHECK_EQ(feel(swayed, 800, true), 0); // the supply recovers after the last note
    CHECK_EQ(feel(usual, 3000, true), 0);
    CHECK(feel(usual - 60, 4000, true) > 50); // a hand warms it by two degrees, and stays
    CHECK_EQ(feel(usual, 60000, true) > 200, false);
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
    tx.band = BandState{true, true, true, 4, 13, 11};
    uint8_t adv[31];
    const size_t len = encodeBleAdvPayload(tx, adv);
    CHECK_EQ(len, 27);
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
    CHECK(rx.band.inMusic && rx.band.playing && rx.band.keen);
    CHECK_EQ(rx.band.song, 4);
    CHECK_EQ(rx.band.block, 13);
    CHECK_EQ(rx.band.offset, 11);
    adv[14] ^= 0x01;
    CHECK(!decodeBleAdvPayload(adv, len, rx));

    // A console with last week's firmware sends the same without the band.
    uint8_t old[31];
    std::memcpy(old, adv, sizeof(old));
    old[14] ^= 0x01;
    old[3] = 21;
    old[24] = computePacketCrc8(&old[5], 19);
    CHECK(decodeBleAdvPayload(old, 25, rx));
    CHECK_EQ(rx.deviceId24, tx.deviceId24);
    CHECK(!rx.band.inMusic);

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
        uint8_t at = 0;
        for (uint8_t i = 0; i < songLength(s); ++i) {
            const SongNote n = songNoteAt(s, i);
            CHECK(n.degree >= 1 && n.degree <= DEGREE_MAX);
            CHECK(n.eighths >= 1 && n.eighths <= BAR);
            CHECK_EQ(n.at, at);
            CHECK(n.at / BAR == (n.at + n.eighths - 1) / BAR); // no note hangs over a bar line
            CHECK_EQ(songStepAt(s, at), i);
            at = static_cast<uint8_t>(at + n.eighths);
            CHECK(degreeToPad(n.degree) <= PAD_UP); // there is always an arrow to press
        }
        CHECK_EQ(at, songEighths(s)); // every bar is full
        CHECK_EQ(songNoteAt(s, songLength(s)).at, songEighths(s));
        CHECK_EQ(songEighths(s) % PHRASE, 0);
        CHECK(songNoteAt(s, static_cast<uint8_t>(songLength(s) - 1)).phraseEnd);
        CHECK_EQ(bandSongCycle(s) % PHRASE, 0);
        CHECK(bandSongCycle(s) <= SONG_MAX_EIGHTHS); // or it does not fit into a beacon
        // One press, one beat: the cues lie on quarters.
        for (uint8_t i = 0; i < songLength(s); i = songNextCue(s, i)) CHECK_EQ(songNoteAt(s, i).at % 2, 0);
    }
    for (uint8_t pad = 0; pad < 4; ++pad) CHECK_EQ(degreeToPad(padToDegree(pad)), pad);
}

// Any two consoles may play any two of these at the same time.
void every_part_of_a_band_is_in_tune() {
    const auto good = [](const Voicing &v) {
        for (int note : {int(v.root), int(v.mid), int(v.top)}) {
            const int pc = note % 12;
            CHECK(note == 0 || (note >= 62 && note <= 88)); // the coil rattles below, the tiny speaker shrieks above
            CHECK(note == 0 || pc == 0 || pc == 2 || pc == 4 || pc == 5 || pc == 7 || pc == 9 || pc == 11);
        }
        CHECK(v.root != 0 && (v.mid == 0 || v.mid >= v.root + 3) && (v.top == 0 || v.top >= v.mid + 3));
    };
    static const std::set<int> kChord[4] = {{0, 4, 7}, {5, 9, 0}, {7, 11, 2}, {9, 0, 4}};
    for (uint8_t h = 0; h < 4; ++h) {
        const Harmony harmony = static_cast<Harmony>(h);
        for (uint8_t d = 1; d <= DEGREE_MAX; ++d) {
            good(melodyVoicing(d, harmony));
            good(melodyVoicing(d, harmony, true));
        }
        for (uint8_t e = 0; e < BAR; ++e) {
            for (BandPart part : {BandPart::Backing, BandPart::Bass, BandPart::Bells}) {
                const PartNote p = backingAt(part, harmony, e);
                if (p.level == 0) continue;
                good(p.v);
                for (int note : {int(p.v.root), int(p.v.mid), int(p.v.top)}) CHECK(note == 0 || kChord[h].count(note % 12));
            }
            const PartNote o = ornament(harmony, e);
            good(o.v);
            CHECK(kChord[h].count(o.v.root % 12));
        }
    }
    // Long notes, the ones the ear rests on, belong to the harmony underneath.
    for (uint8_t s = 0; s < SONG_COUNT; ++s) {
        for (uint8_t i = 0; i < songLength(s); ++i) {
            const SongNote n = songNoteAt(s, i);
            if (n.eighths < 4) continue;
            const Voicing v = melodyVoicing(n.degree, songHarmonyAt(s, n.at));
            const int top = v.top ? v.top : v.mid ? v.mid : v.root;
            CHECK(kChord[static_cast<int>(songHarmonyAt(s, n.at))].count(top % 12));
        }
    }
    // In every phrase exactly one console has the melody, and everybody gets it in turn.
    for (uint8_t size = 2; size <= 5; ++size) {
        std::set<int> had;
        for (uint8_t e = 0; e < PHRASE * size; e = static_cast<uint8_t>(e + PHRASE)) {
            int melodies = 0;
            for (uint8_t rank = 0; rank < size; ++rank) {
                if (bandPart(0, rank, size, e) == BandPart::Melody) {
                    ++melodies;
                    had.insert(rank);
                }
            }
            CHECK_EQ(melodies, 1);
        }
        CHECK_EQ(had.size(), size);
    }
    // In the round everybody sings the whole song.
    for (uint8_t rank = 0; rank < 5; ++rank) {
        int singing = 0;
        for (uint8_t e = 0; e < bandSongEnd(SONG_TWO_TIGERS); ++e) singing += bandPart(SONG_TWO_TIGERS, rank, 5, e) == BandPart::Melody;
        CHECK_EQ(singing, songEighths(SONG_TWO_TIGERS));
    }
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
    RUN(old_friends_stay_who_they_are);
    RUN(every_kind_is_completely_drawn);
    RUN(friends_are_remembered);
    RUN(sensors_recognise_gestures);
    RUN(only_a_hand_is_a_hug);
    RUN(beacons_survive_the_air);
    RUN(friends_join_with_hysteresis_and_actions_fire_once);
    RUN(important_actions_stay_on_the_air);
    RUN(three_clocks_become_one);
    RUN(neighbours_commotion_is_noticed);
    RUN(songbook_is_consistent);
    RUN(every_part_of_a_band_is_in_tune);
    RUN(secret_melodies_match_and_give_hints);
    RUN(hints_cover_everything_still_hidden);
    RUN(rhythms_divide_the_shared_period);
    return finish();
}
