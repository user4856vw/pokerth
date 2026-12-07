#include "historical_cash_study.h"
#include <QCoreApplication>
#include <QFile>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QVariantList>
#include <cmath>
#include <iostream>
#include <thread>
int main(int argc,char** argv){
 QCoreApplication app(argc,argv);
 if(argc!=2)return 1;
 QFile f(QString::fromLocal8Bit(argv[1]));if(!f.open(QIODevice::ReadOnly))return 2;
 auto expected=QJsonDocument::fromJson(f.readAll()).array();if(expected.size()!=32)return 3;
 int available=0,abstained=0;
 for(int i=0;i<32;++i){
  auto result=HistoricalCashStudy::recordedCase(i);
  auto got=QJsonObject::fromVariantMap(result);
  auto want=expected[i].toObject();
  if(got.value("status")=="available"){
   ++available;
   auto p=got.take("probabilities").toArray(),q=want.take("probabilities").toArray();
   if(p.size()!=3||q.size()!=3)return 4;
   for(int j=0;j<3;++j)if(std::abs(p[j].toDouble()-q[j].toDouble())>1e-12)return 5;
  }else if(got.value("status")=="insufficient_evidence")++abstained;
  else{std::cerr<<"Unexpected status at "<<i<<": "<<QJsonDocument(got).toJson().constData()<<'\n';return 6;}
  if(got!=want){std::cerr<<"Metadata mismatch at "<<i<<"\n"<<QJsonDocument(got).toJson().constData()<<"\n"<<QJsonDocument(want).toJson().constData();return 7;}
 }
 if(!available||!abstained)return 8;
 for(int i:{-1,32,2147483647})if(HistoricalCashStudy::recordedCase(i).value("status").toString()!="invalid_index")return 9;
 bool wrongThreadRejected=false;
 std::thread worker([&]{wrongThreadRejected=HistoricalCashStudy::recordedCase(0).value("status").toString()=="reference_unavailable";});worker.join();
 if(!wrongThreadRejected)return 10;
 std::cout<<"32 Qt resource/engine parity cases: "<<available<<" available, "<<abstained<<" abstained; 4 guard checks passed\n";
 return 0;
}
