#pragma once

#include "zones.h"

namespace engine_detail {
void collect_death_triggers(Battle& b, zone_location object);
void collect_entry_triggers(Battle& b, const std::vector<int>& entered_ids);
}
