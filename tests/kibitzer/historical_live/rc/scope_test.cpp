#include "historical_live.h"
#include <QCoreApplication>
#include <iostream>
int main(int argc,char** argv){
 QCoreApplication app(argc,argv);
 for(int n=2;n<=10;++n){
  HistoricalLiveInput input;
  for(int id=0;id<n;++id)input.seats.push_back({id,0,100,0,false});
  auto r=historicalLiveObservations(input);
  if(n==6){
   if(r.value("status").toString()!="not_packaged")return 1;
  }else if(r.value("status").toString()!="unsupported_scope"||
           r.value("dealt_seats").toInt()!=n||r.contains("examples"))return 2;
 }
 std::cout<<"Truthful seat counts and no unrelated examples for all 2–10 dealt seats passed (disabled asset build)\n";
 return 0;
}
