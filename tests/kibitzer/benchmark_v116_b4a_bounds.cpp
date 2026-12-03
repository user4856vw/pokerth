// Independent board blocks, all opponent holdings, integer lower bounds.
#include "handevaluator.h"
#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <iostream>
#include <random>
#include <stdexcept>
#include <string>
namespace {
constexpr int blocks=8,boards=32,n=1225*blocks,K0=4,K1=80;
constexpr int rho=28,scale=1000;
static_assert(1LL*n*boards*1000*100<INT64_MAX);
void hand(int id,int a,int b,int replicate){
    std::array<int64_t,K1+1> sum{};
    int holdings=0;
    for(int x=0;x<52;++x)for(int y=x+1;y<52;++y){
        if(x==a||x==b||y==a||y==b)continue;
        std::array<int,48> rest{};int p=0;
        for(int z=0;z<52;++z)if(z!=a&&z!=b&&z!=x&&z!=y)rest.at(p++)=z;
        if(p!=48)throw std::runtime_error("deck");
        ++holdings;
        for(int block=0;block<blocks;++block){
            std::seed_seq seq{3600100000U,uint32_t(replicate),uint32_t(id),uint32_t(x),uint32_t(y),uint32_t(block)};
            std::mt19937 rng(seq);int w=0,t=0;
            for(int j=0;j<boards;++j){
                auto d=rest;
                for(int l=0;l<5;++l){std::uniform_int_distribution<int> u(l,47);std::swap(d[l],d[u(rng)]);}
                int h[7]={a,b,d[0],d[1],d[2],d[3],d[4]},o[7]={x,y,d[0],d[1],d[2],d[3],d[4]};
                const auto hr=HandEvaluator::value(h),vr=HandEvaluator::value(o);
                w+=hr>vr;t+=hr==vr;
            }
            if(w+t>boards)throw std::runtime_error("count");
            for(int k=K0;k<=K1;++k){
                // S=k/8 BB, P=1.5 BB. W=1+S, tie=.5, L=-S.
                const int raw=w*(k+8)+4*t-(boards-w-t)*k;
                sum[k]+=std::min(12*boards,raw);
            }
        }
    }
    if(holdings!=1225)throw std::runtime_error("holdings");
    for(int k=K0;k<=K1;++k){
        // Exact conservative rational Hoeffding radius 0.028*(S+1.5).
        const int64_t lower=scale*sum[k]-1LL*rho*(k+12)*boards*n;
        std::cout<<id<<','<<a<<','<<b<<','<<replicate<<','<<k<<','<<n<<','<<sum[k]<<','<<lower<<'\n';
    }
}
}
int main(int argc,char** argv){
    if(argc!=2)return 2;
    const int shard=std::stoi(argv[1]);if(shard<0||shard>=6)return 2;
    // 169*77*2 endpoints, total one-sided error <= .01.
    if(2.0*n*std::pow(rho/double(scale),2)<std::log(169.0*77*2/.01))
        throw std::runtime_error("invalid simultaneous bound");
    HandEvaluator::init();int id=0;
    for(int hi=0;hi<13;++hi)for(int lo=0;lo<=hi;++lo)
        for(bool suited:{true,false}){
            if(hi==lo&&suited)continue;
            if(id%6==shard)for(int replicate=0;replicate<2;++replicate)
                hand(id,hi,lo+(suited?0:13),replicate);
            ++id;
        }
    if(id!=169)throw std::runtime_error("class count");
}
