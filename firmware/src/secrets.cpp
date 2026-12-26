#include "secrets.h"

#include "songbook.h"

namespace {

constexpr uint8_t L = PAD_LEFT, D = PAD_DOWN, R = PAD_RIGHT, U = PAD_UP;

constexpr SecretInfo SECRETS[SECRET_COUNT] = {
    {SecretHint::Melody, 5200, SoundEffect::SecretTiger, 6, {D, L, R, D, D, L}},
    {SecretHint::Melody, 5200, SoundEffect::SecretLamb, 6, {R, L, D, L, R, R}},
    {SecretHint::Melody, 5200, SoundEffect::SecretMeteor, 6, {D, D, U, U, R, D}},
    {SecretHint::Melody, 5200, SoundEffect::SecretFirefly, 6, {R, U, L, R, U, L}},
    {SecretHint::ArrowCode, 8000, SoundEffect::SecretShades, 6, {U, U, L, R, L, R}},
    {SecretHint::TapB, 4600, SoundEffect::SecretSupernova, 0, {}},
    {SecretHint::Shake, 9000, SoundEffect::SecretSnow, 0, {}},
    {SecretHint::Knock, 9000, SoundEffect::SecretMole, 0, {}},
    {SecretHint::Peek, 4800, SoundEffect::SecretPeek, 0, {}},
    {SecretHint::Sleep, 14400, SoundEffect::SecretWhale, 0, {}}, // only heard by friends who are awake
    {SecretHint::Feed, 7200, SoundEffect::SecretGolden, 0, {}},
    {SecretHint::Friends, 7200, SoundEffect::SecretFireworks, 0, {}},
};

} // namespace

const SecretInfo &secretInfo(SecretId id) {
    const uint8_t raw = static_cast<uint8_t>(id);
    return SECRETS[secretValid(raw) ? raw - 1U : 0U];
}

MelodyMatch matchSecretMelody(const uint8_t *pads, uint8_t len) {
    MelodyMatch m{};
    if (pads == nullptr) {
        return m;
    }
    for (uint8_t want = 6; want >= 3; --want) { // longest match wins
        if (len < want) {
            continue;
        }
        const uint8_t *tail = pads + (len - want);
        for (uint8_t raw = 1; raw <= SECRET_COUNT; ++raw) {
            const SecretInfo &info = SECRETS[raw - 1U];
            if (info.hint != SecretHint::Melody) {
                continue;
            }
            uint8_t i = 0;
            while (i < want && tail[i] == info.seq[i]) {
                ++i;
            }
            if (i < want) {
                continue;
            }
            if (want == 6) {
                m.complete = static_cast<SecretId>(raw);
            } else {
                m.candidate = static_cast<SecretId>(raw);
                m.matched = want;
                m.nextPad = info.seq[want];
            }
            return m;
        }
    }
    return m;
}

SecretId nextSecretToHint(uint16_t foundMask, SecretId after, bool friendsAround) {
    // Body-language secrets first: a three-year-old can do those by copying the picture.
    static const SecretId kOrder[SECRET_COUNT] = {
        SecretId::SnowGlobe,    SecretId::MoleKnock,   SecretId::SyncSupernova,   SecretId::PeekMaster,
        SecretId::DreamWhale,   SecretId::GoldenApple, SecretId::FriendFireworks, SecretId::CoolShadesParty,
        SecretId::MeteorShower, SecretId::TigerSprint, SecretId::LambParade,      SecretId::FireflySpell,
    };
    uint8_t start = 0;
    for (uint8_t i = 0; i < SECRET_COUNT; ++i) {
        if (kOrder[i] == after) {
            start = static_cast<uint8_t>(i + 1U);
        }
    }
    for (uint8_t k = 0; k < SECRET_COUNT; ++k) {
        const SecretId id = kOrder[(start + k) % SECRET_COUNT];
        if ((foundMask & secretBit(id)) != 0U) {
            continue;
        }
        if (id == SecretId::FriendFireworks && !friendsAround) {
            continue;
        }
        return id;
    }
    return SecretId::None;
}
