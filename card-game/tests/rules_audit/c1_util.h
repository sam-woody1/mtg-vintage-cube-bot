#include "monarch.h"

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
  int fld(int pl,const std::string&n){for(auto&c:all)if(c.card_name==n&&c.is_face){int id=b.players[pl].battlefield[put_on_battlefield(b,pl,c)].id;return id;}return field(pl,n);}
  // advance to player's step, keeping hands under control
  void to(int pl,turn_step s){for(int i=0;i<200&&!(b.active_player==pl&&b.step==s);++i)advance_one(b);}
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
template<class T,class U> void EQ(const std::string&w,T got,U want){bool ok=(got==want);(ok?okc:badc)++;std::cout<<(ok?"  ok   ":"  BAD  ")<<w<<": expected "<<want<<", actual "<<got<<"\n";}
inline std::string zones_of(F&f,const std::string&n){std::string r;for(int p=0;p<2;++p){auto z=[&](auto&v,const char*c){for(auto&x:v)if(x.source->card_name==n)r+=std::string(c)+std::to_string(p)+" ";};
 z(f.p(p).hand,"hand");z(f.p(p).library,"lib");z(f.p(p).graveyard,"gy");z(f.p(p).battlefield,"bf");}
 for(auto&x:f.b.exile)if(x.source->card_name==n)r+="exile"+std::to_string(x.identity.owner)+" ";
 for(auto&e:f.b.priority.stack)if(e.source->card_name==n)r+=(e.kind==stack_entry_kind::spell?"stack ":"stackab ");return r;}
static void drain(F&f,int n=14,bool v=true){for(int i=0;i<n;i++){auto d=current_decision(f.b);if(d.kind==decision_kind::finished)break;if(d.kind==decision_kind::priority){if(!f.stk())break;f.one();continue;}auto l=f.L();if(l.empty())break;if(v)std::cout<<"    dec "<<(int)d.kind<<" p"<<d.player<<": "<<format_game_action(l[0])<<" ("<<l.size()<<")\n";apply_game_action(f.b,l[0]);}}
static void fil(F&f,int p,int n){for(int i=0;i<n;i++)put_on_library_top(f.b,p,f.get("Forest"));}
static bool trig(F&f,int id){return f.pick(" "+std::to_string(id)+" ");}
static void bf(F&f){for(int p=0;p<2;p++)for(auto&x:f.p(p).battlefield)std::cout<<"   p"<<p<<" "<<x.source->card_name<<" "<<f.pw(x.id)<<"/"<<f.to(x.id)<<(x.tapped?" T":"")<<"\n";std::cout<<"   exile "<<f.b.exile.size()<<" stack "<<f.stk()<<" step "<<(int)f.b.step<<"\n";}
