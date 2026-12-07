#pragma once
#include "historical_live.h"
#include <nlohmann/json.hpp>
using FixtureJson=nlohmann::json;
inline HistoricalLiveInput fixture(const FixtureJson& j){
 HistoricalLiveInput x;
 x.bb=j.at("bb");x.street=j.at("street");x.hero=j.at("hero");
 x.pot=j.at("pot");x.price=j.at("price");x.highest=j.at("highest");
 x.raiseLegal=j.at("raiseLegal");x.journalValid=j.at("journalValid");
 x.hole=j.at("hole").get<std::array<int,2>>();x.board=j.at("board").get<std::vector<int>>();
 for(auto& s:j.at("seats"))
  x.seats.push_back({s.at("id"),s.at("button"),s.at("cash"),s.at("committed"),s.at("folded")});
 for(auto& a:j.at("actions")){
  PublicBetAction p;
  p.seat=a.at("seat");p.street=a.at("street");p.action=a.at("action");p.paid=a.at("paid");p.potBefore=a.at("potBefore");
  p.highestBefore=a.at("highestBefore");p.committedBefore=a.at("committedBefore");p.stackBefore=a.at("stackBefore");p.players=a.at("players");
  x.actions.push_back(p);
 }
 return x;
}
