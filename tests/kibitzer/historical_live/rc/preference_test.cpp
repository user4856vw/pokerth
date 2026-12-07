#include "../../../../src/gui/qt6-qml/cpp/historical/preference.h"
#include <QCoreApplication>
#include <QTemporaryDir>
#include <iostream>
int main(int argc,char** argv){
 QCoreApplication app(argc,argv); QTemporaryDir tmp;
 if(!tmp.isValid())return 1;
 auto file=tmp.filePath("trainer.ini");
 using namespace HistoricalPreference;
 { QSettings s(file,QSettings::IniFormat);
   if(read(s)!=undecided||permitsLookup(read(s))||save(s,0)||save(s,3))return 2;
   if(!save(s,retain))return 3;
 }
 { QSettings s(file,QSettings::IniFormat);
   if(read(s)!=retain||!permitsLookup(read(s))||!save(s,disable))return 4;
 }
 { QSettings s(file,QSettings::IniFormat);
   if(read(s)!=disable||permitsLookup(read(s))||!save(s,retain))return 5;
 }
 { QSettings s(file,QSettings::IniFormat);
   if(read(s)!=retain)return 6;
   s.setValue(key(),"invalid");s.sync();
   if(read(s)!=undecided||permitsLookup(read(s)))return 7;
   s.setValue(key(),99);s.sync();if(read(s)!=undecided)return 8;
 }
 std::cout<<"Production preference helper: unset, retain, restart, disable, restart, re-enable, invalid values passed\n";
 return 0;
}
