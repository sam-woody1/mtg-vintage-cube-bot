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
