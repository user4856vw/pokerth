#pragma once
#include <array>
#include <vector>
#include <QString>
#include <QVariantMap>
namespace HistoricalLive {
struct Seat { int id,button,cash,committed; bool active,folded; };
struct Action { int seat,street,action,paid,potBefore,highestBefore,committedBefore,stackBefore,players; };
struct Snapshot {
 int hole[2]{-1,-1};
 std::vector<int> board;
 int street=0,bb=0,pot=0,price=0,high=0,hero=0;
 bool journalValid=false,canRaise=false;
 std::vector<Seat> seats;
 std::vector<Action> actions;
};
QVariantMap lookup(const Snapshot& snapshot);
}
