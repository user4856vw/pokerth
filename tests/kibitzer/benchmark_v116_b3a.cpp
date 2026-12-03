// B3a: public-state-only two independent P0 diagnostics.
#define KIBITZER_B3_NO_MAIN
#include "benchmark_v116_b3.cpp"
#undef KIBITZER_B3_NO_MAIN
namespace B3A {
using namespace FrequencyDiscovery;
static constexpr int blocks=8,boards=32,draws=192;
struct Count{int wins=0,ties=0;};
static std::vector<Count> showdown(int heroA,int heroB,int cls){
    std::vector<Count> out;out.reserve(1225*blocks);
    for(int a=0;a<52;++a)for(int b=a+1;b<52;++b){
        if(a==heroA||a==heroB||b==heroA||b==heroB)continue;
        std::array<int,48> rest{};int k=0;
        for(int x=0;x<52;++x)if(x!=a&&x!=b&&x!=heroA&&x!=heroB)rest[k++]=x;
        if(k!=48)throw std::runtime_error("deck");
        for(int block=0;block<blocks;++block){
            std::seed_seq seq{3500100000U,uint32_t(cls),uint32_t(a),uint32_t(b),uint32_t(block)};
            std::mt19937 rng(seq);Count count;
            for(int j=0;j<boards;++j){
                auto d=rest;
                for(int l=0;l<5;++l){std::uniform_int_distribution<int> u(l,47);std::swap(d[l],d[u(rng)]);}
                int h[7]={heroA,heroB,d[0],d[1],d[2],d[3],d[4]},o[7]={a,b,d[0],d[1],d[2],d[3],d[4]};
                auto hr=HandEvaluator::value(h),vr=HandEvaluator::value(o);
                count.wins+=hr>vr;count.ties+=hr==vr;
            }
            out.push_back(count);
        }
    }
    if(out.size()!=1225*blocks)throw std::runtime_error("coverage");
    return out;
}
static void shove(const Case& c,const std::vector<Count>& counts){
    const auto& t=c.x.t;
    if(!FactorialAB::steal(t.abPublic(),c.x.baseline))throw std::runtime_error("scope");
    int v=t.bbi;
    const int S=std::min(t.p[0].cash,t.p[v].cash+t.p[v].set-t.p[0].set);
    if(S<=t.price(0)||t.minRaise(0)>t.p[0].cash)throw std::runtime_error("not effective raise");
    if(t.pot()!=t.bb+t.bb/2||t.p[0].set!=t.bb/2||t.p[v].set!=t.bb)
        throw std::runtime_error("unexpected ledger");
    const int V=S+t.p[0].set-t.p[v].set,P=t.pot(),total=P+S+V;
    if(V<=0||V>t.p[v].cash)throw std::runtime_error("cover mismatch");
    int first=(0-t.dealer+10)%10,other=(v-t.dealer+10)%10;
    if(!first)first=10;if(!other)other=10;
    const int tie=total/2+(total%2&&first<other)-S;
    // Concavity of min means each block statistic has expectation
    // <= the true per-holding adversarial payoff. Independent blocks,
    // enumerate every holding. Reuse board samples across geometries.
    // Bonferroni does not require independence ACROSS geometry tests.
    long double sum=0,call=0,plugin=0;int adverse=0;
    for(int i=0;i<1225;++i){
        long double holding=0;
        for(int j=0;j<blocks;++j){
            auto q=counts.at(i*blocks+j);
            const long double x=(long double)(1LL*q.wins*(total-S)+1LL*q.ties*tie-1LL*(boards-q.wins-q.ties)*S)/boards;
            sum+=std::min<long double>(P,x);holding+=x;
        }
        holding/=blocks;call+=holding;plugin+=std::min<long double>(P,holding);
        adverse+=holding<P;
    }
    const int n=1225*blocks;
    const double mean=double(sum/n)/t.bb;
    const double radius=double(S+P)/t.bb*std::sqrt(std::log(1014.0/.01)/(2*n));
    auto r=t;auto b0=r.hero(3500000000U+2U*c.id),b1=r.hero(3500000001U+2U*c.id);
    std::cout<<"SHOVE,"<<c.id<<','<<(b0.action==Action::Fold&&b1.action==Action::Fold)<<','<<S<<','<<V<<','<<P<<','<<n<<','<<std::setprecision(17)<<mean<<','<<radius<<','<<mean-radius<<','<<double(plugin/1225)/t.bb<<','<<double(call/1225)/t.bb<<','<<adverse<<'\n';
}
static void minraise(std::vector<Case>& cs,int g){
    // Full class classification; probability-free selection on rank only.
    std::vector<std::pair<unsigned,int>> eligible;
    for(int i=0;i<int(cs.size());++i){
        auto t=cs[i].x.t;
        auto d0=t.hero(3510000000U+2U*cs[i].id),d1=t.hero(3510000001U+2U*cs[i].id);
        bool fold=d0.action==Action::Fold&&d1.action==Action::Fold;
        std::cout<<"CLASS,"<<cs[i].id<<','<<fold<<'\n';
        if(fold)eligible.push_back({KibitzerEmpirical::preflopRank(cs[i].x.a,cs[i].x.b),i});
    }
    std::sort(eligible.begin(),eligible.end());
    if(eligible.size()<12)throw std::runtime_error("too few folds");
    for(int q=0;q<3;++q){
        int lo=q*eligible.size()/3,hi=(q+1)*eligible.size()/3;
        std::vector<int> ids;for(int k=lo;k<hi;++k)ids.push_back(eligible[k].second);
        std::mt19937 select(3510100000U+g*3+q);std::shuffle(ids.begin(),ids.end(),select);
        const int count=std::min(4,int(ids.size()));
        for(int k=0;k<count;++k){
            const auto& c=cs[ids[k]];const auto& t=c.x.t;
            const Decision d{Action::Raise,t.minRaise(0),true,"B3a minimum raise"};
            if(!FactorialAB::steal(t.abPublic(),c.x.baseline)||t.alive()!=2||!t.canRaise(0)||d.amount>t.p[0].cash)
                throw std::runtime_error("replication scope");
            std::cout<<"SELECT,"<<c.id<<','<<q<<','<<hi-lo<<','<<count<<'\n';
            Sampler sampler(c.x,0);
            for(int j=0;j<draws;++j){
                const auto seed=3520000000U+1000U*c.id+uint32_t(j);
                std::mt19937 rng(seed);Table t=c.x.t;int attempts=0;
                if(!sampler.fill(t,rng,attempts))throw std::runtime_error("unsupported");
                for(int m:{0,7,8}){
                    const double ev=B3::replay(t,d,seed,m);
                    if(!std::isfinite(ev)||ev<-double(t.p[0].cash)/t.bb-1e-10||ev>double(t.pot()+t.p[t.bbi].cash)/t.bb+1e-10)throw std::runtime_error("payoff bounds");
                    std::cout<<"REPLAY,"<<c.id<<','<<j<<','<<m<<','<<d.amount<<','<<std::setprecision(17)<<ev<<'\n';
                }
            }
        }
    }
}
}
int main(int argc,char** argv){
    if(argc!=4)return 2;
    HandEvaluator::init();std::ifstream in(argv[2]);if(!in)throw std::runtime_error("plan");
    int shard=std::stoi(argv[3]);if(shard<0||shard>=6)return 2;
    std::string mode=argv[1],line;std::vector<FrequencyDiscovery::Case> cs;
    std::map<int,std::vector<FrequencyDiscovery::Case>> groups;
    while(std::getline(in,line)){
        auto c=FrequencyDiscovery::read(line);
        if(mode=="shove"){
            int cls=c.id%169;if(cls%6==shard)groups[cls].push_back(std::move(c));
        }else if(mode=="minraise"){
            if(c.id/169==shard)cs.push_back(std::move(c));
        }else return 2;
    }
    if(mode=="shove"){
        if(groups.size()!=(shard==0?29U:28U))throw std::runtime_error("class count");
        for(const auto& [cls,g]:groups){
            if(g.size()!=6)throw std::runtime_error("geometry count");
            const auto counts=B3A::showdown(g[0].x.a,g[0].x.b,cls);
            for(const auto& c:g){
                if(c.x.a!=g[0].x.a||c.x.b!=g[0].x.b)throw std::runtime_error("class mismatch");
                B3A::shove(c,counts);
            }
        }
    }else{
        if(cs.size()!=169)throw std::runtime_error("class coverage");
        B3A::minraise(cs,shard);
    }
    std::cerr<<"B3A COMPLETE "<<mode<<" "<<shard<<"\n";
}
