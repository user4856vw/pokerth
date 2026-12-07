#include "fixture.h"
#include "historical/reference_core.inc"
#include "historical/public_snapshot.h"
#include "historical/live_observations.inc"
using namespace PokerHistorical;
HistoricalSnapshot::Input convert(const HistoricalLiveInput& x){
 HistoricalSnapshot::Input in;
 in.bb=x.bb;in.street=x.street;in.hero=x.hero;in.pot=x.pot;in.price=x.price;in.highest=x.highest;
 in.raiseLegal=x.raiseLegal;in.journalValid=x.journalValid;in.hole=x.hole;in.board=x.board;in.actions=x.actions;
 for(auto& s:x.seats)in.seats.push_back({s.id,s.button,s.cash,s.committed,s.folded});
 return in;
}
int main(int argc,char** argv){
 try{
  need(argc==4,"usage");HistoricalObservations::Index index(argv[1]);
  std::ifstream gold(argv[2]);need(bool(gold),"lookup golden");std::string line;
  int queries=0,snapshots=0,guards=0,changed=0,contextChanged=0;
  while(std::getline(gold,line)){
   auto v=J::parse(line);auto r=index.lookup(v.at("state"),v.at("exclude_hand").get<std::string>());
   need(r.at("matched_ids")==v.at("matches")&&r.at("exact_ids")==v.at("exact_line"),"full index parity");
   need(!r.contains("probabilities")&&!r.contains("recommended_action"),"unvalidated transfer");
   ++queries;
  }
  std::ifstream states(argv[3]);need(bool(states),"snapshot golden");
  auto reject=[&](const HistoricalSnapshot::Input& x){bool rejected=false;try{HistoricalSnapshot::build(x);}catch(...){rejected=true;}need(rejected,"invalid snapshot accepted");++guards;};
  while(std::getline(states,line)){
   auto v=J::parse(line);auto input=convert(fixture(v.at("input")));auto d=HistoricalSnapshot::build(input);auto want=v.at("state");
   need(d==want,"source-derived decision state mismatch");
   auto r=index.lookup(d);need(r.at("matched_ids")==v.at("matches"),"live-state lookup parity");
   need(r.at("current_state")==d,"stale result");
   auto a=input;a.journalValid=false;reject(a);
   a=input;a.pot++;reject(a);
   a=input;a.hole[0]=a.hole[1];reject(a);
   if(!input.actions.empty()){a=input;a.actions.erase(a.actions.begin());reject(a);}
   // Change the hero's actual cards, not the historical sample. Ensure that
   // every returned observation now has the new exact hole class.
   a=input;
   std::set<int> forbidden(a.board.begin(),a.board.end());forbidden.insert(a.hole[1]);
   auto oldClass=HistoricalObservations::holeClass(d);
   for(int c=0;c<52;++c)if(!forbidden.count(c)&&c%13!=input.hole[0]%13){a.hole[0]=c;break;}
   auto different=HistoricalSnapshot::build(a);auto rr=index.lookup(different);
   need(rr.at("current_state")==different&&rr.at("hole_class")!=oldClass,"holding change not reflected");
   for(auto& e:rr.at("examples"))need(HistoricalObservations::holeClass(e.at("state"))==rr.at("hole_class").get<std::string>(),"unrelated holding");
   ++changed;
   // Public stack geometry changes while the cards and betting sequence
   // remain identical: replay is still valid but 100-BB references must abstain.
   a=input;for(auto& seat:a.seats)seat.cash+=1000*a.bb;
   for(auto& action:a.actions)action.stackBefore+=1000*a.bb;
   auto deeper=HistoricalSnapshot::build(a);auto dr=index.lookup(deeper);
   need(dr.at("status")=="insufficient_evidence"&&dr.at("examples").empty(),"unrelated deep-stack context");
   ++contextChanged;
   ++snapshots;
  }
  need(queries==240&&snapshots==48&&changed==48&&contextChanged==48,"test coverage");
  std::cout<<"Full-corpus ID parity "<<queries<<"; source-derived live snapshots "<<snapshots
           <<"; changed holdings "<<changed<<"; changed context "<<contextChanged<<"; rejected snapshots "<<guards<<"\n";
  return 0;
 }catch(const std::exception& e){std::cerr<<e.what()<<"\n";return 1;}
}
