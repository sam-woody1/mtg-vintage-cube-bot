#include "test_support.h"
#include "mana_abilities.h"
#include "abilities.h"
#include "continuous_effects.h"
#include "static_abilities.h"
#include "casting_permissions.h"
#include "draws.h"
#include "monarch.h"
#include "effects.h"
#include <string>
#define P(x) std::cout << "  " << #x << " = " << (x) << "\n"
// expectation line: prints expected vs actual
#define EX(x, want) do { auto got_ = (x); auto want_ = (want); std::cout << (got_ == want_ ? "  ok   " : "  DIFF ") << #x << " expected " << want_ << " actual " << got_ << "\n"; if (got_ == want_) ++passed; else ++failed; } while (0)
inline std::vector<card> all, deck;
inline Battle fresh(){ Battle b = started_battle(deck); advance_to(b, turn_step::main1); b.players[0].hand.clear(); b.players[1].hand.clear(); return b; }
inline card C(const std::string& n){ for(auto&c:all) if(c.card_name==n&&!c.is_face) return c; for(auto&c:all) if(c.card_name==n) return c; std::cout<<"NO CARD "<<n<<std::endl; throw 1; }
inline int bf(Battle&b,int p,const std::string& n){ put_on_battlefield(b,p,C(n)); return b.players[p].battlefield.back().id; }
inline target T(int id){ target t; t.permanent_id=id; return t; }
inline target TI(const Battle&b,int id){ for(int p=0;p<2;++p) for(size_t i=0;i<b.players[p].battlefield.size();++i) if(b.players[p].battlefield[i].id==id){ target t; t.player_index=p; t.permanent_index=(int)i; return t;} return {}; }
inline target TG(int id){ target t; t.graveyard_id=id; return t; }
inline target TS(int id){ target t; t.stack_id=id; return t; }
inline bool cast(Battle&b,int p,const std::string& n,mana_pool m,std::vector<target> t={},cost_choice ch={}){ int i=put_in_hand(b,p,C(n)); b.players[p].mana=m; return play_card(b,p,i,t,ch); }
inline const permanent* named(const Battle&b,const std::string&n){ for(auto&p:b.players) for(auto&o:p.battlefield) if(o.source->card_name==n) return &o; return nullptr; }
inline int ngy(const Battle&b,int p,const std::string&n){ int c=0; for(auto&o:b.players[p].graveyard) if(o.source->card_name==n) ++c; return c; }
inline int nhand(const Battle&b,int p,const std::string&n){ int c=0; for(auto&o:b.players[p].hand) if(o.source->card_name==n) ++c; return c; }
inline int nexile(const Battle&b,const std::string&n){ int c=0; for(auto&o:b.exile) if(o.source->card_name==n) ++c; return c; }
inline int nbf(const Battle&b,int p,const std::string&n){ int c=0; for(auto&o:b.players[p].battlefield) if(o.source->card_name==n) ++c; return c; }
inline void show(const Battle&b,size_t cap=20){ auto d=current_decision(b); std::cout<<"  decision "<<(int)d.kind<<" player "<<d.player<<" stack "<<b.priority.stack.size()<<" pending "<<b.priority.pending.size()<<"\n"; auto a=legal_game_actions(b); for(size_t i=0;i<a.size()&&i<cap;++i) std::cout<<"    "<<format_game_action(a[i])<<"\n"; if(a.size()>cap) std::cout<<"    ... "<<a.size()<<"\n"; }
// answer every decision with the first legal action until the stack is empty (or n steps)
inline void settle(Battle&b,int n=200){ while(n-->0){ auto d=current_decision(b); if(d.kind==decision_kind::finished) return; if(d.kind==decision_kind::priority){ if(b.priority.stack.empty()) return; pass_priority(b,d.player); continue;} auto a=legal_game_actions(b); if(a.empty()) return; if(d.kind==decision_kind::attackers||d.kind==decision_kind::blockers||d.kind==decision_kind::advance) return; if(!apply_game_action(b,a[0])) return; } }
inline void setup(){ all=load_all_cards("cards.db"); deck=load_deck("cards.db","Red Green Starter"); }
#define DONE std::cout << passed << " as expected, " << failed << " different\n";
// attacks with ids, blocks with (blocker id, attacker id), stops at the first priority/trigger decision in the combat damage step
inline bool fight(Battle&b,std::vector<int> ids,std::vector<std::pair<int,int>> blk={}){
  advance_to(b,turn_step::declare_attackers); if(b.step!=turn_step::declare_attackers) return false;
  attack_action aa; aa.attacker_ids=ids; if(!apply_game_action(b,{b.active_player,aa})) return false;
  for(int i=0;i<60&&b.step==turn_step::declare_attackers;++i) { settle(b); pass_pair(b);} 
  if(b.step!=turn_step::declare_blockers) return false;
  block_action ba; for(auto&x:blk) ba.blocks.push_back({x.first,x.second}); if(!apply_game_action(b,{1-b.active_player,ba})) return false;
  for(int i=0;i<60&&b.step==turn_step::declare_blockers;++i){ settle(b); pass_pair(b);} return true; }
