#pragma once

#include "cards.h"

#include <memory>

// A card definition shared by every object made from it. Definitions never change during a game
// (changes go through continuous effects), so copying a game copies pointers, not card text.
class card_ref {
public:
    card_ref() : card_(blank()) {}
    card_ref(card definition) : card_(std::make_shared<const card>(std::move(definition))) {}   // NOLINT: implicit
    card_ref(std::shared_ptr<const card> definition) : card_(definition ? std::move(definition) : blank()) {}
    const card* operator->() const { return card_.get(); }
    const card& operator*() const { return *card_; }
    operator const card&() const { return *card_; }   // NOLINT: implicit, so it passes as a card
    const card& get() const { return *card_; }

private:
    static const std::shared_ptr<const card>& blank() {
        static const auto empty = std::make_shared<const card>();
        return empty;
    }
    std::shared_ptr<const card> card_;
};

struct card_identity {
    int id = 0;                // persists for the whole game
    int owner = -1;
};

struct card_instance {
    card_ref source;           // card definition, independent of identity
    int id = 0;                // identifies this incarnation in its current zone
    card_identity identity;
    bool face_down = false;    // exiled face down: no player may look at it (rule 406.3)
    // While it is exiled face down: who has been allowed to look at it (they may keep looking, rule 406.3), and
    // who remembers it from the hand it was exiled from: its owner, and the opponent if they had seen it there.
    bool looked_at_by[2] = {false, false};
    bool remembered_by[2] = {false, false};
};
