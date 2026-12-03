#pragma once
// Research numerical kernel. Log probabilities, no strategic thresholds.
#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <limits>
#include <stdexcept>
#include <vector>
namespace RiverLikelihood {
constexpr double impossible=-std::numeric_limits<double>::infinity();
inline double add(double a,double b){
    if(a==impossible)return b;
    if(b==impossible)return a;
    if(a<b)std::swap(a,b);
    return a+std::log1p(std::exp(b-a));
}
inline double logp(double p){
    if(!std::isfinite(p)||p<0||p>1)throw std::runtime_error("invalid probability");
    return p==0?impossible:std::log(p);
}
inline double sum(const std::vector<double>& x){
    double s=impossible;for(double a:x)s=add(s,a);return s;
}
inline double difference(double a,double b){
    if(b==impossible)return a;
    if(!(a>b))return impossible;
    return a+std::log(-std::expm1(b-a));
}
// Distribution of S=sum(X_i), X in {0,1,2}. AI4 HU river share=S/(2N).
// Recurrence from P'(z)G(z)=n P(z)G'(z), where G=p0+p1*z+p2*z*z.
// Use recurrence only from each endpoint to the midpoint: both terms
// nonnegative there. Two-point/point supports handled without cancellation.
struct ScoreDistribution{
    int n;std::vector<double> pmf,cdf,survival;
    explicit ScoreDistribution(std::array<std::uint64_t,3> counts,int draws):n(draws){
        if(n<1)throw std::runtime_error("invalid draw count");
        const auto total=counts[0]+counts[1]+counts[2];
        if(!total)throw std::runtime_error("empty distribution");
        std::array<double,3> p{};
        std::vector<int> active;
        for(int i=0;i<3;++i)if(counts[i]){
            p[i]=std::log(double(counts[i])/double(total));active.push_back(i);
        }else p[i]=impossible;
        pmf.assign(2*n+1,impossible);
        if(active.size()==1)pmf[n*active[0]]=0;
        else if(active.size()==2){
            const int a=active[0],b=active[1];
            double v=n*p[a];
            for(int j=0;j<=n;++j){
                pmf[n*a+j*(b-a)]=v;
                if(j<n)v+=std::log(double(n-j))-std::log(double(j+1))+p[b]-p[a];
            }
        }else{
            auto half=[&](bool reverse){
                const double l=p[reverse?2:0],t=p[1],w=p[reverse?0:2];
                double prev2=impossible,prev=n*l;
                if(!reverse)pmf[0]=prev;else pmf[2*n]=prev;
                for(int k=1;k<=n;++k){
                    double x=prev+t+std::log(double(n-k+1));
                    double y=prev2==impossible?impossible:prev2+w+std::log(double(2*n-k+2));
                    double q=add(x,y)-l-std::log(double(k));
                    const int index=reverse?2*n-k:k;
                    if(reverse&&k==n){
                        if(std::abs(pmf[index]-q)>1e-7)throw std::runtime_error("midpoint recurrence mismatch");
                    }else pmf[index]=q;
                    prev2=prev;prev=q;
                }
            };
            half(false);half(true);
        }
        const double z=sum(pmf);
        if(!std::isfinite(z)||std::abs(z)>1e-7)throw std::runtime_error("score probability mass mismatch");
        for(double& v:pmf)if(v!=impossible)v-=z;
        cdf.resize(pmf.size());survival.resize(pmf.size());
        double s=impossible;
        for(int k=0;k<=2*n;++k){s=add(s,pmf[k]);cdf[k]=s;}
        s=impossible;
        for(int k=2*n;k>=0;--k){s=add(s,pmf[k]);survival[k]=s;}
    }
    // Inclusive interval. Use whichever cumulative subtraction is better
    // conditioned; if cancellation destroys it, sum the log coefficients.
    double interval(int a,int b)const{
        a=std::max(a,0);b=std::min(b,2*n);
        if(a>b)return impossible;
        if(a==0&&b==2*n)return 0;
        const double l=cdf[b],lb=a?cdf[a-1]:impossible;
        const double r=survival[a],rb=b<2*n?survival[b+1]:impossible;
        const double left=difference(l,lb),right=difference(r,rb);
        const double dl=lb==impossible?impossible:lb-l,dr=rb==impossible?impossible:rb-r;
        // Numerical conditioning only (not a probability cutoff).
        if(left!=impossible&&dl<-.01&&dl<=dr)return left;
        if(right!=impossible&&dr<-.01)return right;
        if(left!=impossible&&dl<-.01)return left;
        double s=impossible;for(int k=a;k<=b;++k)s=add(s,pmf[k]);return s;
    }
};
}
