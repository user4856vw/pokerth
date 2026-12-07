#include "historical_cash_study.h"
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
namespace {
using namespace PokerHistorical;
constexpr auto policyDigest="6997c7da8dc8cdfec907d6d3eed9c1b80f582d798cac7d8f6151b513dceb0b74";
QByteArray readVerified(const QString& path,qint64 max,const QByteArray& sha={}){
 QFile f(path);need(f.open(QIODevice::ReadOnly)&&f.size()>0&&f.size()<=max,"asset size/open");
 auto bytes=f.readAll();need(bytes.size()==f.size(),"short resource read");
 if(!sha.isEmpty())need(QCryptographicHash::hash(bytes,QCryptographicHash::Sha256).toHex()==sha,"asset digest");
 return bytes;
}
J parse(const QByteArray& b){return J::parse(b.constData(),b.constData()+b.size());}
struct Study{
 QTemporaryDir directory;
 std::unique_ptr<Service> service;
 J cases;
 Study(){
  need(directory.isValid(),"private temporary directory");
  auto policy=parse(readVerified(QStringLiteral(":/historical/pluribus-policy-v1.json"),65536,policyDigest));
  cases=parse(readVerified(QStringLiteral(":/historical/recorded-cases.json"),524288));
  need(cases.is_array()&&cases.size()==32,"case asset count");
  QFile source(QStringLiteral(":/historical/pluribus-compact-v2.sqlite"));
  need(source.open(QIODevice::ReadOnly)&&source.size()==14385152,"database resource");
  QFile target(directory.filePath(QStringLiteral("reference.sqlite")));
  need(target.open(QIODevice::WriteOnly|QIODevice::NewOnly),"database copy");
  QCryptographicHash hash(QCryptographicHash::Sha256);
  qint64 count=0;while(!source.atEnd()){
   auto b=source.read(65536);need(!b.isEmpty()&&target.write(b)==b.size(),"database short copy");
   hash.addData(b);count+=b.size();
  }
  need(count==14385152&&target.flush()&&hash.result().toHex()==QByteArray::fromStdString(digest),"database integrity");
  target.close();
  need(target.setPermissions(QFileDevice::ReadOwner),"database read-only");
  const auto path=QFile::encodeName(target.fileName());
  service=std::make_unique<Service>(path.constData(),policy,digest);
  for(auto& c:cases){fields(c,{"source_id","state"});need(c.at("source_id").is_string(),"case source");query(c.at("state"));}
 }
 QVariantMap get(int i){
  if(i<0||i>=int(cases.size()))return {{"status",QStringLiteral("invalid_index")}};
  const auto& c=cases.at(i);auto generation=service->begin();
  auto result=service->publish(generation,service->lookup(generation,scope_value,c.at("state")));
  service->invalidate();
  // Only actor cards and already public state. No observed current action,
  // opponent cards, later board or live-game data in the study asset.
  result["study_only"]=true;result["index"]=i;result["case_count"]=cases.size();
  result["source_id"]=c.at("source_id");result["state"]=c.at("state");
  auto json=QJsonDocument::fromJson(QByteArray::fromStdString(result.dump()));
  need(json.isObject(),"invalid Qt result");return json.object().toVariantMap();
 }
};
}
#endif
QVariantMap HistoricalCashStudy::recordedCase(int index){
#ifdef POKERTH_HISTORICAL_STUDY
 // Do not share the underlying SQLite statements across threads.
 if(!QCoreApplication::instance()||QThread::currentThread()!=QCoreApplication::instance()->thread())
  return {{"status",QStringLiteral("reference_unavailable")}};
 if(index<0||index>=32)return {{"status",QStringLiteral("invalid_index")}};
 try{static Study study;return study.get(index);}catch(const std::exception&){return {{"status",QStringLiteral("reference_unavailable")}};}
#else
 Q_UNUSED(index);
 return {{"status",QStringLiteral("not_packaged")}};
#endif
}
