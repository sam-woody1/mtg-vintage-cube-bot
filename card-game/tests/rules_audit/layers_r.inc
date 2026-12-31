#include "layers_util.h"
#include "../../effects.h"
void run(D deck, D all) {
  IN("a keyword counter is seen by every reader, also with no other effect in play (122.1b, 613.1f)");
  const int a = fld(g, 0, "Grizzly Bear"), z = fld(g, 0, "Grizzly Bear");
  ob(g, a).counters["flying"] = 1;
  target_filter flies; flies.alternatives.emplace_back(); flies.alternatives[0].keywords = {keyword::flying};
  const auto seen = [&](int id) { const auto& o = ob(g, id); return std::to_string(current_has_keyword(g.b, o, keyword::flying)) + std::to_string(current_characteristics(g.b, o).has_keyword(keyword::flying)) + std::to_string(matches_filter(flies, g.b, o, 0)) + std::to_string(matches_filter(flies, permanent_filter_subject(g.b, o), 0)); };
  EXPECT("with the counter", seen(a), std::string("1111"));
  EXPECT("without", seen(z), std::string("0000"));
  ob(g, a).counters.clear();
  EXPECT("removed", seen(a), std::string("0000"));
  OUT
}
PROBE_MAIN
