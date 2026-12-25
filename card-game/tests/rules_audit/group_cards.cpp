// Rules audit group cards: exact amounts of single cards (see README.md here).
#include "audit.h"

namespace audit_cards_group {
#include "c2_h.h"
namespace p_cards_counts {
#include "cards_counts.inc"
}
}

std::vector<audit_probe> audit_probes_cards() {
    return {
        {"cards_counts", [] { audit_cards_group::p_cards_counts::probe(); }},
    };
}
