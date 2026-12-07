#include "fixture.h"
#include <QCoreApplication>
#include <QJsonDocument>
#include <QJsonObject>
#include <fstream>
#include <iostream>
int main(int argc,char** argv){
 QCoreApplication app(argc,argv);if(argc!=2)return 1;
 std::ifstream input(argv[1]);std::string line;int n=0;
 while(std::getline(input,line)){
  auto v=FixtureJson::parse(line);auto x=fixture(v.at("input"));
  auto result=historicalLiveObservations(x);
  if(result.value("status").toString()!="observations"||
     result.value("matching_decisions").toInt()!=int(v.at("matches").size())||
     result.contains("probabilities")){
   std::cerr<<QJsonDocument::fromVariant(result).toJson().constData();return 2;
  }
  auto state=result.value("current_state").toMap();
  auto hole=state.value("hole").toList();
  if(hole.size()!=2||hole[0].toString().toStdString()!=v.at("state").at("hole")[0].get<std::string>()||
      hole[1].toString().toStdString()!=v.at("state").at("hole")[1].get<std::string>())return 3;
  x.seats.pop_back();result=historicalLiveObservations(x);
  if(result.value("status").toString()!="unsupported_scope"||result.contains("examples"))return 4;
  ++n;
 }
 if(n!=48)return 5;
 std::cout<<"48 Qt resource-backed live decisions, 48 scope rejections passed\n";
 return 0;
}
