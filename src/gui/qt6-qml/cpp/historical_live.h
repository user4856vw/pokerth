#pragma once
#include <QVariantMap>
#include "public_bet_journal.h"
#include <array>
#include <vector>
// PublicSnapshot is compiled only when the optional historical index is
// enabled. The boundary never accepts Game, Player, or hidden cards.
struct HistoricalLiveInput {
 struct Seat { int id,button,cash,committed; bool folded; };
 int bb=0,street=-1,hero=-1,pot=-1,price=-1,highest=-1;
 bool raiseLegal=false,journalValid=false;
 std::array<int,2> hole{{-1,-1}};
 std::vector<int> board;
 std::vector<Seat> seats;
 std::vector<PublicBetAction> actions;
};
QVariantMap historicalLiveObservations(const HistoricalLiveInput& input);
