#pragma once
// Everything the audit probes use, included once so each probe can sit in its own namespace.
#include "abilities.h"
#include "cards.h"
#include "casting_permissions.h"
#include "color_choice.h"
#include "combat.h"
#include "combat_damage.h"
#include "continuous_effects.h"
#include "damage.h"
#include "draws.h"
#include "effects.h"
#include "event_choice.h"
#include "game_actions.h"
#include "hand_choice.h"
#include "library_look.h"
#include "library_search.h"
#include "mana_abilities.h"
#include "mana_payment.h"
#include "monarch.h"
#include "optional_choice.h"
#include "permanent_choice.h"
#include "protection.h"
#include "sagas.h"
#include "spell_copies.h"
#include "static_abilities.h"
#include "test_support.h"
#include "triggers.h"
#include "zone_replacements.h"
#include "zones.h"

#include <algorithm>
#include <deque>
#include <functional>
#include <iostream>
#include <map>
#include <random>
#include <set>
#include <sstream>
#include <string>
#include <utility>
#include <vector>

// Every probe loads the cards; they are read from the database once.
const std::vector<card>& audit_cards();
const std::vector<card>& audit_deck();
#define load_all_cards(database) audit_cards()
#define load_deck(database, name) audit_deck()

struct audit_probe {
    const char* name;
    void (*run)();
};
std::vector<audit_probe> audit_probes_c1();
std::vector<audit_probe> audit_probes_c2();
std::vector<audit_probe> audit_probes_c3();
std::vector<audit_probe> audit_probes_c4();
std::vector<audit_probe> audit_probes_c5();
std::vector<audit_probe> audit_probes_r1();
std::vector<audit_probe> audit_probes_r2();
std::vector<audit_probe> audit_probes_r3a();
std::vector<audit_probe> audit_probes_r3b();
std::vector<audit_probe> audit_probes_r4();
std::vector<audit_probe> audit_probes_r5a();
std::vector<audit_probe> audit_probes_r5b();
std::vector<audit_probe> audit_probes_cards();
std::vector<audit_probe> audit_probes_listing();
std::vector<audit_probe> audit_probes_recorded();
std::vector<audit_probe> audit_probes_gaps();
