#pragma once

#include <cstdint>
#include <cstring>
#include <functional>
#include <map>
#include <memory>
#include <vector>

#include "pet_world.h"

// Consoles on a table. Every frame is 20 ms like on the device; with a Table they talk through the
// real beacon encoder, and most beacons get lost, like in the air (28 % scan duty cycle).

enum class Btn { Up, Down, Left, Right, A, B };

struct Console {
    static constexpr uint32_t FRAME = 20;

    PetWorld w{};
    PersistentSave save{};
    SensorSnapshot sens{};
    ButtonInput btn{};
    AmbientCommotion commotion{};
    std::vector<NearbyPeer> peers; // used when there is no Table
    std::vector<IncomingPeerEvent> inbox;
    PeerTracker tracker{};
    PetWorldOutput out{};
    uint32_t now = 1000;
    uint32_t id = 0x100001;

    std::map<int, int> sent;   // PeerAction -> how often
    std::map<int, int> played; // SoundEffect -> how often
    std::vector<uint8_t> sentParams;
    std::function<void(Console &)> everyFrame;

    static Console adopted(uint32_t dnaSeed = 4321, uint8_t stage = 2) {
        Console c;
        c.save.adopted = true;
        c.save.dna = generateBuddyDna(dnaSeed);
        c.save.stage = stage;
        c.save.stars = stage >= 3 ? 40 : stage == 2 ? 16 : 1;
        petWorldInit(c.w, c.save, 77, c.now);
        return c;
    }
    static Console egg() {
        Console c;
        petWorldInit(c.w, c.save, 42, c.now);
        return c;
    }

    void frame(const std::vector<NearbyPeer> &near) {
        petWorldStep(w, save, btn, sens, near.empty() ? nullptr : near.data(), near.size(), !near.empty(),
                     inbox.empty() ? nullptr : inbox.data(), inbox.size(), 0x0200C0A81E42ULL, 0x9E3779B9U * (now + id), now,
                     out, commotion);
        inbox.clear();
        btn.upPressed = btn.downPressed = btn.leftPressed = btn.rightPressed = btn.aPressed = btn.bPressed = false;
        sens.strongShake = sens.shellTapOrBlow = false; // edges, reported once
        sent[static_cast<int>(out.txPeerAction)]++;
        if (out.txPeerAction != PeerAction::None) {
            sentParams.push_back(out.txPeerParam);
        }
        played[static_cast<int>(out.sfx)]++;
        played[static_cast<int>(out.friendSfx)]++;
        if (everyFrame) everyFrame(*this);
        now += FRAME;
    }
    void step() { frame(peers); }
    void run(uint32_t ms) {
        for (uint32_t t = 0; t < ms; t += FRAME) step();
    }

    void down(Btn b) { set(b, true); }
    void release(Btn b) { set(b, false); }
    // The output of the frame that reacted to the button stays in `out` when after == 0.
    void press(Btn b) {
        down(b);
        step();
        release(b);
    }
    // Press, let go 80 ms later, then wait. Returns the first sound that was heard.
    SoundEffect tap(Btn b, uint32_t afterMs = 200) {
        SoundEffect heard = SoundEffect::None;
        const auto listen = [&] {
            if (heard == SoundEffect::None) heard = out.sfx;
        };
        down(b);
        for (int i = 0; i < 4; ++i) step(), listen();
        release(b);
        for (uint32_t t = 0; t < afterMs; t += FRAME) step(), listen();
        return heard;
    }
    void hold(Btn b, uint32_t ms) {
        down(b);
        run(ms);
        release(b);
        step();
    }
    void shake() {
        sens.strongShake = true;
        step();
    }
    void knock() {
        sens.shellTapOrBlow = true;
        step();
    }
    void peekaboo() {
        sens.peekabooHidden = true;
        run(600);
        sens.peekabooHidden = false;
        step();
    }
    void hear(const NearbyPeer &from, PeerAction action, uint8_t param = 0) {
        IncomingPeerEvent ev{};
        ev.valid = true;
        ev.fromDeviceId24 = from.deviceId24;
        ev.fromDnaPacked = from.dnaPacked;
        ev.fromStage = from.stage;
        ev.action = action;
        ev.param = param;
        inbox.push_back(ev);
    }
    int count(PeerAction a) { return sent[static_cast<int>(a)]; }
    int count(SoundEffect s) { return played[static_cast<int>(s)]; }
    bool found(SecretId id) const { return (w.secretsMask & secretBit(id)) != 0U; }

private:
    void set(Btn b, bool on) {
        switch (b) {
        case Btn::Up: btn.up = on; btn.upPressed = on; break;
        case Btn::Down: btn.down = on; btn.downPressed = on; break;
        case Btn::Left: btn.left = on; btn.leftPressed = on; break;
        case Btn::Right: btn.right = on; btn.rightPressed = on; break;
        case Btn::A: btn.a = on; btn.aPressed = on; break;
        case Btn::B: btn.b = on; btn.bPressed = on; break;
        }
    }
};

