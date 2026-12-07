// Standalone release-candidate service. No live game adapter or GUI integration.
#define main reference_golden_main
#include "pluribus_reference.cpp"
#undef main
#include <thread>
#include <limits>
#include <memory>
const std::string digest="f44905ad54645e1981fe120b96cfa36d7c775a7bd77e5f739aa6167a4a355d1f";
const std::string disclaimer="Model-derived tendencies in the historical human cash-game cohort against Pluribus; not optimal play, EV, or tournament advice.";
const J scope_value={{"variant","NLHE"},{"format","cash"},{"starting_stacks_bb",J::array({100,100,100,100,100,100})},{"ante_bb",0},{"small_blind_bb",.5},{"big_blind_bb",1},{"straddle",false},{"cohort","human_candidate"}};
J status(const char* s){return {{"status",s}};}
struct Profile{std::array<int,5> thresholds{};int method=0;double t=1,e=0,prior=0;bool enabled=false;};
struct FrozenPolicy{
 std::map<std::string,Profile> profiles;
 explicit FrozenPolicy(const J& j){
  fields(j,{"version","schema","database_sha256","scope","disclaimer","status","profiles"});
  need(j.at("version")==1&&j.at("schema")==2&&j.at("database_sha256")==digest,"policy version/database mismatch");
  need(j.at("status")=="frozen_release_candidate_unreplicated"&&j.at("scope")==scope_value&&j.at("disclaimer")==disclaimer,"policy scope/version");
  auto& ps=j.at("profiles");need(ps.is_object()&&ps.size()==4,"policy street count");
  const std::vector<std::string> methods={"p008","skip_identical_a20_e0.01","disjoint_a20_e0.003","disjoint_a20_e0.01","disjoint_a50_e0.003","complement_a20_e0.003","complement_a50_e0.003","single_uniform_a3_e0.003","single_uniform_a10_e0.003","single_uniform_a20_e0.003"};
  for(auto& street:streets){
   auto& x=ps.at(street);fields(x,{"thresholds","method_index","method","calibration","enabled"});
   Profile p{};auto& th=x.at("thresholds");need(th.is_object(),"threshold type");
   for(auto it=th.begin();it!=th.end();++it){int i=idx(names,it.key());need(i>=4,"invalid threshold level");need(it.value()==10||it.value()==30||it.value()==50,"threshold value");p.thresholds[i-4]=it.value();}
   need(x.at("method_index").is_number_integer()&&x.at("method_index")>=0&&x.at("method_index")<10,"method index");
   p.method=x.at("method_index");need(x.at("method")==methods[p.method],"method name");
   auto& c=x.at("calibration");need(c.is_array()&&c.size()==4&&c[0].is_string(),"calibration shape");
   p.t=num(c[1]);p.e=num(c[2]);p.prior=num(c[3]);
   need(p.t>=1&&p.t<=2&&p.e<=.06&&p.prior<=.15,"calibration bounds");
   need(x.at("enabled").is_boolean(),"enabled type");p.enabled=x.at("enabled");
   if(p.enabled&&!p.method)need(p.e>=.003-1e-12,"calibration legal floor");
   profiles.emplace(street,p);
  }
 }
};
P calibrate(P p,const Query& q,const Profile& f){
 if(f.t!=1){double z=0;for(int i=0;i<3;++i){p[i]=q.mask[i]?std::pow(p[i],1/f.t):0;z+=p[i];}for(auto& x:p)x/=z;}
 p=mix(p,q,f.e);valid(p,q,.001);return p;
}
// Single owner thread. A token must be issued at decision start. Any change
// in the live decision invalidates the token, even if the cards are unchanged.
class Service{
 std::unique_ptr<Engine> engine;std::unique_ptr<FrozenPolicy> policy;
 std::thread::id owner=std::this_thread::get_id();
 uint64_t current=0;bool active=false;
 void owned()const{need(std::this_thread::get_id()==owner,"wrong service thread");}
 public:
 Service(const char* db,const J& p,const std::string& verified_digest){
  // The trusted asset loader must compute and supply the actual file digest.
  // This prototype does not independently hash a pathname or prevent TOCTOU.
  try{need(verified_digest==digest,"asset integrity failure");policy=std::make_unique<FrozenPolicy>(p);engine=std::make_unique<Engine>(db);}catch(const std::exception&){engine.reset();policy.reset();}
 }
 uint64_t begin(){owned();need(current!=std::numeric_limits<uint64_t>::max(),"generation overflow");active=true;return ++current;}
 void invalidate(){owned();active=false;}
 J lookup(uint64_t generation,const J& scope,const J& state){
  owned();if(!active||generation!=current)return status("stale");
  if(scope!=scope_value)return status("unsupported_scope");
  if(!engine||!policy)return status("reference_unavailable");
  Query q;
  try{q=query(state);}catch(const std::exception&){return status("invalid_state");}
  try{
   auto street=state.at("street").get<std::string>();auto& f=policy->profiles.at(street);
   if(!f.enabled)return status("insufficient_evidence");
   int pid=0;for(int i=1;i<=8;++i){auto& p=engine->partition(i);if(p.street==street&&p.cohort=="human_candidate")pid=i;}need(pid!=0,"human partition absent");
   auto ns=engine->lookup(pid,q);auto r=raw(ns,q);int i=-1;
   for(int k=0;k<5;++k)if(f.thresholds[k]&&r.supports[k]>=f.thresholds[k])i=k+4;
   if(i<0)return status("insufficient_evidence");
   P p=f.method?estimators(ns,q,engine->partition(pid),i)[f.method-1]:calibrate(raw(ns,q,f.prior).stages[i-4],q,f);
   valid(p,q,.001);
   // Even count-only estimates validate every used posting before display.
   for(int k:chain(i))if(ns[k].exists){auto& n=ns[k];if(n.ids.empty())n.ids=unpack(n.posting,engine->partition(pid).n,total(n));need(tally(n.ids,engine->partition(pid))==counts(n),"evidence mismatch");}
   auto& n=ns[i];auto examples=engine->provenance(pid,n);
   return {{"status","available"},{"level",names[i]},{"probabilities",p},{"legal_mask",q.mask},
    {"direct_action_counts",counts(n)},{"direct_decisions",total(n)},{"direct_hands",n.stat[3]},
    {"direct_sessions",n.stat[4]},{"direct_actors",n.stat[5]},{"examples",examples},{"disclaimer",disclaimer}};
  }catch(const std::exception&){engine.reset();policy.reset();return status("reference_unavailable");}
 }
 // Consumers must check again immediately before displaying queued results.
 J publish(uint64_t generation,const J& result)const{
  owned();if(!active||generation!=current)return status("stale");return result;
 }
};
int main(int argc,char** argv){
 J report={{"errors",J::array()},{"queries",0},{"available",0},{"abstained",0},{"guard_checks",0}};
 auto start=Clock::now();
 try{
  need(argc==5,"usage: service db policy golden verified-digest");
  std::ifstream pf(argv[2]);need(bool(pf),"policy file");J p;pf>>p;FrozenPolicy validate(p);(void)validate;
  Service service(argv[1],p,argv[4]);std::ifstream input(argv[3]);need(bool(input),"golden file");
  std::string line;J first;std::vector<double> timings;
  while(std::getline(input,line)){
   auto v=J::parse(line);auto& state=v.at("state");auto& expected=v.at("expected");if(first.is_null())first=state;
   auto generation=service.begin();auto t=Clock::now();auto result=service.lookup(generation,scope_value,state);timings.push_back(ms(t));
   need(result.at("status")==expected.at("status"),"service status parity");
   if(result.at("status")=="available"){close(result.at("probabilities").get<P>(),expected.at("probabilities"));result.erase("probabilities");expected.erase("probabilities");report["available"]=report["available"].get<int>()+1;}
   else report["abstained"]=report["abstained"].get<int>()+1;
   need(result==expected,"service metadata parity");
   report["queries"]=report["queries"].get<int>()+1;
  }
  need(report["queries"]==800,"golden count");
  auto checked=[&](const J& r,const char* s){need(r==status(s),"guard result leaked data or wrong status");report["guard_checks"]=report["guard_checks"].get<int>()+1;};
  auto g=service.begin();auto result=service.lookup(g,scope_value,first);auto g2=service.begin();
  checked(service.lookup(g,scope_value,first),"stale");checked(service.publish(g,result),"stale");
  service.invalidate();checked(service.lookup(g2,scope_value,first),"stale");checked(service.publish(g2,result),"stale");
  g=service.begin();
  for(auto [k,v]:std::vector<std::pair<std::string,J>>{{"format","tournament"},{"variant","PLO"},{"cohort","AI"},{"ante_bb",.1},{"straddle",true},{"starting_stacks_bb",arr({100,100})},{"starting_stacks_bb",arr({100,100,100,100,100,99})},{"small_blind_bb",.4},{"big_blind_bb",2}}){auto s=scope_value;s[k]=v;checked(service.lookup(g,s,first),"unsupported_scope");}
  auto s=scope_value;s.erase("format");checked(service.lookup(g,s,first),"unsupported_scope");
  auto bad=first;bad["opponent_hole"]=arr({"As","Ad"});checked(service.lookup(g,scope_value,bad),"invalid_state");
  Service missing("/nonexistent/pluribus.sqlite",p,digest);checked(missing.lookup(missing.begin(),scope_value,first),"reference_unavailable");
  Service bad_hash(argv[1],p,"unverified");checked(bad_hash.lookup(bad_hash.begin(),scope_value,first),"reference_unavailable");
  auto invalid=p;invalid["version"]=999;Service bad_policy(argv[1],invalid,digest);checked(bad_policy.lookup(bad_policy.begin(),scope_value,first),"reference_unavailable");
  auto disabled=p;for(auto& v:disabled["profiles"])v["enabled"]=false;Service no_policy(argv[1],disabled,digest);checked(no_policy.lookup(no_policy.begin(),scope_value,first),"insufficient_evidence");
  report["lookup_ms"]=latency(timings);
 }catch(const std::exception& ex){report["errors"].push_back(ex.what());}
 report["seconds"]=ms(start)/1000;report["limitations"]=J::array({"Frozen development-corpus policy; no independent replication.","Caller supplies trusted scope and actual asset checksum; file loader and live snapshot adapter outstanding.","Single-owner synchronous service; generation checked at lookup and publish, no async worker yet.","No tournament or Android verification."});
 std::ofstream out("pluribus-service-report.json");out<<report.dump(2)<<"\n";std::cout<<report.dump(2)<<"\n";return report["errors"].empty()?0:1;
}
