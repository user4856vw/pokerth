#pragma once
#include "kibitzer_river_log_likelihood.h"
#include <numeric>
namespace CalibrationGrid {
using Vec=std::array<double,3>;
using RiverLikelihood::impossible;
using RiverLikelihood::add;
using RiverLikelihood::logp;
static double dot(const Vec& a,const Vec& b){
    return a[0]*b[0]+a[1]*b[1]+a[2]*b[2];
}
inline double logsum(const double* begin,const double* end){
    const double m=*std::max_element(begin,end);
    if(m==impossible)return m;
    double z=0.;for(auto p=begin;p!=end;++p)z+=std::exp(*p-m);
    return m+std::log(z);
}
// Same finite quadrature as Python GridBayes, but log-domain banks.
// No unbounded observation journal, no random particles, no pruning.
class Grid{
    std::vector<Vec> nodes;
    std::vector<double> hazards,logH,logStay,banks,scratch,nodeLog;
    mutable bool cached=false;
    mutable Vec prediction{};
    bool unsupported_=false;
public:
    std::uint64_t observations=0;
    double logEvidence=0.;
    Grid(int order,int hazardNodes,double stationaryMass){
        if(order<1||hazardNodes<1||!std::isfinite(stationaryMass)||
           stationaryMass<0||stationaryMass>1)throw std::invalid_argument("invalid grid configuration");
        for(int i=0;i<order;++i)for(int j=0;j<order-i;++j){
            double a=(i+1./3)/order,b=(j+1./3)/order;
            nodes.push_back({a,b,1-a-b});
            if(i+j<order-1){
                a=(i+2./3)/order;b=(j+2./3)/order;nodes.push_back({a,b,1-a-b});
            }
        }
        if(nodes.size()!=std::size_t(order)*order)throw std::runtime_error("node count");
        std::vector<double> prior;
        if(stationaryMass>0){hazards.push_back(0);prior.push_back(stationaryMass);}
        if(stationaryMass<1)for(int j=0;j<hazardNodes;++j){
            hazards.push_back((1-std::cos(std::acos(-1.)*(j+.5)/hazardNodes))/2);
            prior.push_back((1-stationaryMass)/hazardNodes);
        }
        for(std::size_t j=0;j<hazards.size();++j){
            const double h=hazards[j];
            logH.push_back(logp(h));logStay.push_back(std::log1p(-h));
            for(std::size_t i=0;i<nodes.size();++i)banks.push_back(std::log(prior[j]/nodes.size()));
        }
        scratch.resize(banks.size());nodeLog.resize(nodes.size());
    }
    std::size_t states()const{return banks.size();}
    std::size_t payloadBytes()const{
        return nodes.capacity()*sizeof(Vec)+(hazards.capacity()+logH.capacity()+logStay.capacity()+
            banks.capacity()+scratch.capacity()+nodeLog.capacity())*sizeof(double);
    }
    bool unsupported()const{return unsupported_;}
    bool allFinite()const{
        return std::all_of(banks.begin(),banks.end(),[](double x){return std::isfinite(x);});
    }
    Vec weights()const{
        if(!cached){
            prediction={};
            for(std::size_t k=0;k<banks.size();++k){
                const auto& w=nodes[k%nodes.size()];const double p=std::exp(banks[k]);
                for(int i=0;i<3;++i)prediction[i]+=p*w[i];
            }
            const double z=prediction[0]+prediction[1]+prediction[2];
            if(!(z>0))throw std::runtime_error("prediction vanished");
            for(double& x:prediction)x/=z;
            cached=true;
        }
        return prediction;
    }
    double hazardMean()const{
        double v=0;
        for(std::size_t j=0;j<hazards.size();++j){
            const auto* b=banks.data()+j*nodes.size();
            v+=hazards[j]*std::exp(logsum(b,b+nodes.size()));
        }
        return v;
    }
    double stationaryProbability()const{
        if(hazards.front()!=0)return 0;
        return std::exp(logsum(banks.data(),banks.data()+nodes.size()));
    }
    bool update(const Vec& likelihood){
        if(unsupported_)return false;
        for(double x:likelihood)if(!std::isfinite(x)||x<0||x>1)throw std::invalid_argument("invalid likelihood");
        for(std::size_t i=0;i<nodes.size();++i)nodeLog[i]=std::log(dot(nodes[i],likelihood));
        for(std::size_t k=0;k<banks.size();++k)scratch[k]=banks[k]+nodeLog[k%nodes.size()];
        const double z=logsum(scratch.data(),scratch.data()+scratch.size());
        if(z==impossible){unsupported_=true;return false;}
        if(!std::isfinite(z))throw std::runtime_error("invalid predictive evidence");
        const double logNodes=std::log(double(nodes.size()));
        for(std::size_t j=0;j<hazards.size();++j){
            const std::size_t offset=j*nodes.size();
            const auto* b=scratch.data()+offset;
            const double reset=logH[j]+logsum(b,b+nodes.size())-z-logNodes;
            for(std::size_t i=0;i<nodes.size();++i)
                banks[offset+i]=add(logStay[j]+b[i]-z,reset);
        }
        ++observations;logEvidence+=z;cached=false;return true;
    }
    // Accept unscaled log marginal likelihoods without underflowing every
    // component at once. Scaling is exact in the posterior, and restored
    // in the cumulative evidence. Grid nodes are strictly interior.
    bool updateLog(const Vec& logLikelihood){
        if(unsupported_)return false;
        for(double x:logLikelihood)if(std::isnan(x)||x>1e-7)
            throw std::invalid_argument("invalid log marginal likelihood");
        const double m=*std::max_element(logLikelihood.begin(),logLikelihood.end());
        if(m==impossible){unsupported_=true;return false;}
        Vec l{};for(int i=0;i<3;++i)l[i]=std::exp(logLikelihood[i]-m);
        if(!update(l))return false;
        logEvidence+=m;return true;
    }
    // Normalized model-weighted EV of a current public prefix; no posterior
    // update here. Caller must only use previously completed observations.
    bool gain(const Vec& likelihood,const Vec& delta,double& result)const{
        if(unsupported_)return false;
        const auto w=weights();const double den=dot(w,likelihood);
        if(!(den>0))return false;
        result=(w[0]*likelihood[0]*delta[0]+w[1]*likelihood[1]*delta[1]+w[2]*likelihood[2]*delta[2])/den;
        return std::isfinite(result);
    }
};
}
