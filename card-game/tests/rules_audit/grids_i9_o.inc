#include "leftovers_util.h"
using namespace engine_detail;
void run(D deck, D all) { for (int o : {0, 1}) S("daybound front and nightbound back with neither day nor night: it becomes day (702.145d, g)", const int a = fld(g, 0, "Reckless Stormseeker"), b = fld(g, 0, "Outland Liberator"); g.b.time_of_day = Battle::day_night::neither; transform_permanent(g.b, o ? a : b); g.b.time_of_day = Battle::day_night::neither; std::cout << nm(g, a) << " / " << nm(g, b) << "\n"; check_state_based_actions(g.b); EXPECT("day", int(g.b.time_of_day), int(Battle::day_night::day));) }
PROBE_MAIN
