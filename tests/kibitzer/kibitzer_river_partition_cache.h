#pragma once
#include "kibitzer_river_log_likelihood.h"
#include <list>
#include <map>
#include <tuple>
namespace RiverLikelihood {
using Counts=std::array<std::uint64_t,3>;
// Numerical cache only. Fixed maximum entry count, LRU; eviction cannot
// change any likelihood. Store log masses of intervals, never full arrays.
// One temporary exact distribution on a miss. Full arrays retained only
// by the independent reference in the regression harness.
class PartitionCache{
    using Key=std::tuple<Counts,int,std::vector<int>>;
    struct Entry{std::vector<double> mass;std::list<Key>::iterator order;};
    std::list<Key> lru;
    std::map<Key,Entry> entries;
    std::size_t capacity_;
public:
    std::uint64_t hits=0,misses=0,evictions=0;
    explicit PartitionCache(std::size_t capacity):capacity_(capacity){}
    PartitionCache(const PartitionCache&)=delete;
    PartitionCache& operator=(const PartitionCache&)=delete;
    std::size_t size()const{return entries.size();}
    std::size_t capacity()const{return capacity_;}
    std::size_t scalarCount()const{
        std::size_t n=0;for(const auto& [key,v]:entries)n+=v.mass.size();return n;
    }
    std::vector<double> partition(Counts c,int n,const std::vector<int>& cuts){
        if(n<1||cuts.size()<2||cuts.front()!=0||cuts.back()!=2*n+1||
           std::adjacent_find(cuts.begin(),cuts.end(),std::greater_equal<int>())!=cuts.end())
            throw std::invalid_argument("invalid partition");
        Key key{c,n,cuts};
        if(auto it=entries.find(key);it!=entries.end()){
            ++hits;lru.splice(lru.begin(),lru,it->second.order);return it->second.mass;
        }
        ++misses;
        ScoreDistribution d(c,n);
        std::vector<double> mass;mass.reserve(cuts.size()-1);
        for(std::size_t i=1;i<cuts.size();++i)mass.push_back(d.interval(cuts[i-1],cuts[i]-1));
        if(std::abs(sum(mass))>1e-7)throw std::runtime_error("partition normalization");
        if(capacity_){
            if(entries.size()==capacity_){
                entries.erase(lru.back());lru.pop_back();++evictions;
            }
            lru.push_front(key);entries.emplace(std::move(key),Entry{mass,lru.begin()});
        }
        return mass;
    }
};
}
