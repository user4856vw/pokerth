/*****************************************************************************
 * PokerTH - The open source texas holdem engine                             *
 * Copyright (C) 2006-2012 Felix Hammer, Florian Thauer, Lothar May          *
 *                                                                           *
 * This program is free software: you can redistribute it and/or modify      *
 * it under the terms of the GNU Affero General Public License as            *
 * published by the Free Software Foundation, either version 3 of the        *
 * License, or (at your option) any later version.                           *
 *                                                                           *
 * This program is distributed in the hope that it will be useful,           *
 * but WITHOUT ANY WARRANTY; without even the implied warranty of            *
 * MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the             *
 * GNU Affero General Public License for more details.                       *
 *                                                                           *
 * You should have received a copy of the GNU Affero General Public License  *
 * along with this program.  If not, see <http://www.gnu.org/licenses/>.     *
 *                                                                           *
 *                                                                           *
 * Additional permission under GNU AGPL version 3 section 7                  *
 *                                                                           *
 * If you modify this program, or any covered work, by linking or            *
 * combining it with the OpenSSL project's OpenSSL library (or a             *
 * modified version of that library), containing parts covered by the        *
 * terms of the OpenSSL or SSLeay licenses, the authors of PokerTH           *
 * (Felix Hammer, Florian Thauer, Lothar May) grant you additional           *
 * permission to convey the resulting work.                                  *
 * Corresponding Source for a non-source form of such a combination          *
 * shall include the source code for the parts of OpenSSL used as well       *
 * as that of the covered work.                                              *
 *****************************************************************************/

#include "handinterface.h"
#include <limits>

HandInterface::~HandInterface()
{
}



// Snapshot only public fields. A malformed capture is rejected by the
// transaction journal, never replaced with an inferred amount.
PublicBetAction HandInterface::capturePublicBetAction(const PlayerInterface& player) const
{
    PublicBetAction a;
    a.seat=player.getMyID();
    a.street=static_cast<int>(getCurrentRound());
    a.committedBefore=player.getMySet();
    a.stackBefore=player.getMyCash();
    a.potBefore=-1;
    const auto board=getBoard();
    const auto bero=getCurrentBeRo();
    const auto seats=getSeatsList();
    if(!board||!bero||!seats)return a;
    a.highestBefore=bero->getHighestSet();
    long long pot=board->getPot();
    for(const auto& p:*seats){
        pot+=p->getMySet();
        if(p->getMyActiveStatus()&&p->getMyAction()!=PLAYER_ACTION_FOLD)++a.players;
    }
    if(pot>=0&&pot<=std::numeric_limits<int>::max())a.potBefore=static_cast<int>(pot);
    return a;
}

void HandInterface::recordExecutedPublicBetAction(
    const PublicBetAction& before,const PlayerInterface& player)
{
    if(before.seat!=player.getMyID()||before.street!=static_cast<int>(getCurrentRound())){
        publicDecisionJournal_.invalidate();
        return;
    }
    publicDecisionJournal_.append(before,static_cast<int>(player.getMyAction()),
        player.getMySet(),player.getMyCash());
}
