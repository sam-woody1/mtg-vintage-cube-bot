#include "c5_basics.h"
#include "mana_abilities.h"
#include "continuous_effects.h"
#include "library_search.h"
#include "library_look.h"
#include "optional_choice.h"
#include "casting_permissions.h"
#include "spell_copies.h"
#include "event_choice.h"
#include "color_choice.h"
#include "static_abilities.h"
#include "triggers.h"
#include "sagas.h"
#include <functional>
#include <map>
#include <set>
using namespace std;
static int bad=0,good=0;
#define EX(what,expected,actual) do{ auto ex_=(expected); auto ac_=(actual); if(ex_==ac_){++good; cout<<"ok   "<<what<<": "<<ac_<<"\n";} else {++bad; cout<<"DIFF "<<what<<": expected "<<ex_<<" actual "<<ac_<<"\n";} }while(0)
struct env{ Battle b; const vector<card>&all; bool trace=false;
 env(const vector<card>&d,const vector<card>&a):b(started_battle(d)),all(a){advance_to(b,turn_step::main1);for(auto&p:b.players){p.mana={};p.battlefield.clear();p.hand.clear();p.graveyard.clear();}}
 card get(const string&n){return find_card(all,n);}
 int field(int p,const string&n){return b.players[p].battlefield[put_on_battlefield(b,p,get(n))].id;}
 int hand(int p,const string&n){return b.players[p].hand[put_in_hand(b,p,get(n))].id;}
 int grave(int p,const string&n){return add_to_graveyard(b,p,get(n));}
 int top(int p,const string&n){return put_on_library_top(b,p,get(n));}
 bool act(int p,action_payload x){return apply_game_action(b,{p,std::move(x)});}
 void give(int p){ if(priority_player(b)==1-p) pass_priority(b,1-p); }
 int first(int p,const string&n){for(auto&x:b.players[p].battlefield)if(x.source->card_name==n)return x.id;return 0;}
 int count(int p,const string&n){int c=0;for(auto&x:b.players[p].battlefield)c+=x.source->card_name==n;return c;}
 int gy(int p,const string&n){int c=0;for(auto&x:b.players[p].graveyard)c+=x.source->card_name==n;return c;}
 permanent*o(int id){return find_permanent(b,id);}
 int hs(int p){return (int)b.players[p].hand.size();}
 // Drives: yes = answer to may questions; stops at something else than passing with an empty stack
 function<optional<game_action>(const vector<game_action>&)> pick;
 bool yes=true;
 void settle(int max=60){ for(int i=0;i<max;++i){ if(b.step==turn_step::game_over)return; auto d=current_decision(b);
   if(d.kind==decision_kind::priority){ if(b.priority.stack.empty()&&trigger_choice_player(b)<0)return; pass_priority(b,d.player); continue; }
   auto acts=legal_game_actions(b); if(trace){cout<<"   decision "<<(int)d.kind<<" p"<<d.player<<" n="<<acts.size()<<"\n";} 
   if(pick){auto r=pick(acts); if(r){ if(!apply_game_action(b,*r))cout<<"   refused pick\n"; continue;}}
   if(d.kind==decision_kind::optional_choice){auto v=optional_choice_for(b,d.player); if(v->cast_object_id==0||!yes){choose_optional(b,d.player,v->request_id,yes);continue;} bool done=false; for(auto&a:acts)if(holds_alternative<permitted_cast_action>(a.payload)){apply_game_action(b,a);done=true;break;} if(!done)choose_optional(b,d.player,v->request_id,false);continue;}
   if(acts.empty()){cout<<"   no legal actions, decision "<<(int)d.kind<<"\n";return;}
   // prefer an action that targets something / last of list
   apply_game_action(b,acts.back()); } }
 string field_names(int p){string s;for(auto&x:b.players[p].battlefield){s+=x.source->card_name+(x.tapped?"(T)":"")+(x.source->token?"*":"")+", ";}return s;}
};
inline target at(int id){target t;t.permanent_id=id;return t;}
inline target pl(int i){target t;t.player_index=i;return t;}
inline target ing(int id){target t;t.graveyard_id=id;return t;}
inline target stk(int id){target t{-1,-1};t.stack_id=id;return t;}
