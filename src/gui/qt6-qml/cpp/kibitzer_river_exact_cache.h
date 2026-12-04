// Extracted without arithmetic or model changes from the V11.6 optimized
// river tree in frozen research commit 7f1e69b3bac19f26b249e1d82e9e0bd02a126c0e.
// This layer contains only public board data and hypothetical holdings.
// No simulator, deck, RNG, Qt or real opponent information crosses it.
#pragma once
#include "kibitzer_empirical_model.h"
#include "holecardsrange.h"
#include <stdexcept>
#include <map>
#include <numeric>

namespace KibitzerRiverExact {
using KibitzerBoard::Board;
using KibitzerOpponent::Observation;
struct Ranked {int a,b;unsigned value;uint64_t mask;};
struct RankIndex {
    std::vector<unsigned> all;
    std::array<std::vector<unsigned>,52> byCard;
    std::array<std::array<bool,52>,52> included{};
    void add(const Ranked& c){
        all.push_back(c.value);byCard[c.a].push_back(c.value);byCard[c.b].push_back(c.value);
        included[c.a][c.b]=included[c.b][c.a]=true;
    }
    void sort(){std::sort(all.begin(),all.end());for(auto& x:byCard)std::sort(x.begin(),x.end());}
    // Inclusion-exclusion removes the hypothetical villain's own cards,
    // NEVER the actual hero hole cards. Count ties with both blockers.
    double equity(const Ranked& c)const{
        auto less=[&](const auto& x){return int(std::lower_bound(x.begin(),x.end(),c.value)-x.begin());};
        auto le=[&](const auto& x){return int(std::upper_bound(x.begin(),x.end(),c.value)-x.begin());};
        int both=included[c.a][c.b]?1:0;
        int n=int(all.size())-int(byCard[c.a].size())-int(byCard[c.b].size())+both;
        int w=less(all)-less(byCard[c.a])-less(byCard[c.b]);
        int e=le(all)-le(byCard[c.a])-le(byCard[c.b])+both-w;
        if(!n)return -1;
        if(w<0||e<0||w+e>n)throw std::runtime_error("rank index error");
        return (w+.5*e)/n;
    }
};
struct BoardCache{
    std::vector<Ranked> all;
    RankIndex uniform,raised,limped;
    // All possible board-compatible pairs, not conditioned on actual hero.
    // Rank once per street. Stable order equals original pair enumeration
    // followed by the empirical model's stable_sort.
    std::array<std::vector<unsigned>,4> scores;
    std::array<std::vector<size_t>,4> ordered;
    std::array<std::array<size_t,52>,52> pairIndex{};
    mutable std::map<std::vector<int>,std::vector<double>> posteriorCache;
    mutable long long posteriorHits=0,posteriorMisses=0;
    explicit BoardCache(const Board& b){
        // Exactly the two AI4 unknown-VPIP chart strings.
        static const HoleCardsRange r("44+, A8s+, KTs+, QTs+, JTs, ATo+, KJo+, QJo");
        static const HoleCardsRange l("22+, A2s+, K5s+, Q7s+, J7s+, T7s+, 96s+, 86s+, 75s+, 64s+, 54s, A2o+, K8o+, Q9o+, J9o+, T9o, 98o");
        for(int a=0;a<52;++a)for(int c=a+1;c<52;++c)if(KibitzerBoard::valid(a,c,b,5)){
            Ranked x{a,c,KibitzerBoard::value(a,c,b,5),(1ULL<<a)|(1ULL<<c)};
            all.push_back(x);uniform.add(x);if(r.contains(a,c))raised.add(x);if(l.contains(a,c))limped.add(x);
        }
        if(all.size()!=1081)throw std::runtime_error("invalid public river");
        uniform.sort();raised.sort();limped.sort();
        for(size_t i=0;i<all.size();++i){
            const auto& c=all[i];pairIndex[c.a][c.b]=pairIndex[c.b][c.a]=i;
            scores[0].push_back(KibitzerEmpirical::preflopRank(c.a,c.b));
            scores[1].push_back(KibitzerBoard::value(c.a,c.b,b,3));
            scores[2].push_back(KibitzerBoard::value(c.a,c.b,b,4));
            scores[3].push_back(c.value);
        }
        for(int street=0;street<4;++street){
            auto& o=ordered[street];o.resize(all.size());std::iota(o.begin(),o.end(),size_t{0});
            std::stable_sort(o.begin(),o.end(),[&](size_t a,size_t b){return scores[street][a]<scores[street][b];});
        }
    }
    // Same likelihood family and marginal rate as the existing posterior.
    // The full journal is reduced to its sufficient event sequence:
    // street, training context, aggression/continuation. No bet-size
    // information is removed that the inherited model actually used.
    double stress(const Ranked& c,int model,const std::vector<Observation>& hist,int bb)const{
        struct Event{int street;double q;};
        std::vector<Event> events;std::vector<int> key{model};
        bool previous=false;
        for(const auto& x:hist){
            if(x.seat!=0||x.street<0||x.street>3)continue;
            const bool ag=KibitzerOpponent::aggression(x),cont=(x.action==3||x.action==6)&&!ag;
            const int context=KibitzerEmpirical::context(x,bb,previous);
            if(x.street==0&&ag)previous=true;
            if(context<0||(!ag&&!cont)||(!ag&&context==0))continue;
            const auto z=KibitzerEmpirical::training[static_cast<size_t>(context)];
            const auto f=ag?KibitzerEmpirical::rate(z.raises,z.raiseOpportunities):KibitzerEmpirical::rate(z.continues,z.opportunities);
            if(!f.valid||f.hi>=1)continue;
            key.push_back(x.street);key.push_back(context);key.push_back(ag?1:0);
            events.push_back({x.street,f.hi});
        }
        auto it=posteriorCache.find(key);
        if(it==posteriorCache.end())it=posteriorCache.emplace(key,std::vector<double>(all.size(),-1.)).first;
        double& saved=it->second[pairIndex[c.a][c.b]];
        if(saved>=0){++posteriorHits;return saved;}
        ++posteriorMisses;
        std::vector<double> weights(all.size());
        for(size_t i=0;i<all.size();++i)if(!(all[i].mask&c.mask))weights[i]=1;
        auto normalize=[&](){
            double total=0;for(double w:weights)total+=w;
            if(!std::isfinite(total)||total<=0)throw std::runtime_error("empty cached posterior");
            for(double& w:weights)w/=total;
        };
        normalize();
        for(auto event:events){
            // Preserve the original select() normalization, tie integration,
            // floating-point summation order and likelihood formulas.
            normalize();const double q=event.q;
            if(q==1)continue;
            const auto& order=ordered[event.street];const auto& rank=scores[event.street];
            double low=0;
            for(size_t i=0;i<order.size();){
                size_t j=i+1;while(j<order.size()&&rank[order[j]]==rank[order[i]])++j;
                double mass=0;for(size_t k=i;k<j;++k)mass+=weights[order[k]];
                const double high=std::min(1.0,low+mass);
                const double selected=model==4?std::max(0.0,high-std::max(low,1-q)):
                    q*(std::pow(high,1/q)-std::pow(low,1/q));
                const double likelihood=mass>0?std::clamp(selected/mass,0.0,1.0):0.0;
                for(size_t k=i;k<j;++k)weights[order[k]]*=likelihood;
                low=high;i=j;
            }
            normalize();
        }
        double mass=0,share=0;
        for(size_t i=0;i<all.size();++i){
            mass+=weights[i];share+=weights[i]*(c.value>all[i].value?1.:c.value==all[i].value?.5:0.);
        }
        if(mass<=0)throw std::runtime_error("empty cached response posterior");
        saved=share/mass;
        if(!std::isfinite(saved)||saved<0||saved>1)throw std::runtime_error("invalid cached response equity");
        return saved;
    }
    double native(const Ranked& c,int pot,int bb)const{
        double q=(pot>6LL*bb?raised:limped).equity(c);
        return q<0?uniform.equity(c):q; // original empty-range fallback
    }
    // Brute-force oracle for every board-compatible hypothetical holding
    // and both fixed range charts. Not included in solver timing.
    void verify()const{
        for(auto& c:all)for(auto index:{&uniform,&raised,&limped}){
            int n=0,w=0,e=0;
            for(auto& z:all)if(!(z.mask&c.mask)&&index->included[z.a][z.b]){
                ++n;w+=z.value<c.value;e+=z.value==c.value;
            }
            double expected=n?(w+.5*e)/n:-1;
            if(std::abs(index->equity(c)-expected)>1e-12)throw std::runtime_error("rank index oracle mismatch");
        }
    }
};

} // namespace KibitzerRiverExact
