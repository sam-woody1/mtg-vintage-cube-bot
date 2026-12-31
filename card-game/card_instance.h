#pragma once

#include "cards.h"

#include <memory>

// A card definition shared by every object made from it. Definitions never change during a game
// (changes go through continuous effects), so copying a game copies pointers, not card text.
class card_ref {
public:
    card_ref() : card_ref(blank()) {}
    card_ref(card definition) : card_ref(std::make_shared<const card>(std::move(definition))) {}
    card_ref(std::shared_ptr<const card> definition)
        : card_(definition ? std::move(definition) : blank()), static_layers_(layers_of(*card_)) {}
    const card* operator->() const { return card_.get(); }
    const card& operator*() const { return *card_; }
    operator const card&() const { return *card_; }
    const card& get() const { return *card_; }
    unsigned static_layers() const { return static_layers_; }

private:
    static const std::shared_ptr<const card>& blank() {
        static const auto empty = std::make_shared<const card>();
        return empty;
    }
    static unsigned layers_of(const card& definition) {
        unsigned layers = 0;
        for (const auto& ability : definition.statics) layers |= ::static_layers(ability);
        return layers;
    }
    std::shared_ptr<const card> card_;
    unsigned static_layers_ = 0;
};

struct card_identity {
    int id = 0;
    int owner = -1;
};

struct card_instance {
    card_ref source;
    int id = 0;
    card_identity identity;
    bool face_down = false;
    bool looked_at_by[2] = {false, false};
    bool remembered_by[2] = {false, false};
};
