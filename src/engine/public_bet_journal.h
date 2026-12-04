// Public betting transactions for Release 12. Independent of Qt,
// players' private cards, bot internals and training history.
#pragma once
#include "game_defs.h"
#include <vector>
#include <limits>

struct PublicBetAction {
    int seat=0, street=0, action=0, paid=0, potBefore=0;
    int highestBefore=0, committedBefore=0, stackBefore=0, players=0;
};

// One journal per HandInterface. Inputs come from public engine fields
// immediately before and after the authoritative action transaction.
// A corrupt transaction permanently invalidates the new journal for
// this hand. An independent replay is still needed to establish that
// no transaction was omitted or recorded out of turn.
class PublicDecisionJournal {
public:
    bool valid()const{return valid_;}
    const std::vector<PublicBetAction>& actions()const{return actions_;}
    void invalidate(){valid_=false;}
    bool append(PublicBetAction before,int executed,int committedAfter,int cashAfter){
        if(!valid_)return false;
        const auto reject=[&](){invalidate();return false;};
        if(before.seat<0||before.seat>=MAX_NUMBER_OF_PLAYERS||
           before.street<GAME_STATE_PREFLOP||before.street>GAME_STATE_RIVER||
           before.players<2||before.players>MAX_NUMBER_OF_PLAYERS||
           before.highestBefore<0||before.committedBefore<0||
           before.committedBefore>before.highestBefore||
           before.stackBefore<=0||before.potBefore<before.committedBefore||
           committedAfter<before.committedBefore||cashAfter<0||
           cashAfter>before.stackBefore)return reject();
        const int paid=before.stackBefore-cashAfter;
        if(paid!=committedAfter-before.committedBefore||
           paid>std::numeric_limits<int>::max()-before.potBefore)return reject();
        const int owed=before.highestBefore-before.committedBefore;
        switch(executed){
        case PLAYER_ACTION_FOLD:
            if(paid)return reject();
            break;
        case PLAYER_ACTION_CHECK:
            if(paid||owed)return reject();
            break;
        case PLAYER_ACTION_CALL:
            if(owed<=0||paid!=owed||cashAfter<=0)return reject();
            break;
        case PLAYER_ACTION_BET:
            if(before.highestBefore!=0||paid<=0||cashAfter<=0)return reject();
            break;
        case PLAYER_ACTION_RAISE:
            if(before.highestBefore<=0||paid<=owed||cashAfter<=0)return reject();
            break;
        case PLAYER_ACTION_ALLIN:
            if(paid<=0||cashAfter!=0)return reject();
            break;
        default:return reject();
        }
        if(!actions_.empty()){
            const auto& last=actions_.back();
            if(before.street<last.street||
               (before.street==last.street&&before.seat==last.seat))
                return reject();
            // The total pot includes both swept and current street
            // commitments. Across street boundaries the engine may
            // normalize/refund unmatched bets: full replay checks that.
            if(before.street==last.street&&
               before.potBefore!=last.potBefore+last.paid)return reject();
        }
        before.action=executed;before.paid=paid;
        actions_.push_back(before);
        return true;
    }
private:
    bool valid_=true;
    std::vector<PublicBetAction> actions_;
};
