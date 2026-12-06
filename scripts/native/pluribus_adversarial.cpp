// Research-only harness. Include the exact tested implementation, not a copy.
#define main reference_golden_main
#include "pluribus_reference.cpp"
#undef main
#include <thread>
#include <mutex>
#include <atomic>
#include <limits>
#include <filesystem>

template<class F> void reject(F fn,const char* why){bool rejected=false;try{fn();}catch(const std::exception&){rejected=true;}need(rejected,why);}
Key zip(const Key& raw){Key b(compressBound(raw.size()));uLongf n=b.size();need(compress2(b.data(),&n,raw.data(),raw.size(),6)==Z_OK,"test compression");b.resize(n);return b;}
// This is an explicit prototype admission contract, not live-game validation.
void scope(const J& d){
 fields(d,{"variant","format","starting_stacks_bb","ante_bb","straddle","cohort"});
 need(d.at("variant")=="NLHE"&&d.at("format")=="cash","unsupported format");
 auto& s=d.at("starting_stacks_bb");need(s.is_array()&&s.size()==6,"unsupported table size");
 for(auto& x:s)need(num(x)==100,"unsupported starting stack");
 need(num(d.at("ante_bb"))==0&&d.at("straddle").is_boolean()&&d.at("straddle")==false,"unsupported forced wagers");
 need(d.at("cohort")=="human_candidate","prototype human-only display scope");
}
J state(){
 return {{"street","preflop"},{"position","UTG"},{"active_count",6},
 {"pot_committed_bb",1.5},{"call_bb",1.0},{"behind_bb",100.0},{"hole",arr({"5s","2h"})},
 {"board",J::array()},{"public_prefix",J::array()},{"legal_mask",arr({true,true,true})},
 {"opponents",J::array({
  {{"position","SB"},{"behind_bb",99.5},{"street_committed_bb",.5},{"effective_behind_bb",99.5}},
  {{"position","BB"},{"behind_bb",99.0},{"street_committed_bb",1.0},{"effective_behind_bb",99.0}},
  {{"position","HJ"},{"behind_bb",100.0},{"street_committed_bb",0.0},{"effective_behind_bb",100.0}},
  {{"position","CO"},{"behind_bb",100.0},{"street_committed_bb",0.0},{"effective_behind_bb",100.0}},
  {{"position","BTN"},{"behind_bb",100.0},{"street_committed_bb",0.0},{"effective_behind_bb",100.0}}
 })}};
}
int main(int argc,char** argv){
 J report={{"errors",J::array()},{"checks",J::object()}};
 auto start=Clock::now();
 auto pass=[&](const std::string& k){report["checks"][k]=report["checks"].value(k,0)+1;};
 try{
  need(argc==3,"usage: adversarial db fixture-dir");
  std::string db=argv[1],dir=argv[2];auto d=state();auto q=query(d);
  Engine e(db.c_str());int pid=0;for(int i=1;i<=8;++i){auto& p=e.partition(i);if(p.street=="preflop"&&p.cohort=="human_candidate")pid=i;}need(pid!=0,"human preflop partition");
  auto ns=e.lookup(pid,q);auto r=raw(ns,q);need(ns[0].exists&&ns[8].exists,"known historical context absent");
  // Unknown key is artificial, not a claim that the actual game state is legal.
  auto missing=q;missing.keys[8]=arr({q.keys[8],"missing-test-only"});auto m=e.lookup(pid,missing);need(!m[8].exists,"unknown key unexpectedly found");
  auto mr=raw(m,missing);need(mr.supports[4]==0&&fixture("preflop",mr)!=8,"missing terminal did not back off");pass("missing_terminal");
  auto empty=q;for(auto& k:empty.keys)k=arr({k,"missing-test-only"});
  auto er=raw(e.lookup(pid,empty),empty);need(fixture("preflop",er)<0,"empty evidence failed abstention");for(auto p:er.stages)need(p==uniform(empty),"empty prior");pass("empty_evidence_abstention");
  // Remove every individual stage from the lookup result. Existing parent paths remain valid.
  for(int i=0;i<9;++i){auto altered=ns;altered[i]=Node{};auto a=raw(altered,q);valid(a.base,q);for(auto p:a.stages)valid(p,q);if(i>=4)need(a.supports[i-4]==0,"missing node support");pass("single_node_absence");}
  for(auto f:{"action","amount_bb","future_board","opponent_hole","actor","session","source_id"}){auto bad=d;bad[f]=J::array();reject([&]{query(bad);},"unexpected field accepted");pass("forbidden_field");}
  std::vector<J> bad;
  auto add=[&](const char* k,J v){auto x=d;x[k]=v;bad.push_back(x);};
  add("hole",arr({"5s","5s"}));add("hole",arr({"Xs","2h"}));add("hole",arr({"5s"}));add("board",arr({"Ah"}));
  add("position","unknown");add("street","showdown");add("active_count",4294967302ULL);add("active_count",6.0);
  add("call_bb",101);add("behind_bb",0);add("pot_committed_bb",-1);add("call_bb",nullptr);add("pot_committed_bb",std::numeric_limits<double>::infinity());
  add("legal_mask",arr({false,false,false}));add("legal_mask",arr({1,1,1}));add("public_prefix",J::array({arr({"board",arr({"Ah","Kh","Qh"})})}));
  auto x=d;x["opponents"][0]["hole"]=arr({"As","Ad"});bad.push_back(x);
  x=d;x["opponents"][0]["position"]="UTG";bad.push_back(x);
  x=d;x["opponents"][0]["effective_behind_bb"]=1;bad.push_back(x);
  x=d;x.erase("hole");bad.push_back(x);
  for(auto& b:bad){reject([&]{query(b);},"malformed input accepted");pass("malformed_state");}
  // The actual legal mask still comes from the future live adapter, not this harness.
  for(int mask=1;mask<8;++mask){x=d;for(int i=0;i<3;++i)x["legal_mask"][i]=bool(mask&(1<<i));auto mq=query(x);auto a=raw(e.lookup(pid,mq),mq);valid(a.base,mq);for(auto p:a.stages)valid(p,mq);pass("legal_masks");}
  // Numeric boundaries: compare nextafter immediately around cut points.
  for(double cut:{.1,.2,.3,.4,1.,2.,4.,8.,16.}){
    need(bucket(std::nextafter(cut,-INFINITY),{cut})==0&&bucket(cut,{cut})==1&&bucket(std::nextafter(cut,INFINITY),{cut})==1,"bucket boundary");pass("bucket_boundaries");
  }
  for(auto [b,n,k]:std::vector<std::tuple<Key,int,int>>{
    {Key{1,2,3},10,1},{zip(Key{0}),10,1},{zip(Key{11}),10,1},{zip(Key{128}),10,1},
    {zip(Key{1,1}),10,1},{zip(Key{128,128,128,128,128,1}),10,1},{zip(Key{1}),10,2},{zip(Key{1}),10,-1}}){
    reject([&]{unpack(b,n,k);},"malformed posting accepted");pass("malformed_postings");
  }
  auto b=zip(Key{1,2,3});need(unpack(b,10,3)==IDs({0,2,5}),"valid posting");b.push_back(1);reject([&]{unpack(b,10,3);},"trailing compressed bytes");pass("malformed_postings");
  J config={{"variant","NLHE"},{"format","cash"},{"starting_stacks_bb",J::array({100,100,100,100,100,100})},{"ante_bb",0},{"straddle",false},{"cohort","human_candidate"}};
  scope(config);pass("scope_accept");
  for(auto [k,v]:std::vector<std::pair<std::string,J>>{{"format","tournament"},{"variant","PLO"},{"ante_bb",.1},{"straddle",true},{"starting_stacks_bb",arr({100,100})},{"starting_stacks_bb",arr({100,100,100,100,100,99})},{"cohort","AI"}}){
    auto z=config;z[k]=v;reject([&]{scope(z);},"out-of-scope format accepted");pass("scope_reject");
  }
  for(auto file:{"schema.sqlite","token.sqlite","truncated.sqlite","partition.sqlite"}){
   reject([&]{Engine broken((dir+"/"+file).c_str());},"incompatible database opened");pass("incompatible_database");
  }
  for(auto file:{"count.sqlite","overflow.sqlite","type.sqlite","eligibility.sqlite"}){
   Engine broken((dir+"/"+file).c_str());reject([&]{broken.lookup(pid,q);},"corrupt node accepted");pass("corrupt_node");
   // Retry same failing query: no stale SQLITE_ROW or partially cached result.
   reject([&]{broken.lookup(pid,q);},"corrupt node retry accepted");pass("failed_statement_retry");
  }
  {Engine broken((dir+"/posting.sqlite").c_str());auto bn=broken.lookup(pid,q);
   reject([&]{estimators(bn,q,broken.partition(pid),8);},"corrupt posting accepted");pass("corrupt_database_posting");}
  auto baseline=r.stages;for(int i=0;i<200;++i){auto z=raw(e.lookup(pid,q),q);need(z.stages==baseline,"repeat lookup changed");pass("repeat_lookup");}
  // Separate read-only engine per worker; no shared mutable statement object.
  std::atomic<int> done{0},failed{0};std::mutex mu;std::string err;
  std::vector<std::thread> threads;
  for(int i=0;i<4;++i)threads.emplace_back([&]{try{Engine reader(db.c_str());for(int j=0;j<100;++j){auto z=raw(reader.lookup(pid,q),q);need(z.stages==baseline,"concurrent reader parity");++done;}}catch(const std::exception& ex){++failed;std::lock_guard<std::mutex> lock(mu);err=ex.what();}});
  for(auto& t:threads)t.join();
  need(failed==0&&done==400,err.empty()?"concurrent readers failed":err.c_str());report["checks"]["independent_concurrent_lookups"]=done.load();
 }catch(const std::exception& ex){report["errors"].push_back(ex.what());}
 report["seconds"]=ms(start)/1000;report["limitations"]=J::array({"Prototype scope descriptor, not live-game adapter.","Separate per-thread readers only; shared Engine is not thread-safe.","Corruption fixtures are targeted, not exhaustive; trusted artifact checksum verified externally.","No Android runtime or tournament validation."});
 std::ofstream out("pluribus-adversarial-report.json");out<<report.dump(2)<<"\n";std::cout<<report.dump(2)<<"\n";return report["errors"].empty()?0:1;
}
