#include "world_internal.h"

#include <algorithm>

#include "ui_theme.h"

namespace world {

namespace {

constexpr uint8_t STICKER_ROWS = SECRET_COUNT / STICKER_COLS;

void flipPage(Ctx &c, int delta) {
    PetWorld &w = c.w;
    w.mePrevPage = w.mePage;
    w.mePage = static_cast<uint8_t>((w.mePage + ME_PAGE_COUNT + delta) % ME_PAGE_COUNT);
    w.mePageMs = stamp(c.now);
    if (w.mePage == ME_PAGE_STICKERS) {
        // Come in on the side we walked in from.
        w.stickerCursor = (delta > 0) ? 0U : static_cast<uint8_t>(STICKER_COLS - 1U);
        w.stickerCursorMs = 0; // no hint until a sticker is actually picked
    }
    clickStep(c, w.mePage);
}

void close(Ctx &c) {
    goHome(c);
    say(c, SoundEffect::UiCancel);
}

void stepStickers(Ctx &c) {
    PetWorld &w = c.w;
    int col = w.stickerCursor % STICKER_COLS;
    int row = w.stickerCursor / STICKER_COLS;
    if (c.btn.leftPressed) col--;
    if (c.btn.rightPressed) col++;
    if (c.btn.upPressed) row--;
    if (c.btn.downPressed) row++;
    if (col < 0 || col >= STICKER_COLS) {
        flipPage(c, col < 0 ? -1 : +1);
        return;
    }
    if (row < 0 || row >= STICKER_ROWS) {
        return;
    }
    const uint8_t next = static_cast<uint8_t>(row * STICKER_COLS + col);
    if (next != w.stickerCursor) {
        w.stickerCursor = next;
        w.stickerCursorMs = stamp(c.now);
        clickStep(c, col + (STICKER_ROWS - 1 - row));
        return;
    }
    if (!c.btn.aPressed) {
        return;
    }
    const SecretId id = static_cast<SecretId>(w.stickerCursor + 1U);
    if ((w.secretsMask & secretBit(id)) != 0U) {
        goHome(c); // a found sticker is a remote control for its show
        w.sleeping = false;
        startSecret(c, id, SecretFrom::Replay);
    } else {
        w.stickerCursorMs = stamp(c.now); // plays the hint from the beginning
        say(c, SoundEffect::PetCuriousTilt);
    }
}

} // namespace

void enterMe(Ctx &c) {
    PetWorld &w = c.w;
    w.mePage = ME_PAGE_CARD;
    w.mePrevPage = ME_PAGE_CARD;
    w.mePageMs = 0;
    w.resetHoldStartMs = 0;
    w.resetHoldPct = 0;
    changeMode(c, WorldMode::AlbumCard, SCREEN_CX);
    clickStep(c, 0);
}

void stepMe(Ctx &c) {
    PetWorld &w = c.w;
    w.pose = (c.now < w.poseUntilMs) ? w.timedPose : BuddyPose::IdleBreathe;

    // Starting over takes both hands and three seconds, and is confirmed on its own screen.
    if (c.btn.left && c.btn.b) {
        if (w.resetHoldStartMs == 0) {
            w.resetHoldStartMs = stamp(c.now);
        }
        const uint32_t held = c.now - w.resetHoldStartMs;
        w.resetHoldPct = static_cast<uint8_t>(std::min<uint32_t>(100U, held * 100U / 3000U));
        if (held >= 3000U) {
            w.resetHoldStartMs = 0;
            w.resetHoldPct = 0;
            changeMode(c, WorldMode::ResetConfirm, SCREEN_CX);
            say(c, SoundEffect::PetCuriousTilt);
        }
        return;
    }
    w.resetHoldStartMs = 0;
    w.resetHoldPct = 0;

    if (c.btn.bPressed) {
        close(c);
        return;
    }
    if (w.mePage == ME_PAGE_STICKERS) {
        stepStickers(c);
        return;
    }
    if (c.btn.leftPressed || c.btn.rightPressed) {
        flipPage(c, c.btn.rightPressed ? +1 : -1);
    } else if (c.btn.upPressed && w.mePage == ME_PAGE_CARD) {
        // soft -> standard -> loud -> soft. No mute: children think it broke.
        static const uint8_t kNextVolume[4] = {3, 0, 0, 1};
        c.save.volumeMode = kNextVolume[c.save.volumeMode & 3U];
        c.out.volumeChanged = true;
        c.out.sfx = SoundEffect::UiConfirm;
        c.out.saveDirty = true;
        c.out.saveImmediate = true;
    } else if (c.btn.aPressed || c.btn.downPressed) {
        close(c);
    }
}

void stepResetConfirm(Ctx &c) {
    PetWorld &w = c.w;
    if (c.btn.aPressed) {
        storageResetAdoption(c.save, c.now);
        changeMode(c, WorldMode::HatchingEgg, SCREEN_CX);
        w.eggTaps = 0;
        w.pose = BuddyPose::EggRock;
        w.activeSecret = SecretId::None;
        c.out.sfx = SoundEffect::UiConfirm;
        c.out.saveImmediate = true;
    } else if (c.btn.bPressed || c.btn.upPressed || c.btn.downPressed) {
        changeMode(c, WorldMode::AlbumCard, SCREEN_CX, true);
        say(c, SoundEffect::UiCancel);
    }
}

} // namespace world
