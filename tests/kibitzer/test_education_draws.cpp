#include "kibitzer_board_analysis.h"
#include <cassert>
#include <cmath>
#include <iostream>

using namespace KibitzerBoard;
static void check(int a,int b,const Board& board,int n){
    DrawBreakdown d;
    auto ordinary=analyze(a,b,board,n);
    auto audit=analyze(a,b,board,n,&d);
    assert(ordinary.valid==audit.valid);
    assert(ordinary.privateHand==audit.privateHand);
    assert(ordinary.madeCategory==audit.madeCategory);
    assert(ordinary.nominalDrawOuts==audit.nominalDrawOuts);
    assert(ordinary.unbeatableDrawOuts==audit.unbeatableDrawOuts);
    assert(ordinary.currentAhead==audit.currentAhead);
    assert(ordinary.currentTie==audit.currentTie);
    assert(ordinary.drawOut==audit.drawOut);
    assert(ordinary.drawOutEquity==audit.drawOutEquity);
    int outs=0,unbeatable=0;
    for(int c=0;c<52;++c){
        int w=d.wins[c],t=d.ties[c],l=d.losses[c];
        assert(w>=0&&t>=0&&l>=0);
        if(!audit.drawOut[c]){assert(w+t+l==0);continue;}
        ++outs;unbeatable+=l==0;
        assert(n==3||n==4);
        const int unseen=52-2-n-1;
        assert(w+t+l==unseen*(unseen-1)/2);
        assert(audit.drawOutEquity[c]==(w+0.5*t)/(w+t+l));
        assert(!(mask(a,b,board,n)&(1ULL<<c)));
    }
    assert(outs==audit.nominalDrawOuts);
    assert(unbeatable==audit.unbeatableDrawOuts);
}
int main(){
    // A-heart J-heart on K-heart 8-club 4-heart 2-spade.
    // The hearts of ranks 8 and 2 pair the board, allowing full houses.
    const Board b{{24,45,15,26,0}};
    DrawBreakdown d;
    auto turn=analyze(25,22,b,4,&d);
    assert(turn.valid&&turn.nominalDrawOuts==9&&turn.unbeatableDrawOuts==7);
    assert(d.losses[19]>0&&d.losses[13]>0);
    for(int c=13;c<26;++c)
        if(c!=25&&c!=22&&c!=24&&c!=15){
            assert(turn.drawOut[c]);
            assert((d.losses[c]>0)==(c==19||c==13));
        }
    check(25,22,b,3);check(25,22,b,4);check(25,22,b,5);
    // Original Qc Jh on Ts Tc 7d Kd: all eight draws can be beaten.
    const Board dirty{{34,47,5,11,37}};
    auto t=analyze(49,22,dirty,4,&d);
    assert(t.nominalDrawOuts==8&&t.unbeatableDrawOuts==0);
    check(49,22,dirty,3);check(49,22,dirty,4);check(49,22,dirty,5);
    // Reusing a detail object for invalid / complete boards never leaks prior counts.
    assert(!analyze(25,25,b,4,&d).valid);
    for(int c=0;c<52;++c)assert(d.wins[c]+d.ties[c]+d.losses[c]==0);
    check(25,25,b,4);check(25,22,b,0);
    check(25,22,Board{{24,45,25,-1,-1}},3);
    std::cout<<"EDUCATION_DRAW_AUDIT_PASS\n";
}
