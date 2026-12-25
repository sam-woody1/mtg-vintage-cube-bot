#include "test_support.h"
// cards.db has only Forest and Mountain; Plains, Island and Swamp are made as fuzz_games does.
inline std::vector<card> all_with_basics(){
    auto all=load_all_cards("cards.db");
    const char* n[]={"Plains","Island","Swamp"}; const char* m[]={"{W}","{U}","{B}"};
    for(int i=0;i<3;++i){card c=find_card(all,"Forest");c.id=-1-i;c.card_name=n[i];c.subtypes={n[i]};c.produces=parse_mana_cost(m[i]);all.push_back(c);}
    return all;
}
