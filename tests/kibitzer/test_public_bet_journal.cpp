#include "public_bet_journal.h"
#include <cassert>
#include <iostream>

static PublicBetAction before(int seat,int street,int pot,int high,int set,int cash,int players=2){
    return {seat,street,0,0,pot,high,set,cash,players};
}
int main(){
    PublicDecisionJournal j;
    // HU initial SB raise, BB call, flop check/bet/raise/all-in-call.
    assert(j.append(before(0,0,30,20,10,990),PLAYER_ACTION_RAISE,40,960));
    assert(j.append(before(7,0,60,40,20,980),PLAYER_ACTION_CALL,40,960));
    assert(j.append(before(7,1,80,0,0,960),PLAYER_ACTION_CHECK,0,960));
    assert(j.append(before(0,1,80,0,0,960),PLAYER_ACTION_BET,20,940));
    assert(j.append(before(7,1,100,20,0,960),PLAYER_ACTION_RAISE,60,900));
    assert(j.append(before(0,1,160,60,20,940),PLAYER_ACTION_ALLIN,960,0));
    assert(j.append(before(7,1,1100,960,60,900),PLAYER_ACTION_ALLIN,960,0));
    assert(j.valid()&&j.actions().size()==7);
    assert(j.actions()[0].paid==30&&j.actions()[4].paid==60&&j.actions()[6].paid==900);
    // Mismatched cash/commitment, stale duplicate, illegal check and
    // incorrect pot must not silently become valid observations.
    auto bad=PublicDecisionJournal{};
    assert(!bad.append(before(0,0,30,20,10,990),PLAYER_ACTION_CALL,20,989));
    assert(!bad.valid()&&bad.actions().empty());
    assert(!bad.append(before(0,0,30,20,10,990),PLAYER_ACTION_CALL,20,980));
    bad=PublicDecisionJournal{};
    assert(bad.append(before(0,0,30,20,10,990),PLAYER_ACTION_CALL,20,980));
    assert(!bad.append(before(0,0,40,20,20,980),PLAYER_ACTION_CHECK,20,980));
    bad=PublicDecisionJournal{};
    assert(!bad.append(before(0,0,30,20,10,990),PLAYER_ACTION_CHECK,10,990));
    bad=PublicDecisionJournal{};
    assert(bad.append(before(0,0,30,20,10,990),PLAYER_ACTION_CALL,20,980));
    assert(!bad.append(before(7,0,30,20,20,980),PLAYER_ACTION_CHECK,20,980));
    bad=PublicDecisionJournal{};
    assert(bad.append(before(0,0,30,20,10,990),PLAYER_ACTION_FOLD,10,990));
    assert(bad.actions()[0].paid==0);
    // New HandInterface owns a fresh journal, not a global cache.
    PublicDecisionJournal next;assert(next.valid()&&next.actions().empty());
    std::cout<<"PUBLIC_EXECUTED_JOURNAL_PASS\n";
}
