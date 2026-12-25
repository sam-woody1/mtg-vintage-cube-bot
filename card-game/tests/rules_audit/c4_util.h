#include "test_support.h"
#include "continuous_effects.h"
#include "static_abilities.h"
#include "protection.h"
#include "triggers.h"
#include <string>
#include <iostream>
#include <functional>
static target P(int p){target t;t.player_index=p;return t;}
static target O(int id){target t;t.permanent_id=id;return t;}
static target G(int id){target t;t.graveyard_id=id;return t;}
static target S(int id){target t;t.stack_id=id;return t;}
static target X(int id){target t;t.exile_id=id;return t;}
static int okc=0,badc=0;
static void EXP(const std::string&w,bool ok){(ok?okc:badc)++;std::cout<<(ok?"  ok   ":"  BAD  ")<<w<<"\n";}
struct F:game_fixture{
  using game_fixture::game_fixture;
  F(const std::vector<card>&d,const std::vector<card>&a):game_fixture(d,a){b.players[0].hand.clear();b.players[1].hand.clear();}
  permanent*o(int id){return find_permanent(b,id);}
  int pw(int id){return o(id)?current_power(b,*o(id)):-100;}
  int to(int id){return o(id)?current_toughness(b,*o(id)):-100;}
  bool kw(int id,keyword k){return o(id)&&current_has_keyword(b,*o(id),k);}
  bool ty(int id,card_type t){return o(id)&&current_has_type(b,*o(id),t);}
  Player&p(int i){return b.players[i];}
  int hs(int i){return (int)p(i).hand.size();}
  bool act(int pl,action_payload a){return apply_game_action(b,{pl,std::move(a)});}
  void prio(int pl){engine_detail::grant_priority(b,pl);}
  // give priority to pl by passing where possible
  bool cst(int pl,const std::string&n,mana_pool m,std::vector<target> t={},cost_choice c={}){
    int id=p(pl).hand[put_in_hand(b,pl,get(n))].id;p(pl).mana=m;return act(pl,play_action{id,t,c});}
  bool ab(int pl,int src,int i,std::vector<target> t={},mana_pool m={},activation_payment pay={}){p(pl).mana=m;return act(pl,activate_action{src,i,t,pay});}
  std::vector<game_action> L(){return legal_game_actions(b);}
  void show(const std::string&h=""){auto d=current_decision(b);std::cout<<"   ["<<h<<"] decision kind "<<(int)d.kind<<" player "<<d.player<<" step "<<(int)b.step<<"\n";int n=0;for(auto&a:L()){if(n++>25)break;std::cout<<"      "<<format_game_action(a)<<"\n";}}
  bool trg(int pl,std::vector<target> t={},std::vector<int> div={},std::vector<int> modes={},size_t i=0){return act(pl,trigger_action{i,t,div,modes});}
  bool pick(const std::string&s){for(auto&a:L())if(format_game_action(a).find(s)!=std::string::npos)return apply_game_action(b,a);return false;}
  bool nth(size_t i){auto l=L();return i<l.size()&&apply_game_action(b,l[i]);}
  void pass(){int pl=priority_player(b);if(pl>=0)pass_priority(b,pl);}
  // resolve top object only
  void one(){pass_pair(b);}
  void settle(){resolve_pending(b);}
  void clearhands(){p(0).hand.clear();p(1).hand.clear();}
  int stk(){return (int)b.priority.stack.size();}
  int topid(){return b.priority.stack.empty()?0:b.priority.stack.back().id;}
  bool attack(std::vector<int> ids,std::vector<int> pws={}){advance_to(b,turn_step::declare_attackers);return act(b.active_player,attack_action{ids,pws});}
};
#define MAIN(...) void probe(){std::cout<<std::unitbuf;const auto all=load_all_cards("cards.db");const auto deck=load_deck("cards.db","Red Green Starter");__VA_ARGS__ std::cout<<okc<<" ok, "<<badc<<" bad\n";}
