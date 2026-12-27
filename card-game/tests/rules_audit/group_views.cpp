// Rules audit group views: what player_view shows each player, and that nothing hidden is in it (see README.md here).
#include "audit.h"
#include "player_view.h"

#include <chrono>
#include <fstream>
#include <functional>
#include <map>
#include <random>
#include <set>
#include <sstream>
#include <unordered_map>
#include <unordered_set>

namespace audit_views_group {
#include "c2_h.h"
namespace p_views_v1_a {
#include "views_v1_a.inc"
}
namespace p_views_v1_b {
#include "views_v1_b.inc"
}
namespace p_views_v1_c {
#include "views_v1_c.inc"
}
}

std::vector<audit_probe> audit_probes_views() {
    return {
        {"views_v1_a", [] { audit_views_group::p_views_v1_a::probe(); }},
        {"views_v1_b", [] { audit_views_group::p_views_v1_b::probe(); }},
        {"views_v1_c", [] { audit_views_group::p_views_v1_c::probe(); }},
    };
}
