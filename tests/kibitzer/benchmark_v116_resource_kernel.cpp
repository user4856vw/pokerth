// Standalone host/Android numerical microbenchmark; no Qt, no GUI/phone claim.
#include "kibitzer_river_partition_cache.h"
#include "kibitzer_calibration_grid.h"
#include <chrono>
#include <fstream>
#include <iomanip>
#include <iostream>
#include <map>
#include <string>
#include <sys/resource.h>
#include <time.h>
using Clock=std::chrono::steady_clock;
using RiverLikelihood::Counts;
using RiverLikelihood::ScoreDistribution;
using RiverLikelihood::PartitionCache;
using RiverLikelihood::impossible;
using CalibrationGrid::Grid;
using CalibrationGrid::Vec;
static double ms(Clock::time_point a){return std::chrono::duration<double,std::milli>(Clock::now()-a).count();}
static double cpuMs(){
    timespec t{};if(clock_gettime(CLOCK_PROCESS_CPUTIME_ID,&t))throw std::runtime_error("cpu clock");
    return t.tv_sec*1000.+t.tv_nsec/1000000.;
}
static long rssKiB(){rusage r{};if(getrusage(RUSAGE_SELF,&r))throw std::runtime_error("rusage");return r.ru_maxrss;}
static void equal(double a,double b,double tol=1e-7){
    if(a==impossible||b==impossible){if(a!=b)throw std::runtime_error("support mismatch");}
    else if(!std::isfinite(a)||!std::isfinite(b)||std::abs(a-b)>tol)throw std::runtime_error("numerical mismatch");
}
static Counts counts(int i){
    if(i==0)return {1,0,1};
    if(i==1)return {0,1,0};
    if(i==2)return {1,1,1000000000};
    return {std::uint64_t(1+(i*371)%1000),std::uint64_t(1+(i*53)%73),std::uint64_t(1+(i*719)%1000)};
}
static std::vector<int> cuts(int i,int n=4000){
    // Diagnostic distinct public price thresholds. Fixed test workloads,
    // not strategic constants. 0 and 2n+1 are exact score endpoints.
    return {0,n/2,n+(i%2?n/3:n/4),19*n/10+1,2*n+1};
}
static void verifyCache(){
    for(std::size_t cap:{0,1,8,64}){
        PartitionCache cache(cap);
        for(int j=0;j<3;++j)for(int i=0;i<32;++i){
            const auto c=counts(i);const auto cut=cuts(j+i);
            const auto actual=cache.partition(c,4000,cut);
            ScoreDistribution reference(c,4000);
            for(std::size_t k=0;k<actual.size();++k)
                equal(actual[k],reference.interval(cut[k],cut[k+1]-1));
            if(cache.size()>cap)throw std::runtime_error("cache budget exceeded");
        }
        if(cap==1&&cache.evictions==0)throw std::runtime_error("eviction untested");
    }
    PartitionCache hit(1);const auto a=hit.partition(counts(2),4000,cuts(0));
    const auto b=hit.partition(counts(2),4000,cuts(0));
    if(a!=b||hit.hits!=1||hit.misses!=1)throw std::runtime_error("cache hit mismatch");
}
static void oracle(const char* path){
    std::ifstream in(path);std::string tag;
    int cases=0,rows=0;double maxError=0.;
    while(in>>tag){
        if(tag!="CASE")throw std::runtime_error("bad fixture");
        int order,j,n;double mass;
        if(!(in>>order>>j>>mass>>n))throw std::runtime_error("bad fixture header");
        Grid g(order,j,mass);
        for(int i=0;i<n;++i){
            Vec l{},w{};double evidence,h,s;
            if(!(in>>l[0]>>l[1]>>l[2]>>evidence>>w[0]>>w[1]>>w[2]>>h>>s))
                throw std::runtime_error("bad fixture row");
            if(!g.update(l))throw std::runtime_error("unexpected unsupported row");
            const auto v=g.weights();
            for(int k=0;k<3;++k){equal(v[k],w[k],1e-10);maxError=std::max(maxError,std::abs(v[k]-w[k]));}
            equal(g.logEvidence,evidence,1e-9);equal(g.hazardMean(),h,1e-10);equal(g.stationaryProbability(),s,1e-10);++rows;
            double gain;const Vec d{1,-2,3};auto count=g.observations;
            if(!g.gain(l,d,gain)||g.observations!=count)throw std::runtime_error("prediction mutated state");
        }
        ++cases;
    }
    if(cases!=5||rows!=480)throw std::runtime_error("incomplete oracle");
    Grid extreme(12,8,1.);
    for(int i=0;i<5000;++i)if(!extreme.update({1.,0.,0.}))throw std::runtime_error("lost support");
    if(!extreme.allFinite())throw std::runtime_error("log-domain support vanished");
    if(extreme.update({0,0,0})||!extreme.unsupported())throw std::runtime_error("unsupported not sticky");
    double v;
    if(extreme.gain({1,1,1},{1,1,1},v)||extreme.update({1,1,1}))
        throw std::runtime_error("unsupported evidence silently resumed");
    verifyCache();
    std::cout<<"ORACLE PASS cases "<<cases<<" rows "<<rows<<" max_weight_error "<<maxError<<"\n";
}
static void latency(const char* tag,std::vector<double> x){
    if(x.empty())return;
    std::sort(x.begin(),x.end());
    auto q=[&](double p){return x[std::min(x.size()-1,std::size_t(std::ceil(x.size()*p)-1))];};
    std::cout<<"LATENCY "<<tag<<" n "<<x.size()<<" p50_ms "<<q(.50)<<" p95_ms "<<q(.95)
        <<" p99_ms "<<q(.99)<<" max_ms "<<x.back()<<"\n";
}
static void cacheBench(bool compact){
    constexpr int unique=200,passes=6,n=4000;
    PartitionCache cache(1024);
    std::map<Counts,ScoreDistribution> full;
    std::vector<double> cold,warm;
    long double checksum=0;std::uint64_t zeros=0;
    const auto start=Clock::now();const auto cpu=cpuMs();
    for(int pass=0;pass<passes;++pass)for(int i=0;i<unique;++i){
        const auto c=counts(i);const auto cut=cuts(pass%2);
        const auto a=Clock::now();std::vector<double> v;
        if(compact)v=cache.partition(c,n,cut);
        else{
            const auto& d=full.try_emplace(c,c,n).first->second;
            for(std::size_t k=1;k<cut.size();++k)v.push_back(d.interval(cut[k-1],cut[k]-1));
        }
        // Both policies have seen all (counts,partition) requests after
        // pass 1; cold/warm classification identical across policies.
        (pass<2?cold:warm).push_back(ms(a));
        for(double z:v)if(z==impossible)++zeros;else checksum+=z;
    }
    const double wall=ms(start),cpuElapsed=cpuMs()-cpu;
    std::cout<<"CACHE "<<(compact?"compact":"full")<<" requests "<<unique*passes
        <<" retained "<<(compact?cache.size():full.size())
        <<" scalar_count "<<(compact?cache.scalarCount():full.size()*3*(2*n+1))
        <<" hits "<<cache.hits<<" misses "<<cache.misses<<" evictions "<<cache.evictions
        <<" checksum "<<double(checksum)<<" structural_zeros "<<zeros
        <<" wall_ms "<<wall<<" cpu_ms "<<cpuElapsed<<" peak_rss_kib "<<rssKiB()<<"\n";
    latency("cold",cold);latency("warm",warm);
}
static void gridBench(){
    Grid g(12,8,.5);constexpr int n=20000;
    const Vec L[]={{.56,.2,.5},{.067,.106,1./6},{.1155,.18775,1./6},{.2575,.50625,1./6}};
    std::vector<double> lat;lat.reserve(n);
    const auto start=Clock::now();const double cpu=cpuMs();double checksum=0.;
    for(int i=0;i<n;++i){
        const auto a=Clock::now();double gain;
        if(!g.update(L[(i*13+i/11)%4])||!g.gain(L[i%4],{1,-1,.1},gain))
            throw std::runtime_error("calibration workload failure");
        checksum+=gain;lat.push_back(ms(a));
    }
    const double wall=ms(start),cpuElapsed=cpuMs()-cpu;
    std::cout<<"GRID observations "<<n<<" states "<<g.states()<<" payload_bytes "<<g.payloadBytes()
        <<" checksum "<<checksum<<" log_evidence "<<g.logEvidence
        <<" wall_ms "<<wall<<" cpu_ms "<<cpuElapsed<<" peak_rss_kib "<<rssKiB()<<"\n";
    latency("update_and_predict",lat);
}
int main(int argc,char** argv){
    std::cout<<std::setprecision(17);
    if(argc==3&&std::string(argv[1])=="oracle"){oracle(argv[2]);return 0;}
    if(argc!=2)return 2;
    const std::string mode=argv[1];
    if(mode=="full")cacheBench(false);
    else if(mode=="compact")cacheBench(true);
    else if(mode=="grid")gridBench();
    else return 2;
}
