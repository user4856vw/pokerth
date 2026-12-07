#include "historical_live_projection.h"
#include <QCoreApplication>
#include <QFile>
#include <iostream>
#include <map>
#include <cmath>
#include <algorithm>
using namespace HistoricalLive;
int code(const std::string& c){
 auto r=std::string("23456789TJQKA").find(c.at(0)),s=std::string("dhsc").find(c.at(1));
 require(r<13&&s<4,"card fixture");return int(s*13+r);
}
int chips(const Json& x){return int(std::llround(x.get<double>()*10000));}
Snapshot fixture(const Json& d){
 Snapshot s;s.bb=10000;s.journalValid=true;s.hole[0]=code(d.at("hole")[0]);s.hole[1]=code(d.at("hole")[1]);
 for(const auto& c:d.at("board"))s.board.push_back(code(c));s.street=s.board.empty()?0:int(s.board.size())-2;
 std::vector<std::string> pos={"BTN","SB","BB","UTG","HJ","CO"};
 auto hero=std::find(pos.begin(),pos.end(),d.at("position").get<std::string>());require(hero!=pos.end(),"hero position");
 std::map<std::string,int> ids;int offset=int(hero-pos.begin());
 for(int i=0;i<6;++i){int id=(i-offset+6)%6;ids[pos[i]]=id;
   s.seats.push_back({id,i==0?BUTTON_DEALER:i==1?BUTTON_SMALL_BLIND:i==2?BUTTON_BIG_BLIND:0,100*s.bb,0,true,false});}
 std::sort(s.seats.begin(),s.seats.end(),[](auto& a,auto& b){return a.id<b.id;});
 int pot=3*s.bb/2,high=s.bb,street=0,count=6;
 s.seats[ids["SB"]].cash-=s.bb/2;s.seats[ids["SB"]].committed=s.bb/2;
 s.seats[ids["BB"]].cash-=s.bb;s.seats[ids["BB"]].committed=s.bb;
 for(const auto& a:d.at("public_prefix")){
   if(a[0]=="board"){++street;high=0;for(auto& x:s.seats)x.committed=0;continue;}
   int i=ids.at(a[0].get<std::string>());auto& x=s.seats[i];int paid=chips(a[2]);
   std::string kind=a[1];int action=kind=="fold"?PLAYER_ACTION_FOLD:kind=="check"?PLAYER_ACTION_CHECK:kind=="call"?PLAYER_ACTION_CALL:kind=="bet"?PLAYER_ACTION_BET:PLAYER_ACTION_RAISE;
   s.actions.push_back({i,street,action,paid,pot,high,x.committed,x.cash,count});
   x.cash-=paid;x.committed+=paid;pot+=paid;high=std::max(high,x.committed);if(action==PLAYER_ACTION_FOLD){x.folded=true;--count;}
 }
 s.pot=pot;s.high=high;s.price=high-s.seats[0].committed;s.canRaise=d.at("legal_mask")[2].get<bool>();return s;
}
Json normalized(Json d){auto& o=d.at("opponents");std::sort(o.begin(),o.end(),[](auto& a,auto& b){return a.at("position")<b.at("position");});return d;}
bool same(const Json& a,const Json& b){
 if(a.is_number()&&b.is_number())return std::abs(a.get<double>()-b.get<double>())<1e-10;
 if(a.type()!=b.type())return false;
 if(a.is_array()){if(a.size()!=b.size())return false;for(size_t i=0;i<a.size();++i)if(!same(a[i],b[i]))return false;return true;}
 if(a.is_object()){if(a.size()!=b.size())return false;for(auto it=a.begin();it!=a.end();++it)if(!b.contains(it.key())||!same(it.value(),b.at(it.key())))return false;return true;}
 return a==b;
}
template<class F> void reject(F fn){bool caught=false;try{fn();}catch(const std::exception&){caught=true;}require(caught,"bad projection accepted");}
int main(int argc,char** argv){
 QCoreApplication app(argc,argv);
 try{
  require(argc==2,"fixture path");QFile f(QString::fromLocal8Bit(argv[1]));require(f.open(QIODevice::ReadOnly),"fixture read");
  auto fixtures=Json::parse(f.readAll().toStdString());require(fixtures.size()==32,"fixture count");
  int matched=0,abstain=0,skipped=0,mutated=0;std::array<int,4> streets{};
  for(auto& c:fixtures){
   auto d=c.at("state");auto s=fixture(d);
   // All-in and non-reopening cases are deliberately outside the adapter.
   if(std::any_of(s.seats.begin(),s.seats.end(),[](auto& x){return x.cash<=0;})||s.price>=s.seats[0].cash||d.at("legal_mask")[0]!=true){++skipped;continue;}
   Json actual;
   try{actual=project(s);}catch(const std::exception& e){throw std::runtime_error(c.at("source_id").get<std::string>()+": "+e.what());}
   require(same(normalized(actual),normalized(d)),"source state mismatch");
   auto r=lookup(s);auto status=r.value("status").toString();
   require(status=="cash_analogue"||status=="insufficient_evidence","lookup failed");
   require(!r.contains("probabilities"),"tournament prediction leaked");
   require(r.value("state").toMap().value("hole").toList().size()==2,"live own cards missing");
   if(status=="cash_analogue"){
    ++matched;require(r.value("direct_hands").toInt()>=10,"insufficient hands");
    require(r.value("direct_sessions").toInt()>=5,"session gate");
    auto counts=r.value("direct_action_counts").toList();require(counts.size()==3,"action count");
    require(counts[0].toInt()+counts[1].toInt()+counts[2].toInt()==r.value("direct_decisions").toInt(),"count mismatch");
   }else{++abstain;require(!r.contains("direct_action_counts"),"abstention leaked counts");}
   ++streets[s.street];
   auto bad=s;bad.pot+=1;reject([&]{project(bad);});
   bad=s;bad.journalValid=false;reject([&]{project(bad);});
   bad=s;bad.hole[1]=bad.hole[0];reject([&]{project(bad);});
   if(!s.actions.empty()){bad=s;bad.actions.pop_back();reject([&]{project(bad);});}
   auto changed=s;for(int card=0;card<52;++card)if(card!=s.hole[0]&&card!=s.hole[1]&&std::find(s.board.begin(),s.board.end(),card)==s.board.end()){changed.hole[0]=card;break;}
   require(project(changed).at("hole")!=actual.at("hole"),"hole change ignored");auto changedResult=lookup(changed);
   require(changedResult.value("state").toMap().value("hole")!=r.value("state").toMap().value("hole"),"stale result");
   ++mutated;
  }
  require(matched>0&&abstain>0&&mutated>=16&&std::all_of(streets.begin(),streets.end(),[](int n){return n>0;}),"missing coverage");
  std::cout<<"Live projection parity: "<<matched+abstain<<" audited decisions; "<<matched<<" matches, "<<abstain<<" abstentions, "<<skipped<<" explicitly unsupported; "<<mutated<<" hole mutations; streets "<<streets[0]<<"/"<<streets[1]<<"/"<<streets[2]<<"/"<<streets[3]<<"\n";
 }catch(const std::exception& e){std::cerr<<e.what()<<"\n";return 1;}
}
