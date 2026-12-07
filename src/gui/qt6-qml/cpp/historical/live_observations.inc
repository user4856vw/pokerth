// Included in one translation unit, after reference_core.inc.
namespace HistoricalObservations {
using namespace PokerHistorical;
std::string holeClass(const J& d){
 auto h=cards(d.at("hole"));need(h.size()==2,"hole class");
 if(h[0].r<h[1].r)std::swap(h[0],h[1]);
 std::string s{ranks[h[0].r-2],ranks[h[1].r-2]};
 if(h[0].r!=h[1].r)s+=h[0].s==h[1].s?'s':'o';
 return s;
}
Query matchingQuery(J d){d["legal_mask"]=arr({true,true,true});return query(d);}
bool near(double a,double b){return std::max(a,b)<=1.25*std::min(a,b)+1e-9;}
bool compatible(const J& a,const J& b){
 for(auto k:{"street","position","active_count"})if(a.at(k)!=b.at(k))return false;
 if(holeClass(a)!=holeClass(b))return false;
 for(auto k:{"pot_committed_bb","call_bb","behind_bb"})if(!near(num(a.at(k)),num(b.at(k))))return false;
 for(auto& o:a.at("opponents")){
  auto& v=b.at("opponents");auto it=std::find_if(v.begin(),v.end(),[&](const J& p){return p.at("position")==o.at("position");});
  if(it==v.end())return false;
  for(auto k:{"effective_behind_bb","street_committed_bb"})if(!near(num(o.at(k)),num(it->at(k))))return false;
 }
 return true;
}
J decodeState(sqlite3_stmt* s,int col){
 const auto* bytes=static_cast<const unsigned char*>(sqlite3_column_blob(s,col));
 int n=sqlite3_column_bytes(s,col);need(bytes&&n>0&&n<=65536,"observation blob");
 std::vector<unsigned char> plain(65536);uLongf size=plain.size();
 need(uncompress(plain.data(),&size,bytes,n)==Z_OK,"observation decompression");
 return J::parse(plain.begin(),plain.begin()+size);
}
class Index{
 DB db;
 public:
 explicit Index(const char* path):db(path){
  Stmt ver(db,"PRAGMA user_version");need(ver.next()&&ver.get(0)==1,"observation schema");
  Stmt meta(db,"SELECT v FROM meta WHERE k='corpus'");need(meta.next()&&meta.str(0)=="pluribus-human-100bb-six-max-v1","observation corpus");
  Stmt n(db,"SELECT count(*) FROM observation");need(n.next()&&n.get(0)==76187,"observation count");
 }
 J lookup(const J& d,const std::string& exclude=""){
  auto actual=query(d);(void)actual;
  auto q=matchingQuery(d);auto detailed=encode(q.keys[7]),exact=encode(q.keys[8]);
  Stmt s(db,"SELECT id,hand,session,actor,exact_line,state,action,paid FROM observation WHERE street=? AND hole_class=? AND position=? AND active_count=? AND detailed=? ORDER BY id");
  auto bind=[&](int i,const std::string& x){need(sqlite3_bind_text(s.s,i,x.c_str(),-1,SQLITE_TRANSIENT)==SQLITE_OK,"text bind");};
  bind(1,d.at("street").get<std::string>());bind(2,holeClass(d));bind(3,d.at("position").get<std::string>());s.integer(4,d.at("active_count").get<int>());s.blob(5,detailed);
  J ids=J::array(),strict=J::array();
  std::vector<J> observations;std::set<std::string> hands,sessions,actors;
  while(s.next()){
   auto id=s.str(0),hand=s.str(1);if(hand==exclude)continue;
   auto other=decodeState(s.s,5);auto oq=matchingQuery(other);
   need(encode(oq.keys[7])==detailed,"detailed index mismatch");
   if(!compatible(d,other))continue;
   bool sameLine=encode(oq.keys[8])==exact;
   ids.push_back(id);if(sameLine)strict.push_back(id);
   auto action=s.str(6);idx(actions,action);double paid=sqlite3_column_double(s.s,7);need(std::isfinite(paid)&&paid>=0,"observed payment");
   // A selected example is only an observation. Neither its action nor
   // any future outcome influences ranking or admission.
   hands.insert(hand);sessions.insert(s.str(2));actors.insert(s.str(3));
   double distance=0;
   for(auto k:{"pot_committed_bb","call_bb","behind_bb"}){
    double a=num(d.at(k)),b=num(other.at(k));distance+=std::abs(a-b)/std::max({a,b,.01});
   }
   observations.push_back({{"source_id",id},{"hand",hand},{"actor",s.str(3)},
      {"state",other},{"action",action},{"paid_bb",paid},{"same_line",sameLine},{"distance",distance}});
  }
  std::sort(observations.begin(),observations.end(),[](const J& a,const J& b){
   if(a.at("same_line")!=b.at("same_line"))return a.at("same_line").get<bool>();
   if(a.at("distance")!=b.at("distance"))return a.at("distance")<b.at("distance");
   return a.at("source_id")<b.at("source_id");
  });
  J examples=J::array();std::set<std::string> displayed;
  for(auto& r:observations){
   if(!displayed.insert(r.at("hand").get<std::string>()).second)continue;
   r.erase("distance");examples.push_back(r);if(examples.size()==3)break;
  }
  return {{"status",ids.empty()?"insufficient_evidence":"observations"},
   {"current_state",d},{"hole_class",holeClass(d)},{"matching_decisions",ids.size()},
   {"distinct_hands",hands.size()},{"session_groups",sessions.size()},{"pseudonyms",actors.size()},
   {"exact_line_count",strict.size()},{"examples",examples},
   {"matched_ids",ids},{"exact_ids",strict},
   {"scope","Cash-game observations only; tournament transfer unvalidated. No action probabilities or EV."}};
 }
};
}
