#include <Adafruit_GFX.h>

#include <algorithm>
#include <cmath>

#include "buddy_sprites.h"
#include "scenes.h"
#include "ui_draw.h"

namespace {

constexpr int NOW_X = 86;   // where the next note waits to be played
constexpr int NOTE_STEP = 18;
constexpr int PAD_CX = 134, PAD_CY = 110;

int noteY(uint8_t degree) { // higher notes hang higher
    return 89 - degree * 9;
}

void drawHeader(const Frame &f) {
    const PetWorld &w = f.w;
    Adafruit_GFX &g = f.g;
    drawIcon(g, 4, 1, *SONG_ICONS[w.songIdx % SONG_COUNT], INK_STAR);
    drawPipRow(g, 80, 7, 9, songPhraseCount(w.songIdx), songPhrasesDone(w.songIdx, w.songStep), INK_STAR);
    for (int i = 0; i < w.coPlayPeerCount && i < 4; ++i) {
        const uint16_t c = buddyInk(w.coPlayPeers[i].dna);
        drawMini(g, 148 - i * 10, 4, MINI_FRIEND, c);
    }
    g.drawFastHLine(0, GAME_BAR_LINE_Y, 160, INK_FAINT);
}

// The melody as a path: the child sees it climb and fall before hearing it.
void drawScore(const Frame &f) {
    const PetWorld &w = f.w;
    Adafruit_GFX &g = f.g;
    const int slide = static_cast<int>((1.0f - progress01(f.now, w.noteHitMs, 130U)) * NOTE_STEP);
    int px = 0, py = 0;
    for (int i = 0; i < 5; ++i) {
        const SongNote n = songNoteAt(w.songIdx, static_cast<uint8_t>(w.songStep + i));
        if (n.degree == 0) {
            break;
        }
        const int x = NOW_X + i * NOTE_STEP + (w.songStep > 0 ? slide : 0);
        const int y = noteY(n.degree);
        if (x > 156) {
            break;
        }
        if (i > 0) { // dotted thread between notes
            for (int k = 1; k < 4; ++k) {
                g.drawPixel(px + (x - px) * k / 4, py + (y - py) * k / 4, INK_DIM);
            }
        }
        px = x;
        py = y;
    }
    for (int i = 4; i >= 0; --i) {
        const SongNote n = songNoteAt(w.songIdx, static_cast<uint8_t>(w.songStep + i));
        const int x = NOW_X + i * NOTE_STEP + (w.songStep > 0 ? slide : 0);
        if (n.degree == 0 || x > 156) {
            continue;
        }
        const int y = noteY(n.degree);
        const int r = i == 0 ? 8 : 5;
        eraseRect(g, x - r, y - r, r * 2 + 1, r * 2 + 1);
        const uint16_t c = i == 0 ? INK_WHITE : INK_DIM;
        g.drawCircle(x, y, r, i == 0 ? f.ink : INK_DIM);
        if (n.phraseEnd) g.drawCircle(x, y, r + 2, INK_FAINT); // long note
        drawDigit(g, x + 1, y - 3, n.degree == 7 ? 1 : n.degree, c);
        if (n.degree == 7) g.drawPixel(x, y - 5, c); // high Do: a dot on top, as in jianpu
        if (i == 0 && blinkOn(f.now)) g.drawCircle(x, y, r + 1, f.ink);
    }
    // The note that just sounded bursts where it was played.
    if (within(f.now, w.noteHitMs, 420U)) {
        const int e = static_cast<int>(f.now - w.noteHitMs);
        const int x = NOW_X - 14, y = noteY(w.noteHitDegree);
        g.drawCircle(x, y, 4 + e / 26, e < 200 ? INK_WHITE : f.ink);
        g.drawCircle(x, y, 2 + e / 40, INK_STAR);
        for (int i = 0; i < 4; ++i) {
            const float a = 0.785f + static_cast<float>(i) * 1.5708f;
            const float r = 8.0f + static_cast<float>(e) * 0.03f;
            g.drawPixel(x + static_cast<int>(std::cos(a) * r), y + static_cast<int>(std::sin(a) * r), INK_STAR);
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
    const uint8_t hint = degreeToPad(next.degree);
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

// The band: friends' faces bob above me and jump when it is their note.
void drawBand(const Frame &f) {
    const PetWorld &w = f.w;
    static const uint8_t kX[4] = {18, 54, 18, 54}, kY[4] = {24, 24, 37, 37};
    for (int k = 0; k < w.coPlayPeerCount && k < 4; ++k) {
        const NearbyPeer &p = w.coPlayPeers[k];
        const bool singing = w.coPlayPoses[k] == BuddyPose::SingingNote && f.now < w.coPlayPoseUntilMs[k];
        const int hop = singing ? 4 : ((f.sync / (BEAT_MS * 2U) + static_cast<uint32_t>(k)) & 1U ? 1 : 0);
        drawTextCentered(f.g, kX[k], kY[k] - hop, buddyBadge(p.dna), buddyInk(p.dna));
        if (singing) drawMini(f.g, kX[k] + 13, kY[k] - 9, MINI_MUSIC, INK_STAR);
    }
}

} // namespace

void drawMusicScene(const Frame &f) {
    const PetWorld &w = f.w;
    Adafruit_GFX &g = f.g;
    constexpr int kFoot = 94;

    drawSecretBehind(f, 80, 60);
    drawBand(f);
    BuddyLook me = myLook(f);
    me.cx = 35;
    me.footY = kFoot;
    me.gazeX = 2;
    drawBuddy(g, me);
    drawScore(f);
    if (f.now < w.phraseClearUntilMs) {
        drawTwinkles(g, f.now, 8, INK_STAR, INK_ACCENT);
    }
    drawRisingHearts(f, 35, 50, 8);

    // A: the friendly giant button that always knows how the song goes on.
    const bool hit = within(f.now, w.noteHitMs, 160U);
    drawButtonRing(g, 20, 112, 'A', hit ? INK_WHITE : f.ink, 9);
    const int halo = 11 + static_cast<int>((f.now / 100U) % 6U) / 2;
    g.drawCircle(20, 112, halo, blinkOn(f.now) ? INK_DIM : INK_FAINT);
    drawSpell(f);
    drawPad(f);
    drawSecretFront(f);
    drawHeader(f);
    drawStickerCard(f);
}
