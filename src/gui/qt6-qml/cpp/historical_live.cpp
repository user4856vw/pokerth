#include "historical_live.h"
#ifdef POKERTH_HISTORICAL_STUDY
#include "historical_live_projection.h"
#include "historical/reference_core.inc"
#include <QCoreApplication>
#include <QThread>
#include <QFile>
#include <QTemporaryDir>
#include <QCryptographicHash>
#include <QJsonDocument>
#include <QJsonObject>
#include <memory>
namespace {
using namespace PokerHistorical;
struct Store{
 QTemporaryDir directory;
 std::unique_ptr<Engine> engine;
 Store(){
  need(directory.isValid(),"private temporary directory");
  QFile source(QStringLiteral(":/historical/pluribus-compact-v2.sqlite"));
  need(source.open(QIODevice::ReadOnly)&&source.size()==14385152,"database resource");
  QFile target(directory.filePath(QStringLiteral("reference.sqlite")));
  need(target.open(QIODevice::WriteOnly|QIODevice::NewOnly),"database copy");
  QCryptographicHash hash(QCryptographicHash::Sha256);
  qint64 count=0;while(!source.atEnd()){
   auto b=source.read(65536);need(!b.isEmpty()&&target.write(b)==b.size(),"short copy");hash.addData(b);count+=b.size();
  }
  need(count==14385152&&target.flush()&&hash.result().toHex()==QByteArray::fromStdString(digest),"database integrity");
  target.close();need(target.setPermissions(QFileDevice::ReadOwner),"database permissions");
  const auto path=QFile::encodeName(target.fileName());engine=std::make_unique<Engine>(path.constData());
 }
};
QVariantMap asMap(const J& j){return QJsonDocument::fromJson(QByteArray::fromStdString(j.dump())).object().toVariantMap();}
}
#endif
QVariantMap HistoricalLive::lookup(const Snapshot& snapshot){
#ifdef POKERTH_HISTORICAL_STUDY
 if(!QCoreApplication::instance()||QThread::currentThread()!=QCoreApplication::instance()->thread())return {{"status",QStringLiteral("unavailable")}};
 Json state;
 try{state=project(snapshot);}catch(const std::exception& e){return {{"status",QStringLiteral("unsupported_context")},{"message",QString::fromUtf8(e.what())}};}
 try{
  using namespace PokerHistorical;
  static Store store;
  const auto q=query(state);auto street=state.at("street").get<std::string>();
  int pid=0;for(int i=1;i<=8;++i){auto& p=store.engine->partition(i);if(p.street==street&&p.cohort=="human_candidate")pid=i;}need(pid!=0,"human partition");
  auto ns=store.engine->lookup(pid,q);
  // Descriptive direct-match counts only, not the cash-trained predictive
  // probabilities applied to tournaments. Require both card and public context
  // at the terminal node. No cards-only, unconditional, or nearest-hand fallback.
  int level=-1;for(int i:{8,7,6})if(ns[i].exists&&ns[i].stat[8]&&ns[i].stat[3]>=10){level=i;break;}
  if(level<0)return asMap({{"status","insufficient_evidence"},{"state",state},{"message","No eligible combined card/context match in the historical human cash corpus."}});
  auto& n=ns[level];const auto& p=store.engine->partition(pid);
  n.ids=unpack(n.posting,p.n,total(n));need(tally(n.ids,p)==counts(n),"direct evidence mismatch");
  return asMap({{"status","cash_analogue"},{"state",state},{"level",names[level]},
    {"matched_key",q.keys[level]},{"direct_action_counts",counts(n)},{"direct_decisions",total(n)},{"direct_hands",n.stat[3]},
    {"direct_sessions",n.stat[4]},{"direct_actors",n.stat[5]},{"examples",store.engine->provenance(pid,n)},
    {"message","Observed human cash-game actions against Pluribus in matching abstract contexts; not tournament predictions, EV, optimal play or advice."}});
 }catch(const std::exception&){return {{"status",QStringLiteral("unavailable")},{"message",QStringLiteral("Historical reference unavailable.")}};}
#else
 Q_UNUSED(snapshot);
 return {{"status",QStringLiteral("not_packaged")},{"message",QStringLiteral("Historical assets not included.")}};
#endif
}
