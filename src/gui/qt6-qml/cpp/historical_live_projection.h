#pragma once
#include "historical_live.h"
#include "game_defs.h"
#include <nlohmann/json.hpp>
#include <algorithm>
#include <array>
#include <limits>
#include <set>
#include <stdexcept>
namespace HistoricalLive {
using Json=nlohmann::json;
inline void require(bool b,const char* why){if(!b)throw std::runtime_error(why);}
inline std::string card(int code){require(code>=0&&code<52,"invalid card");return std::string(1,"23456789TJQKA"[code%13])+"dhsc"[code/13];}
// Replay the published actions in chronological order. Six seated
// participants are mandatory; no inferred positions or missing transactions.
inline Json project(const Snapshot& s){
 require(s.journalValid&&s.bb>0&&s.bb%2==0&&s.street>=0&&s.street<4&&s.hero==0,"invalid public context");
 require(s.board.size()==size_t(s.street?2+s.street:0)&&s.actions.size()<=512,"invalid public chronology");
 std::set<int> seenCards{s.hole[0],s.hole[1]};require(seenCards.size()==2,"duplicate hole");
 for(int c:s.board)require(seenCards.insert(c).second,"duplicate board");
 Json hole=Json::array({card(s.hole[0]),card(s.hole[1])}),board=Json::array();for(int c:s.board)board.push_back(card(c));
 std::array<const Seat*,10> seats{};std::vector<int> ring;int dealer=-1,sb=-1,bb=-1;
 for(const auto& p:s.seats){
  require(p.id>=0&&p.id<10&&!seats[p.id]&&p.cash>=0&&p.committed>=0,"invalid seat");seats[p.id]=&p;
  if(!p.active){require(!p.cash&&!p.committed,"inactive seat has chips");continue;}
  ring.push_back(p.id);require(p.cash>0,"all-in/side-pot context");
  if(p.button==BUTTON_DEALER){require(dealer<0,"duplicate dealer");dealer=p.id;}
  if(p.button==BUTTON_SMALL_BLIND){require(sb<0,"duplicate SB");sb=p.id;}
  if(p.button==BUTTON_BIG_BLIND){require(bb<0,"duplicate BB");bb=p.id;}
 }
 require(ring.size()==6&&dealer>=0&&sb>=0&&bb>=0&&seats[0]&&seats[0]->active&&!seats[0]->folded,"unsupported table");
 std::sort(ring.begin(),ring.end(),[&](int a,int b){return (a-dealer+10)%10<(b-dealer+10)%10;});
 require(ring[0]==dealer&&ring[1]==sb&&ring[2]==bb,"blind ring mismatch");
 const std::array<std::string,6> pos={"BTN","SB","BB","UTG","HJ","CO"};
 std::array<std::string,10> position{};for(size_t i=0;i<6;++i)position[ring[i]]=pos[i];
 std::array<long long,10> cash{},committed{},spent{};
 std::array<bool,10> live{},pending{};
 for(int id:ring){cash[id]=seats[id]->cash;live[id]=true;pending[id]=true;}
 // Recover opening stack from current stack plus exactly recorded chips paid.
 // Independent pot and transaction checks reject missed/refunded payments.
 spent[sb]=s.bb/2;spent[bb]=s.bb;
 for(const auto& a:s.actions){require(a.seat>=0&&a.seat<10&&live[a.seat]&&a.paid>=0,"invalid ledger actor/payment");spent[a.seat]+=a.paid;require(spent[a.seat]<=std::numeric_limits<int>::max(),"payment overflow");}
 for(int id:ring)cash[id]+=spent[id];
 committed[sb]=s.bb/2;committed[bb]=s.bb;cash[sb]-=committed[sb];cash[bb]-=committed[bb];
 long long pot=3LL*s.bb/2,high=s.bb,increment=s.bb;
 int count=6,street=0;
 auto next=[&](int id){auto it=std::find(ring.begin(),ring.end(),id);require(it!=ring.end(),"actor missing");for(int k=1;k<=6;++k){int j=ring[(size_t(it-ring.begin())+k)%6];if(live[j]&&pending[j])return j;}return -1;};
 int actor=next(bb);Json prefix=Json::array();
 auto advance=[&](){
  require(actor==-1&&street<s.street&&count>=2,"incomplete street");
  ++street;Json cards=Json::array();if(street==1){for(int i=0;i<3;++i)cards.push_back(board.at(i));}
  else cards.push_back(board.at(street+1));prefix.push_back(Json::array({"board",cards}));
  committed.fill(0);high=0;increment=s.bb;for(int id:ring)pending[id]=live[id];actor=next(dealer);
 };
 for(const auto& a:s.actions){
  while(street<a.street)advance();
  require(a.street==street&&actor>=0&&actor==a.seat&&live[actor]&&a.players==count&&a.potBefore==pot&&a.highestBefore==high&&a.committedBefore==committed[actor]&&a.stackBefore==cash[actor],"public ledger mismatch");
  auto owed=high-committed[actor];std::string kind;
  require(a.paid<cash[actor],"all-in transaction");
  switch(a.action){
   case PLAYER_ACTION_FOLD:require(a.paid==0,"fold payment");kind="fold";live[actor]=false;--count;break;
   case PLAYER_ACTION_CHECK:require(!owed&&!a.paid,"check payment");kind="check";break;
   case PLAYER_ACTION_CALL:require(owed>0&&a.paid==owed,"call payment");kind="call";break;
   case PLAYER_ACTION_BET:case PLAYER_ACTION_RAISE:{
    auto increase=committed[actor]+a.paid-high;
    require(increase>=increment&&((high==0)==(a.action==PLAYER_ACTION_BET)),"bet/raise payment");
    kind=high?"raise":"bet";high+=increase;increment=increase;
    for(int id:ring)pending[id]=live[id];break;}
   default:throw std::runtime_error("unsupported action");
  }
  pending[actor]=false;cash[actor]-=a.paid;committed[actor]+=a.paid;pot+=a.paid;
  prefix.push_back(Json::array({position[actor],kind,double(a.paid)/s.bb}));actor=next(actor);
 }
 while(street<s.street)advance();
 require(actor==s.hero&&count>=2&&pot==s.pot&&high==s.high&&s.price==high-committed[s.hero]&&cash[s.hero]>s.price,"current decision mismatch");
 Json opponents=Json::array();
 for(int id:ring){
  require(cash[id]==seats[id]->cash&&committed[id]==seats[id]->committed&&live[id]==!seats[id]->folded,"current seat mismatch");
  if(id!=s.hero&&live[id])opponents.push_back({{"position",position[id]},{"behind_bb",double(cash[id])/s.bb},{"street_committed_bb",double(committed[id])/s.bb},{"effective_behind_bb",double(std::min(cash[id],cash[s.hero]))/s.bb}});
 }
 return {{"street",std::array<std::string,4>{"preflop","flop","turn","river"}[s.street]},{"position",position[s.hero]},{"hole",hole},{"board",board},{"active_count",count},{"pot_committed_bb",double(pot)/s.bb},{"call_bb",double(s.price)/s.bb},{"behind_bb",double(cash[s.hero])/s.bb},{"opponents",opponents},{"public_prefix",prefix},{"legal_mask",Json::array({true,true,s.canRaise})}};
}
}
