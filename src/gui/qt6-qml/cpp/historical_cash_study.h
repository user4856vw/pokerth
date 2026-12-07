#pragma once
#include <QVariantMap>
namespace HistoricalCashStudy {
// No live Game, Player, opponent-card or arbitrary snapshot interface.
// The only input is the ordinal of a bundled historical decision.
QVariantMap recordedCase(int index);
}