inline NearbyPeer friendBuddy(uint32_t id, uint32_t dnaSeed) {
    NearbyPeer p{};
    p.active = true;
    p.closeCoPlay = true;
    p.deviceId24 = id;
    p.dna = generateBuddyDna(dnaSeed);
    p.dnaPacked = packBuddyDna(p.dna);
    p.stage = 2;
    p.mood = static_cast<uint8_t>(BuddyPose::IdleBreathe);
    return p;
}

// Several consoles that hear each other's beacons.
struct Table {
    std::vector<std::unique_ptr<Console>> seats;
    double heard = 0.28; // chance that one beacon reaches one listener
    uint32_t rng = 12345;
    // Signal strength from one seat to another; every beacon varies by another 0 to -15 dB.
    std::function<int(size_t from, size_t to)> signal = [](size_t, size_t) { return -58; };

    Console &sit(uint32_t id, uint32_t dnaSeed, uint32_t clockLeadMs = 0) {
        seats.push_back(std::make_unique<Console>(Console::adopted(dnaSeed)));
        Console &c = *seats.back();
        c.id = id;
        peerTrackerInit(c.tracker, id);
        c.tracker.clockOffsetMs = static_cast<int32_t>(clockLeadMs);
        if (seats.size() > 1) c.now = seats[0]->now;
        return c;
    }
    double chance() {
        rng = rng * 1664525U + 1013904223U;
        return static_cast<double>(rng >> 8) / 16777216.0;
    }
    void step() {
        for (size_t i = 0; i < seats.size(); ++i) {
            Console &c = *seats[i];
            peerTrackerPrune(c.tracker, c.now);
            // One beacon every 120 ms, everybody at a different moment.
            const ProximityPacket tx = peerTrackerComposeBeacon(c.tracker, c.save, static_cast<uint8_t>(c.w.pose), c.w.sleeping,
                                                                c.w.socialJoined, c.now);
            if ((c.now / Console::FRAME + i * 2U) % 6U != 0U) continue;
            uint8_t adv[31];
            const size_t len = encodeBleAdvPayload(tx, adv);
            for (size_t j = 0; j < seats.size(); ++j) {
                if (j == i || chance() >= heard) continue;
                ProximityPacket rx{};
                if (!decodeBleAdvPayload(adv, len, rx)) continue;
                Console &to = *seats[j];
                const IncomingPeerEvent ev = peerTrackerIngest(to.tracker, rx, static_cast<int8_t>(signal(i, j) - static_cast<int>(rng >> 28)), to.now);
                if (to.w.socialJoined && ev.valid) to.inbox.push_back(ev);
            }
        }
        for (auto &seat : seats) {
            Console &c = *seat;
            NearbyPeer near[MAX_NEARBY_PEERS]{};
            const size_t n = peerTrackerGetClosePeers(c.tracker, near);
            c.commotion = peerTrackerGetCommotion(c.tracker);
            c.frame(std::vector<NearbyPeer>(near, near + n));
            if (c.out.txPeerAction != PeerAction::None) {
                peerTrackerQueueAction(c.tracker, c.out.txPeerAction, c.out.txPeerParam, c.out.txPeerTargetId, c.now);
            }
        }
    }
    void run(uint32_t ms) {
        for (uint32_t t = 0; t < ms; t += Console::FRAME) step();
    }
    void tap(Console &c, Btn b, uint32_t afterMs = 200) {
        c.down(b);
        run(80);
        c.release(b);
        run(afterMs);
    }
    // Everybody knows everybody.
    void meet() {
        run(4000);
        run(6000); // the greeting is over
    }
};
