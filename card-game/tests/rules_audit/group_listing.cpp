// Rules audit group listing: what a training program sees of a game. The listed actions, the
// object IDs and the records of known cards (see README.md here).
#include "audit.h"

namespace audit_listing_group {
#include "c2_h.h"
namespace p_listing {
#include "listing.inc"
}
}

std::vector<audit_probe> audit_probes_listing() {
    return {
        {"listing", [] { audit_listing_group::p_listing::probe(); }},
    };
}
