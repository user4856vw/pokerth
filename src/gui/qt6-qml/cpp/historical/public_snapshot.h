#pragma once
// No engine objects, future board, opponent cards or post-decision labels.
#include "public_bet_journal.h"
#include <nlohmann/json.hpp>
#include <algorithm>
#include <array>
#include <set>
#include <string>
#include <vector>
#include <stdexcept>
namespace HistoricalSnapshot {
using J=nlohmann::json;
struct Seat { int id,button,cash,committed; bool folded; };
struct Input {
 int bb=0,street=-1,hero=-1,pot=-1,price=-1,highest=-1;
 bool raiseLegal=false,journalValid=false;
 std::array<int,2> hole{{-1,-1}};
 std::vector<int> board;
 // Six seats at the start of this hand, in actual table order.
 std::vector<Seat> seats;
 std::vector<PublicBetAction> actions;
};
inline void require(bool ok,const char* why){if(!ok)throw std::runtime_error(why);}
inline std::string card(int code){
 require(code>=0&&code<52,"invalid card code");
 return std::string{ "23456789TJQKA"[code%13],"dhsc"[code/13] };
}
inline J build(const Input& in){
 require(in.seats.size()==6,"six dealt seats required");
 require(in.journalValid&&in.actions.size()<=500,"invalid executed-action journal");
 require(in.bb>0&&in.bb%2==0&&in.street>=0&&in.street<=3,"invalid street/blind");
 require(in.board.size()==size_t(in.street?in.street+2:0),"board visibility mismatch");
 require(in.pot>0&&in.price>=0&&in.highest>=0,"invalid live amounts");
 const std::array<std::string,6> names{{"SB","BB","UTG","HJ","CO","BTN"}};
 const std::array<std::string,4> streets{{"preflop","flop","turn","river"}};
 std::array<Seat,6> seats{};std::set<int> ids;
 int dealer=-1;
 for(int i=0;i<6;++i){
  auto& s=in.seats[i];require(s.id>=0&&ids.insert(s.id).second&&s.cash>0&&s.committed>=0,"invalid seat or all-in");
  if(s.button==1){require(dealer<0,"duplicate button");dealer=i;}
 }
 require(dealer>=0,"dead/absent button not supported");
 for(int i=0;i<6;++i)seats[i]=in.seats[(dealer+1+i)%6];
 require(seats[0].button==2&&seats[1].button==3&&seats[5].button==1,"blind position mismatch");
 for(int i=2;i<5;++i)require(seats[i].button!=1&&seats[i].button!=2&&seats[i].button!=3,"duplicate blind");
 auto position=[&](int id){for(int i=0;i<6;++i)if(seats[i].id==id)return i;throw std::runtime_error("unknown journal seat");};
 int hero=position(in.hero);
 require(!seats[hero].folded,"hero folded");
 std::array<long long,6> cash{},committed{};
 committed[0]=in.bb/2;committed[1]=in.bb;
 for(int i=0;i<6;++i)cash[i]=seats[i].cash+committed[i];
 // Reconstruct initial stacks from public paid chips, then validate EVERY
 // transaction against its independently captured pre-action fields.
 for(const auto& a:in.actions){require(a.paid>=0,"negative payment");cash[position(a.seat)]+=a.paid;}
 long long pot=static_cast<long long>(in.bb/2)+in.bb;
 cash[0]-=committed[0];cash[1]-=committed[1];
 std::array<bool,6> live{},pending{};live.fill(true);pending.fill(true);
 int actor=2,street=0;
 J prefix=J::array(),board=J::array(),hole=J::array();
 std::set<int> visible;
 for(int c:in.hole){require(visible.insert(c).second,"duplicate hole");hole.push_back(card(c));}
 for(int c:in.board){require(visible.insert(c).second,"duplicate board");board.push_back(card(c));}
 auto high=[&](){return *std::max_element(committed.begin(),committed.end());};
 auto next=[&](int from){for(int k=1;k<=6;++k){int i=(from+k)%6;if(live[i]&&pending[i])return i;}return -1;};
 auto advance=[&](){
  require(actor==-1&&street<in.street,"incomplete preceding betting round");
  for(int i=0;i<6;++i)if(live[i])require(committed[i]==high(),"unmatched bets");
  ++street;committed.fill(0);pending=live;actor=next(5);
  J event=J::array();
  if(street==1){for(int i=0;i<3;++i)event.push_back(board.at(i));}
  else event.push_back(board.at(street+1));
  prefix.push_back(J::array({"board",event}));
 };
 for(const auto& a:in.actions){
  require(a.street>=street&&a.street<=in.street,"journal street");
  while(street<a.street)advance();
  int p=position(a.seat);
  require(p==actor&&live[p]&&pending[p],"missing or out-of-turn transaction");
  require(a.potBefore==pot&&a.highestBefore==high()&&a.committedBefore==committed[p]&&
          a.stackBefore==cash[p]&&a.players==std::count(live.begin(),live.end(),true),"journal replay mismatch");
  long long owed=high()-committed[p];std::string action;
  require(a.paid<cash[p],"all-in comparison unsupported");
  switch(a.action){
   case PLAYER_ACTION_FOLD:require(a.paid==0,"fold payment");action="fold";live[p]=false;break;
   case PLAYER_ACTION_CHECK:require(a.paid==0&&owed==0,"check legality");action="check";break;
   case PLAYER_ACTION_CALL:require(owed>0&&a.paid==owed,"call legality");action="call";break;
   case PLAYER_ACTION_BET:require(high()==0&&a.paid>0,"bet legality");action="bet";pending=live;break;
   case PLAYER_ACTION_RAISE:require(high()>0&&a.paid>owed,"raise legality");action="raise";pending=live;break;
   default:throw std::runtime_error("all-in or unknown transaction");
  }
  committed[p]+=a.paid;cash[p]-=a.paid;pot+=a.paid;pending[p]=false;
  prefix.push_back(J::array({names[p],action,double(a.paid)/in.bb}));
  actor=next(p);
 }
 while(street<in.street)advance();
 require(actor==hero&&pot==in.pot&&high()==in.highest&&high()-committed[hero]==in.price,"live decision replay mismatch");
 J opponents=J::array();int n=0;
 for(int i=0;i<6;++i){
  require(cash[i]==seats[i].cash&&committed[i]==seats[i].committed&&live[i]!=seats[i].folded,"final public seat mismatch");
  if(live[i]){
   ++n;
   if(i!=hero)opponents.push_back({{"position",names[i]},{"behind_bb",double(cash[i])/in.bb},
    {"street_committed_bb",double(committed[i])/in.bb},{"effective_behind_bb",double(std::min(cash[hero],cash[i]))/in.bb}});
  }
 }
 require(n>=2,"no live opponent");
 return {{"street",streets[street]},{"position",names[hero]},{"hole",hole},{"board",board},
  {"active_count",n},{"pot_committed_bb",double(pot)/in.bb},{"call_bb",double(in.price)/in.bb},
  {"behind_bb",double(cash[hero])/in.bb},{"opponents",opponents},{"public_prefix",prefix},
  {"legal_mask",J::array({true,true,in.raiseLegal})}};
}
}
