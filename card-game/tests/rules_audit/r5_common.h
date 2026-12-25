// Shared helpers of the r5 probes: act() performs a LEGAL action chosen by its printed text.
#include "test_support.h"
#include "abilities.h"
#include "casting_permissions.h"
#include "continuous_effects.h"
#include "optional_choice.h"
#include "triggers.h"
#include "static_abilities.h"
#include "protection.h"
#include "damage.h"
#include "cards.h"
#include <string>
#include <vector>
using namespace std;
static bool r5_ub=(cout<<unitbuf,true);
static int r5_ok=0, r5_bad=0;
#define EXPECT(c,what) do{ if(c){++r5_ok; cout<<"  ok    "<<what<<"\n";} else {++r5_bad; cout<<"  WRONG "<<what<<"\n";} }while(0)
#define EQ(a,e,what) do{ auto r5_a=(a); auto r5_e=(e); if((long long)r5_a==(long long)r5_e){++r5_ok; cout<<"  ok    "<<what<<" = "<<r5_a<<"\n";} else {++r5_bad; cout<<"  WRONG "<<what<<": expected "<<r5_e<<", actual "<<r5_a<<"\n";} }while(0)
static const vector<card>& ALL(){ static vector<card> a=load_all_cards("cards.db"); return a; }
static const vector<card>& DECK(){ static vector<card> d=load_deck("cards.db","Red Green Starter"); return d; }
static target at(int id){ target t; t.permanent_id=id; return t; }
static target ply(int i){ target t; t.player_index=i; return t; }
static target spell(int id){ target t; t.stack_id=id; return t; }
struct G : game_fixture {
    G(): game_fixture(DECK(), ALL()) { for(auto& p:b.players){p.hand.clear();} }
    const permanent* o(int id) const { return find_permanent(b,id); }
    int pw(int id){ return o(id)?current_power(b,*o(id)):-100; }
    int tf(int id){ return o(id)?current_toughness(b,*o(id)):-100; }
    bool kw(int id, keyword k){ return o(id)&&current_has_keyword(b,*o(id),k); }
    void mana(int p, mana_pool m){ b.players[p].mana=m; }
    void lots(int p){ b.players[p].mana=pool_of(20,20,20,20,20,20); }
    int hand(int p,const string& n){ int i=put_in_hand(b,p,get(n)); return b.players[p].hand[i].id; }
    int top(int p,const string& n){ return put_on_library_top(b,p,get(n)); }
    int gy(int p,const string& n){ return add_to_graveyard(b,p,get(n)); }
    string text(const game_action& a){ string t=format_game_action(a), r; for(size_t i=0;i<t.size();){ if(isdigit((unsigned char)t[i]) && (i==0||!isalnum((unsigned char)t[i-1]))){ size_t j=i; while(j<t.size()&&isdigit((unsigned char)t[j]))++j; int v=atoi(t.substr(i,j-i).c_str()); r+=t.substr(i,j-i); string n=v>5?nm(v):""; if(!n.empty()) r+="<"+n+">"; i=j; } else r+=t[i++]; } return r; }
    string nm(int id){ for(auto&p:b.players){ for(auto&c:p.battlefield) if(c.id==id) return c.source->card_name; for(auto*z:{&p.hand,&p.library,&p.graveyard}) for(auto&c:*z) if(c.id==id) return c.source->card_name; } for(auto&c:b.exile) if(c.id==id) return c.source->card_name; for(auto&c:b.priority.stack) if(c.id==id) return "stack"; return ""; }
    void dump(int p,const string& tag=""){ cout<<"  -- legal for "<<p<<" "<<tag<<"\n"; int n=0; for(auto& a:legal_game_actions(b,p)){ if(++n>60){cout<<"     ...\n";break;} cout<<"     "<<text(a)<<"\n";} }
    static bool has_all(const string& s, const vector<string>& w){ for(auto& x:w) if(s.find(x)==string::npos) return false; return true; }
    bool legal(int p, vector<string> w){ for(auto& a:legal_game_actions(b,p)) if(has_all(text(a),w)) return true; return false; }
    bool act(int p, vector<string> w){ for(auto& a:legal_game_actions(b,p)) if(has_all(text(a),w)) return apply_game_action(b,a); 
        cout<<"  (no legal action with:"; for(auto&x:w) cout<<" ["<<x<<"]"; cout<<")\n"; return false; }
    int who(){ return current_decision(b).player; }
    bool pass(){ int p=priority_player(b); return p>=0 && pass_priority(b,p); }
    bool prio(int p){ for(int i=0;i<2&&priority_player(b)!=p;++i) if(!pass()) return false; return priority_player(b)==p; }
    void settle(){ resolve_pending(b); }
    bool ingy(int p,int id){ for(auto&c:b.players[p].graveyard) if(c.id==id) return true; return false; }
    int zone(const string& n){ // count by zone code: 1 hand0 ...
        return 0; }
    int count_in(const vector<card_instance>& z,const string& n){ int k=0; for(auto&c:z) if(c.source->card_name==n) ++k; return k; }
    void to(turn_step s){ advance_to(b,s); }
    // the attack step with these attackers of the active player
    bool attack(vector<int> ids, vector<int> pw_ids={}){ advance_to(b,turn_step::declare_attackers); return apply_game_action(b,{b.active_player,attack_action{ids,pw_ids}}); }
    bool block(vector<block_choice> bl){ for(int i=0;i<30&&b.step!=turn_step::declare_blockers;++i){ resolve_pending(b); if(b.step==turn_step::declare_blockers)break; if(!pass_pair(b)) advance_step(b);} return apply_game_action(b,{1-b.active_player,block_action{bl}}); }
    // one default step: pass, no attack, no block, otherwise the first legal action
    bool step1(){ auto d=current_decision(b); auto acts=legal_game_actions(b); if(acts.empty()) return apply_game_action(b,{-1,advance_action{}});
        const game_action* pick=nullptr; for(auto&a:acts){ if(holds_alternative<pass_action>(a.payload)) pick=&a; if(auto*x=get_if<attack_action>(&a.payload); x&&x->attacker_ids.empty()&&!pick) pick=&a; if(auto*x=get_if<block_action>(&a.payload); x&&x->blocks.empty()&&!pick) pick=&a; if(auto*x=get_if<trigger_action>(&a.payload);x&&!pick){ } }
        if(!pick) pick=&acts[0]; (void)d; return apply_game_action(b,*pick); }
    bool pass_turn_to(int p){ int n=0; int t=b.turn_number; do { if(!step1()) {cout<<"  (stuck)\n"; dump(current_decision(b).player); return false;} } while(!(b.turn_number!=t && b.active_player==p && b.step==turn_step::main1) && b.step!=turn_step::game_over && ++n<600); return n<600; }
    bool go(turn_step s2){ int n=0; do { if(!step1()) return false; } while(b.step!=s2&&++n<300); return n<300; }
    // pass priority around until the stack is empty, first legal action for choices
    void run(){ for(int i=0;i<200&&(!b.priority.stack.empty()||trigger_choice_player(b)>=0||!legal_pass());++i) if(!step1()) break; }
    bool legal_pass(){ for(auto&a:legal_game_actions(b)) if(holds_alternative<pass_action>(a.payload)||holds_alternative<attack_action>(a.payload)||holds_alternative<block_action>(a.payload)) return true; return false; }
    // pass until player p has a legal action with this text, then take it
    bool until(int p, vector<string> w){ for(int i=0;i<30;++i){ if(legal(p,w)) return act(p,w); if(!step1()) break; } cout<<"  (never legal:"; for(auto&x:w) cout<<" ["<<x<<"]"; cout<<")\n"; return false; }
};
static int done(){ cout<<"SUMMARY ok "<<r5_ok<<" wrong "<<r5_bad<<" (CHECK failed "<<failed<<")\n"; return 0; }
