#include "historical_live.h"
#ifdef POKERTH_HISTORICAL_STUDY
#include <QCoreApplication>
#include <QCryptographicHash>
#include <QFile>
#include <QJsonDocument>
#include <QJsonObject>
#include <QTemporaryDir>
#include <QThread>
#include <memory>
#include "historical/reference_core.inc"
#include "historical/public_snapshot.h"
#include "historical/live_observations.inc"
namespace {
struct Asset {
 QTemporaryDir directory;
 std::unique_ptr<HistoricalObservations::Index> index;
 Asset(){
  using PokerHistorical::need;
  need(directory.isValid(),"private temporary directory");
  QFile source(QStringLiteral(":/historical/pluribus-live-observations.sqlite"));
  need(source.open(QIODevice::ReadOnly)&&source.size()>0&&source.size()<=100*1024*1024,"index asset");
  QFile target(directory.filePath(QStringLiteral("observations.sqlite")));
  need(target.open(QIODevice::WriteOnly|QIODevice::NewOnly),"index extraction");
  QCryptographicHash hash(QCryptographicHash::Sha256);
  qint64 count=0;
  while(!source.atEnd()){
   auto b=source.read(65536);need(!b.isEmpty()&&target.write(b)==b.size(),"short copy");hash.addData(b);count+=b.size();
  }
  need(count==source.size()&&target.flush()&&hash.result().toHex()==QByteArray(POKERTH_HISTORICAL_INDEX_SHA256),"index digest");
  target.close();need(target.setPermissions(QFileDevice::ReadOwner),"read-only database");
  auto path=QFile::encodeName(target.fileName());index=std::make_unique<HistoricalObservations::Index>(path.constData());
 }
};
}
#endif
QVariantMap historicalLiveObservations(const HistoricalLiveInput& input){
 const QString scope=QStringLiteral("Historical six-handed 100-BB cash-game observations against Pluribus; tournament applicability is unvalidated. Not advice, odds or EV.");
 auto unavailable=[&](const QString& status,const QString& message){return QVariantMap{{"status",status},{"message",message},{"scope",scope}};};
 if(input.seats.size()!=6){
  auto result=unavailable("unsupported_scope",QStringLiteral("This decision has %1 dealt seats. The corpus contains six-handed cash games; transfer between table sizes has not been validated.").arg(int(input.seats.size())));
  result["dealt_seats"]=int(input.seats.size());
  return result;
 }
#ifdef POKERTH_HISTORICAL_STUDY
 if(!QCoreApplication::instance()||QThread::currentThread()!=QCoreApplication::instance()->thread())return unavailable("unavailable","Historical service thread mismatch.");
 HistoricalSnapshot::Input x;
 x.bb=input.bb;x.street=input.street;x.hero=input.hero;x.pot=input.pot;x.price=input.price;x.highest=input.highest;
 x.raiseLegal=input.raiseLegal;x.journalValid=input.journalValid;x.hole=input.hole;x.board=input.board;x.actions=input.actions;
 for(auto s:input.seats)x.seats.push_back({s.id,s.button,s.cash,s.committed,s.folded});
 PokerHistorical::J d;
 try{d=HistoricalSnapshot::build(x);PokerHistorical::query(d);}catch(const std::exception& e){return unavailable("invalid_context",QStringLiteral("Public decision journal not replayable: ")+QString::fromUtf8(e.what()));}
 try{
  static Asset asset;
  auto result=asset.index->lookup(d);
  result.erase("matched_ids");result.erase("exact_ids");
  result["scope"]=scope.toStdString();
  result["message"]=result.at("status")=="observations"?"Source observations matching the current holding and detailed public context.":"No qualifying observation for this holding and public context.";
  return QJsonDocument::fromJson(QByteArray::fromStdString(result.dump())).object().toVariantMap();
 }catch(const std::exception&){return unavailable("unavailable","Historical index unavailable or invalid.");}
#else
 return unavailable("not_packaged","Historical observation index not packaged in this build.");
#endif
}
