#include "abilities.h"
#include "casting_permissions.h"
#include "combat.h"
#include "continuous_effects.h"
#include "damage.h"
#include "event_choice.h"
#include "game_actions.h"
#include "hand_choice.h"
#include "library_look.h"
#include "library_search.h"
#include "mana_abilities.h"
#include "mana_payment.h"
#include "optional_choice.h"
#include "permanent_choice.h"
#include "static_abilities.h"
#include "test_support.h"
#include "triggers.h"
#include "zones.h"
#include "effects.h"
#include <map>
inline target P(int p){ target t; t.player_index=p; return t; }
inline target at(int id){ target t; t.permanent_id=id; return t; }
inline target G(int id){ target t; t.graveyard_id=id; return t; }
inline target S(int id){ target t; t.stack_id=id; return t; }
inline bool answer(Battle& b,int p,bool y){ auto v=optional_choice_for(b,p); return v && choose_optional(b,p,v->request_id,y); }
struct F : game_fixture {
  using game_fixture::game_fixture;
  permanent* o(int id){ return find_permanent(b,id); }
  int pw(int id){ return o(id)?current_power(b,*o(id)):-100; }
  int to(int id){ return o(id)?current_toughness(b,*o(id)):-100; }
  bool kw(int id, keyword k){ return o(id)&&current_has_keyword(b,*o(id),k); }
  bool ty(int id, card_type k){ return o(id)&&current_has_type(b,*o(id),k); }
  bool act(int p,int id,int idx,std::vector<target> t={},mana_pool pool={},activation_payment pay={}){
    engine_detail::grant_priority(b,p); b.players[p].mana=pool;
    return apply_game_action(b,{p,activate_action{id,idx,std::move(t),pay}}); }
  bool play(int p,const std::string& n,mana_pool pool,std::vector<target> t={},cost_choice c={}){
    int i=put_in_hand(b,p,get(n)); b.players[p].mana=pool;
    return apply_game_action(b,{p,play_action{b.players[p].hand[i].id,std::move(t),c}}); }
  bool attack(std::vector<int> ids){ return apply_game_action(b,{b.active_player,attack_action{ids}}); }
  void main_of(int p){ next_upkeep_of(p); advance_to(b,turn_step::main1); b.players[0].mana=b.players[1].mana={}; }
  int newest(int p,const std::string& n){ int r=0; for(auto&e:b.players[p].battlefield) if(e.source->card_name==n&&e.id>r) r=e.id; return r; }
};
inline void show(const std::string& what,const std::string& exp,const std::string& got){
  std::cout<<(exp==got?"ok    ":"DIFF  ")<<what<<": expected "<<exp<<", actual "<<got<<"\n"; }
inline std::string yn(bool x){ return x?"yes":"no"; }
inline std::string N(long long x){ return std::to_string(x); }
struct Env{ std::vector<card> all=load_all_cards("cards.db"), deck=load_deck("cards.db","Red Green Starter"); };
#include <functional>
#include <set>
// Drives every decision until the stack is empty and a player has priority with nothing waiting.
// want(b, action) picks among the legal actions of a non-priority decision; otherwise yes to
// options, pay if possible, and the first listed action.
using Want=std::function<bool(const Battle&,const game_action&)>;
inline void settle(Battle& b,const Want& want=nullptr,bool yes=true){
  for(int i=0;i<300;i++){ auto d=current_decision(b); if(d.kind==decision_kind::finished) return;
    if(d.kind==decision_kind::priority){ if(b.priority.stack.empty()) return; if(!pass_priority(b,d.player)) return; continue; }
    if(d.kind==decision_kind::advance||d.kind==decision_kind::attackers||d.kind==decision_kind::blockers||d.kind==decision_kind::discard) return;
    auto l=legal_game_actions(b); if(l.empty()){ std::cout<<"  stuck at decision "<<(int)d.kind<<"\n"; ++failed; return; }
    const game_action* p=nullptr; if(want) for(auto&a:l) if(want(b,a)){ p=&a; break; }
    if(!p) for(auto&a:l){ if(auto*o=std::get_if<optional_action>(&a.payload)) if(o->accept==yes){p=&a;break;} if(auto*o=std::get_if<payment_action>(&a.payload)) if(o->pay==yes){p=&a;break;} }
    if(!p) for(auto&a:l){ if(auto*h=std::get_if<hand_choice_action>(&a.payload)) if(!p||h->object_ids.size()>std::get<hand_choice_action>(p->payload).object_ids.size()) p=&a; } if(!p) p=&l.front(); if(!apply_game_action(b,*p)){ ++failed; std::cout<<"  refused\n"; return; } } }
// Activates the first legal activation of `id` that names `t` (0: any), with this mana.
inline bool act_on(F& f,int p,int id,int t,mana_pool pool,int index=0){ engine_detail::grant_priority(f.b,p); f.b.players[p].mana=pool;
  for(auto&a:legal_game_actions(f.b)) if(auto*x=std::get_if<activate_action>(&a.payload)) if(x->object_id==id&&(!index||x->ability_index==index)&&(!t||(x->targets.size()&&(x->targets[0].permanent_id==t||x->targets[0].graveyard_id==t||(t<0&&x->targets[0].permanent_id==0&&x->targets[0].player_index==-1-t)||(x->targets[0].permanent_index>=0&&f.b.players[x->targets[0].player_index].battlefield[x->targets[0].permanent_index].id==t))))) return apply_game_action(f.b,a);
  return false; }
inline int nact(F& f,int p,int id,mana_pool pool){ engine_detail::grant_priority(f.b,p); f.b.players[p].mana=pool; int n=0; for(auto&a:legal_game_actions(f.b)){ if(auto*x=std::get_if<activate_action>(&a.payload)) n+=x->object_id==id; if(auto*x=std::get_if<mana_action>(&a.payload)) n+=x->object_id==id; } return n; }
inline Want targeting(int id){ return [id](const Battle& b,const game_action& a){ if(auto*t=std::get_if<trigger_action>(&a.payload)) for(auto&x:t->targets) if(x.permanent_id==id||x.graveyard_id==id||(x.permanent_index>=0&&b.players[x.player_index].battlefield[x.permanent_index].id==id)) return true; return false; }; }
inline int gyc(Battle&b,int p,const std::string&n){ int c=0; for(auto&x:b.players[p].graveyard) c+=x.source->card_name==n; return c; }
inline int libc(Battle&b,int p,const std::string&n){ int c=0; for(auto&x:b.players[p].library) c+=x.source->card_name==n; return c; }
inline int handc(Battle&b,int p,const std::string&n){ int c=0; for(auto&x:b.players[p].hand) c+=x.source->card_name==n; return c; }
inline int exc(Battle&b,const std::string&n){ int c=0; for(auto&x:b.exile) c+=x.source->card_name==n; return c; }
inline mana_pool rich(){ return pool_of(20,20,20,20,20,20); }
inline Want naming(std::string n){ return [n](const Battle&b,const game_action&a){ if(auto*x=std::get_if<replacement_action>(&a.payload)){ auto v=zone_choice_for(b,a.player); return v&&(size_t)x->choice<v->options.size()&&v->options[x->choice].source_name==n;} return false; }; }
