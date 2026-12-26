#include <Adafruit_GFX.h>

#include <algorithm>
#include <cmath>

#include "buddy_sprites.h"
#include "scenes.h"
#include "ui_draw.h"

namespace {

constexpr int NOW_X = 80;       // a note sounds when it gets here
constexpr int EIGHTH_W = 11;    // the score slides by this much in one eighth
constexpr int RULER_Y = 91;
constexpr int PAD_CX = 134, PAD_CY = 110;

int noteY(uint8_t degree) { // higher notes hang higher
    static const uint8_t kY[DEGREE_MAX + 1] = {0, 71, 64, 57, 50, 43, 36, 27, 85, 78};
    return kY[degree <= DEGREE_MAX ? degree : 0U];
}

// A digit as in jianpu: high Do has a dot on top, the low notes have one underneath.
void drawDegree(Adafruit_GFX &g, int x, int y, uint8_t degree, uint16_t c) {
    static const uint8_t kDigit[DEGREE_MAX + 1] = {0, 1, 2, 3, 4, 5, 6, 1, 5, 6};
    eraseRect(g, x - 3, y - 4, 7, 9);
    drawDigit(g, x + 1, y - 3, kDigit[degree <= DEGREE_MAX ? degree : 0U], c);
    if (degree == DEGREE_HIGH_DO) g.drawPixel(x, y - 5, c);
    if (degree == DEGREE_LOW_SOL || degree == DEGREE_LOW_LA) g.drawPixel(x, y + 5, c);
}

// Where we are in my voice of the song, in ms (negative: my turn is still to come).
int32_t voiceMs(const Frame &f) {
    return songClockMs(f.w, f.now) - f.w.songEntry() * static_cast<int32_t>(EIGHTH_MS);
}
int xAt(int eighth, int32_t clock) {
    const int32_t ms = eighth * static_cast<int32_t>(EIGHTH_MS) - clock;
    return NOW_X + static_cast<int>(ms * EIGHTH_W / static_cast<int32_t>(EIGHTH_MS));
}
bool playing(const Frame &f) {
    return f.w.bandPlaying || songClockMs(f.w, f.now) < f.w.songUntil * static_cast<int32_t>(EIGHTH_MS);
}

void drawHeader(const Frame &f) {
    const PetWorld &w = f.w;
    Adafruit_GFX &g = f.g;
    drawIcon(g, 4, 1, *SONG_ICONS[w.songIdx % SONG_COUNT], INK_STAR);
    drawPipRow(g, 80, 7, 9, songPhraseCount(w.songIdx), songPhrasesDone(w.songIdx, w.songStep), INK_STAR);
    g.drawFastHLine(0, GAME_BAR_LINE_Y, 160, INK_FAINT);
}

// The song slides towards the ring. How far apart the notes are is how long they last, and the longest ones
// have a tail; the ruler underneath ticks with the beat. When the song waits for a press, all of it stands still.
void drawScore(const Frame &f) {
    const PetWorld &w = f.w;
    Adafruit_GFX &g = f.g;
    const int32_t clock = voiceMs(f);
    for (int e = std::max(0, static_cast<int>(clock / static_cast<int32_t>(EIGHTH_MS)) & ~1); e <= songEighths(w.songIdx); e += 2) {
        const int x = xAt(e, clock);
        if (x > 156) break;
        if (x >= NOW_X - 8) g.drawFastVLine(x, e % BAR == 0 ? RULER_Y - 3 : RULER_Y - 1, e % BAR == 0 ? 4 : 2, INK_FAINT);
    }
    bool ringed = false;
    uint8_t step = songStepAt(w.songIdx, static_cast<uint8_t>(std::max<int32_t>(0, (clock - 60) / static_cast<int32_t>(EIGHTH_MS))));
    for (;; ++step) {
        const SongNote n = songNoteAt(w.songIdx, step);
        const int x = xAt(n.at, clock);
        if (n.degree == 0 || x > 155) break;
        if (x < NOW_X - 1) continue; // it has sounded
        const int y = noteY(n.degree);
        for (int k = x + 8; n.eighths > 2 && k < x + n.eighths * EIGHTH_W - 6 && k < 158; k += 3) {
            g.drawPixel(k, y, INK_DIM);
        }
        if (ringed) {
            drawDegree(g, x, y, n.degree, INK_DIM);
            continue;
        }
        ringed = true; // the next one
        g.drawCircle(x, y, 7, f.ink);
        if (!playing(f) && blinkOn(f.now)) g.drawCircle(x, y, 9, INK_DIM);
        drawDegree(g, x, y, n.degree, INK_WHITE);
    }
    // The note that just sounded bursts where it was played.
    if (within(f.now, w.noteHitMs, 420U)) {
        const int e = static_cast<int>(f.now - w.noteHitMs);
        const int x = NOW_X - 5 - e / 60, y = noteY(w.noteHitDegree);
        g.drawCircle(x, y, 4 + e / 40, e < 200 ? INK_WHITE : f.ink);
        for (int i = 0; i < 4; ++i) {
            const float a = 2.356f + (static_cast<float>(i) - 1.5f) * 0.7f; // to the left, out of the way of the next ones
            const float r = 8.0f + static_cast<float>(e) * 0.03f;
            g.drawPixel(x + static_cast<int>(std::cos(a) * r), y - static_cast<int>(std::sin(a) * r), INK_STAR);
        }
    }
}

// The real D-pad, drawn where it is under the thumb: every arm shows the note it plays, and the
// arm that carries the song on is lit.
void drawPad(const Frame &f) {
    const PetWorld &w = f.w;
    Adafruit_GFX &g = f.g;
    static const int8_t kDx[4] = {-11, 0, 11, 0}, kDy[4] = {0, 11, 0, -11};
    const SongNote next = songNoteAt(w.songIdx, w.songStep);
    const uint8_t hint = next.degree != 0U ? degreeToPad(next.degree) : PAD_NONE; // none during the applause
    for (uint8_t pad = 0; pad < 4; ++pad) {
        const int x = PAD_CX + kDx[pad], y = PAD_CY + kDy[pad];
        const bool down = w.activeNotePad == pad && f.now < w.noteHighlightUntilMs;
        const bool spell = w.melody.candidate != SecretId::None && w.melody.nextPad == pad;
        const bool lit = pad == hint;
        uint16_t c = lit ? f.ink : INK_FAINT;
        if (spell) c = blinkOn(f.now * 2U) ? INK_STAR : INK_WHITE; // something magic is under way
        if (down) c = INK_WHITE;
        const int r = down ? 6 : 5;
        eraseRect(g, x - r, y - r, r * 2 + 1, r * 2 + 1);
        g.drawRoundRect(x - r, y - r, r * 2 + 1, r * 2 + 1, 3, c);
        const uint8_t degree = lit ? next.degree : padToDegree(pad);
        drawDigit(g, x + 1, y - 3, degree == 7 ? 1 : degree, down || lit || spell ? INK_WHITE : INK_DIM);
    }
    if (hint < 4) { // a dart in the middle points at the lit arm
        drawArrow(g, PAD_CX, PAD_CY, hint, 2, f.ink);
    }
}

void drawSpell(const Frame &f) {
    const PetWorld &w = f.w;
    if (w.melody.candidate == SecretId::None) {
        return;
    }
    const SecretInfo &info = secretInfo(w.melody.candidate);
    for (uint8_t i = 0; i < info.seqLen; ++i) {
        const bool done = i < w.melody.matched;
        drawArrow(f.g, 48 + i * 11, 118 - (done ? 1 : 0), info.seq[i], 3,
                  done ? INK_STAR : i == w.melody.matched && blinkOn(f.now) ? INK_WHITE : INK_FAINT);
    }
}

// Footlights: whoever has the melody stands in them.
void drawFootlights(const Frame &f, int cx, int y, int halfW, int beat) {
    for (int x = cx - halfW, i = 0; x <= cx + halfW; x += 5, ++i) {
        f.g.drawFastHLine(x, y, 2, ((i + beat) & 1) != 0 ? INK_STAR : INK_TIGER);
    }
}

// The band: a line for every friend, with what they are playing. My own part is next to the A button.
void drawBand(const Frame &f) {
    const PetWorld &w = f.w;
    const int32_t clock = songClockMs(w, f.now);
    const uint8_t eighth = static_cast<uint8_t>(std::max<int32_t>(0, clock) / static_cast<int32_t>(EIGHTH_MS));
    const bool onStage = w.bandPlaying && clock >= 0 && eighth < bandSongEnd(w.songIdx);
    const bool ring = within(f.now, w.noteHitMs, 160U);
    const int beat = static_cast<int>((w.bandPlaying ? static_cast<uint32_t>(std::max<int32_t>(0, clock)) : f.sync) / (2U * EIGHTH_MS));
    for (int k = 0; k < w.coPlayPeerCount && k < 4; ++k) {
        const NearbyPeer &p = w.coPlayPeers[k];
        const int y = w.coPlayPeerCount > 3 ? 18 + k * 10 : 20 + k * 12;
        const bool inBand = w.bandSize >= 2U && w.bandRankOf[k] != 0xFF;
        const bool singing = w.coPlayPoses[k] == BuddyPose::SingingNote && f.now < w.coPlayPoseUntilMs[k];
        const BandPart part = inBand ? bandPart(w.songIdx, w.bandRankOf[k], w.bandSize, eighth) : BandPart::Melody;
        const bool star = onStage && inBand && part == BandPart::Melody;
        const int hop = singing || (star && ring) ? 2 : inBand ? (beat + k) & 1 : 0;
        eraseRect(f.g, 3, y - 2, 51, 10);
        drawTextCentered(f.g, 34, y - hop, buddyBadge(p.dna), buddyInk(p.dna));
        if (inBand) {
            drawMini(f.g, 5, y - (star && ring ? 1 : 0), onStage ? *PART_MINIS[static_cast<int>(part)] : MINI_MUSIC,
                     star || singing ? INK_STAR : INK_DIM);
        }
        if (star) drawFootlights(f, 34, y + 8, 15, beat);
    }
    if (onStage) {
        const BandPart mine = bandPart(w.songIdx, w.bandRank, w.bandSize, eighth);
        const bool star = mine == BandPart::Melody;
        drawMini(f.g, 37, 109 - (star && ring ? 2 : 0), *PART_MINIS[static_cast<int>(mine)], star ? INK_STAR : INK_DIM);
        if (star) drawFootlights(f, 35, 97, 25, beat);
    }
}

// Is a press what the song needs now? It stands still, or the band is about to stop after this phrase.
bool wantsPress(const Frame &f) {
    const PetWorld &w = f.w;
    if (!playing(f)) {
        return true;
    }
    const int32_t eighth = songClockMs(w, f.now) / static_cast<int32_t>(EIGHTH_MS);
    return w.bandPlaying && eighth % PHRASE >= PHRASE / 2 && w.bandKept != eighth / PHRASE;
}

} // namespace

void drawMusicScene(const Frame &f) {
    const PetWorld &w = f.w;
    Adafruit_GFX &g = f.g;
    constexpr int kFoot = 94;

    drawSecretBehind(f, 80, 60);
    if (f.now < w.phraseClearUntilMs) {
        drawTwinkles(g, f.now, 8, INK_STAR, INK_ACCENT);
    }
    drawBand(f);
    BuddyLook me = myLook(f);
    me.cx = 35;
    me.footY = kFoot;
    me.gazeX = 2;
    drawBuddy(g, me);
    drawScore(f);
    drawRisingHearts(f, 35, 50, 8);

    // A: the friendly giant button that always knows how the song goes on.
    const bool hit = within(f.now, w.noteHitMs, 160U);
    drawButtonRing(g, 20, 112, 'A', hit ? INK_WHITE : f.ink, 9);
    if (wantsPress(f)) {
        const int halo = 11 + static_cast<int>((f.now / 100U) % 6U) / 2;
        g.drawCircle(20, 112, halo, blinkOn(f.now) ? INK_DIM : INK_FAINT);
    }
    drawSpell(f);
    drawPad(f);
    drawSecretFront(f);
    drawHeader(f);
    drawStickerCard(f);
}
