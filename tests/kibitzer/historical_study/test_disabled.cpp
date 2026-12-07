#include "historical_cash_study.h"
#include <QCoreApplication>
int main(int argc,char** argv){
 QCoreApplication app(argc,argv);
 return HistoricalCashStudy::recordedCase(0).value("status").toString()=="not_packaged"?0:1;
}
