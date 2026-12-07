// Derived from research revision 833203ff6df478108644c5d04614d29ffd016dc9; no benchmark main or game-engine dependencies.
// Standalone engineering prototype, not an Android adapter or strategy advice.
#include <nlohmann/json.hpp>
#include <sqlite3.h>
#include <zlib.h>
#include <algorithm>
#include <array>
#include <chrono>
#include <cmath>
#include <cstdint>
#include <fstream>
#include <iostream>
#include <map>
#include <numeric>
#include <set>
#include <stdexcept>
#include <string>
#include <vector>
#include <thread>
#include <limits>
#include <memory>
namespace PokerHistorical {
using J=nlohmann::json;
using P=std::array<double,3>;
using Counts=std::array<int,3>;
using IDs=std::vector<int>;
using Key=std::vector<unsigned char>;
using Clock=std::chrono::steady_clock;
const std::vector<std::string> names={"base","public0","public1","public_board","card0","card1","combined0","combined1","exact_line"};
const std::vector<std::string> positions={"SB","BB","UTG","HJ","CO","BTN"};
const std::vector<std::string> streets={"preflop","flop","turn","river"};
const std::vector<std::string> actions={"fold","check","call","bet","raise"};
const std::vector<std::string> tokens={"base","public0","public1","public_board","card0","card1","combined0","combined1","exact_line","SB","BB","UTG","HJ","CO","BTN","IP","OOP","middle","self","other","none","board","fold","check","call","bet","raise"};
const std::string ranks="23456789TJQKA", suits="cdhs";
void need(bool x,const char* s){if(!x)throw std::runtime_error(s);}
J arr(std::initializer_list<J> x){J result=J::array();for(const auto& value:x){result.push_back(value);}return result;}
int idx(const std::vector<std::string>& v,const std::string& x){auto p=std::find(v.begin(),v.end(),x);need(p!=v.end(),"unknown enum");return int(p-v.begin());}
int bucket(double x,std::initializer_list<double> b){return int(std::count_if(b.begin(),b.end(),[&](double v){return x>=v;}));}
double num(const J& j){need(j.is_number(),"not number");double d=j.get<double>();need(std::isfinite(d)&&d>=0,"invalid amount");return d;}
void fields(const J& j,std::initializer_list<const char*> f){need(j.is_object()&&j.size()==f.size(),"unexpected state field");for(auto k:f)need(j.contains(k),"missing state field");}
struct Card{int r,s;};
Card card(const std::string& s){need(s.size()==2,"card length");auto r=ranks.find(s[0]),t=suits.find(s[1]);need(r!=std::string::npos&&t!=std::string::npos,"card value");return {int(r)+2,int(t)};}
std::vector<Card> cards(const J& a){need(a.is_array(),"card array");std::vector<Card> v;for(auto& x:a)v.push_back(card(x.get<std::string>()));return v;}
unsigned rb(int r){return 1u<<r;}
unsigned rm(const std::vector<Card>& v){unsigned m=0;for(auto c:v)m|=rb(c.r);return m;}
int pop(unsigned m){return __builtin_popcount(m);}
std::vector<std::pair<unsigned,int>> straights(){std::vector<std::pair<unsigned,int>> v;for(int a=2;a<=10;++a)v.push_back({31u<<a,a+4});v.push_back({rb(14)|rb(2)|rb(3)|rb(4)|rb(5),5});return v;}
const auto straight_masks=straights();
std::vector<int> rank5(const std::vector<Card>& c){
 need(c.size()==5,"rank5 length");int cnt[15]={},sc[4]={};std::vector<int> rs;
 for(auto x:c){++cnt[x.r];++sc[x.s];rs.push_back(x.r);}
 std::sort(rs.rbegin(),rs.rend());std::vector<std::pair<int,int>> g;
 for(int r=2;r<=14;++r)if(cnt[r])g.push_back({cnt[r],r});
 std::sort(g.rbegin(),g.rend());bool fl=*std::max_element(sc,sc+4)==5;int st=0;unsigned m=rm(c);
 for(auto [s,h]:straight_masks)if((s&m)==s)st=std::max(st,h);
 if(fl&&st)return {8,st};
 if(g[0].first==4)return {7,g[0].second,g[1].second};
 if(g[0].first==3&&g[1].first==2)return {6,g[0].second,g[1].second};
 if(fl){rs.insert(rs.begin(),5);return rs;}if(st)return {4,st};
 if(g[0].first==3||g[0].first==2){
  if(g[0].first==2&&g[1].first==2)return {2,g[0].second,g[1].second,g[2].second};
  std::vector<int> v={g[0].first==3?3:1,g[0].second};
  for(size_t i=1;i<g.size();++i)v.push_back(g[i].second);
  return v;
 }
 rs.insert(rs.begin(),0);return rs;
}
std::vector<int> best5(const std::vector<Card>& v){
 std::vector<int> best;int n=int(v.size());
 for(int a=0;a<n;++a)for(int b=a+1;b<n;++b)for(int c=b+1;c<n;++c)for(int d=c+1;d<n;++d)for(int e=d+1;e<n;++e)
  best=std::max(best,rank5({v[a],v[b],v[c],v[d],v[e]}));
 need(!best.empty(),"no five-card combination");return best;
}
std::vector<int> histogram(const int* c,int n){std::vector<int> x;for(int i=0;i<n;++i)if(c[i])x.push_back(c[i]);std::sort(x.rbegin(),x.rend());return x;}
struct Features{J coarse,fine,texture;};
Features features(const std::vector<Card>& h,const std::vector<Card>& b){
 int br[15]={},bs[4]={},hs[4]={};for(auto c:b){++br[c.r];++bs[c.s];}for(auto c:h)++hs[c.s];
 unsigned bm=rm(b),hm=rm(h),am=bm|hm;int pressure=0,high=0;
 for(auto [s,_]:straight_masks)pressure=std::max(pressure,pop(s&bm));
 for(auto c:b)high=std::max(high,c.r);
 auto bp=histogram(br,15),bt=histogram(bs,4);
 J texture=arr({bp,bt,pressure,bucket(high,{8,11,13,14})});
 if(b.empty()){
  int hi=std::max(h[0].r,h[1].r),lo=std::min(h[0].r,h[1].r);
  std::string hc;hc+=ranks[hi-2];hc+=ranks[lo-2];if(hi!=lo)hc+=(h[0].s==h[1].s?'s':'o');
  return {arr({hi==lo,h[0].s==h[1].s,bucket(hi,{8,11,13,14}),bucket(lo,{6,9,12}),bucket(hi-lo,{1,2,5})}),arr({hc}),texture};
 }
 auto all=h;all.insert(all.end(),b.begin(),b.end());auto best=best5(all);
 bool boardbest=b.size()==5&&rank5(b)==best;
 unsigned outs=0;if(b.size()<5&&best[0]<4)for(auto [s,_]:straight_masks)if(pop(s&~am)==1&&(s&hm&~bm))outs|=s&~am;
 std::vector<std::vector<int>> fd,bd;std::vector<int> blockers,match;
 for(int s=0;s<4;++s){
  if(b.size()<5&&bs[s]+hs[s]==4&&hs[s])fd.push_back({bs[s],hs[s]});
  if(b.size()==3&&bs[s]+hs[s]==3&&hs[s])bd.push_back({bs[s],hs[s]});
  if(bs[s]>=3){
   int r=14;for(;r>=2;--r)if(std::none_of(b.begin(),b.end(),[&](Card c){return c.r==r&&c.s==s;}))break;
   if(std::any_of(h.begin(),h.end(),[&](Card c){return c.r==r&&c.s==s;}))blockers.push_back(bs[s]);
  }
 }
 std::sort(fd.begin(),fd.end());std::sort(bd.begin(),bd.end());std::sort(blockers.begin(),blockers.end());
 int i=0;for(int r=14;r>=2;--r)if(bm&rb(r)){if(hm&rb(r))match.push_back(i);++i;}
 int relation=-1;if(h[0].r==h[1].r)relation=int(std::count_if(b.begin(),b.end(),[&](Card c){return c.r>h[0].r;}));
 int over=int(std::count_if(h.begin(),h.end(),[&](Card c){return c.r>high;}));int draws=pop(outs);
 J f=arr({best[0],boardbest,match,relation,over,draws,fd,bd,blockers,bp,bt,pressure});
 return {arr({best[0],boardbest,!match.empty(),bucket(relation,{0,1,2}),over,draws!=0,!fd.empty(),!blockers.empty()}),arr({f,bucket(best[1],{8,11,13,14})}),texture};
}
struct Query{std::array<bool,3> mask;std::vector<J> keys;};
Query query(const J& d){
 fields(d,{"street","position","hole","board","active_count","pot_committed_bb","call_bb","behind_bb","opponents","public_prefix","legal_mask"});
 int street=idx(streets,d.at("street")),pos=idx(positions,d.at("position"));
 auto h=cards(d.at("hole")),b=cards(d.at("board"));const int board_sizes[]={0,3,4,5};
 need(h.size()==2&&b.size()==size_t(board_sizes[street]),"card count");std::set<int> seen;
 for(auto c:h)need(seen.insert(4*c.r+c.s).second,"duplicate card");
 for(auto c:b)need(seen.insert(4*c.r+c.s).second,"duplicate card");
 double pot=num(d.at("pot_committed_bb")),call=num(d.at("call_bb")),behind=num(d.at("behind_bb"));
 need(behind>0&&call<=behind,"actor stack");need(d.at("active_count").is_number_integer()&&d.at("active_count")>=2&&d.at("active_count")<=6,"active count type/range");
 int active=d.at("active_count");auto& opp=d.at("opponents");need(opp.is_array()&&active>=2&&active<=6&&opp.size()==size_t(active-1),"active count");
 std::set<int> poss={pos};std::vector<std::string> opos;double maxeff=0;bool ip=true,oop=true;
 for(auto& o:opp){fields(o,{"position","behind_bb","street_committed_bb","effective_behind_bb"});int p=idx(positions,o.at("position"));
  need(poss.insert(p).second,"duplicate position");opos.push_back(positions[p]);ip&=pos>p;oop&=pos<p;
  double ob=num(o.at("behind_bb")),e=num(o.at("effective_behind_bb"));num(o.at("street_committed_bb"));
  need(std::abs(e-std::min(behind,ob))<=1e-8,"effective stack");maxeff=std::max(maxeff,e);
 }
 std::sort(opos.begin(),opos.end());
 auto& prefix=d.at("public_prefix");need(prefix.is_array()&&prefix.size()<=512,"prefix bounds");
 struct Line{int ag=0,checks=0,calls=0,last=-1;};std::vector<Line> lines(1);J shape=J::array(),board=J::array();
 for(auto& a:prefix){
  need(a.is_array()&&a.size()>=2,"prefix event");
  if(a[0]=="board"){
   need(a.size()==2&&a[1].is_array()&&a[1].size()==(board.empty()?3u:1u),"board event");
   for(auto& c:a[1])board.push_back(c);
   lines.emplace_back();shape.push_back(arr({"board",int(a[1].size())}));
  }else{
   need(a.size()==3,"action event");int p=idx(positions,a[0]),ac=idx(actions,a[1]);num(a[2]);
   auto& l=lines.back();if(ac==3||ac==4){++l.ag;l.last=p;}if(ac==1)++l.checks;if(ac==2)++l.calls;
   shape.push_back(arr({a[0],a[1]}));
  }
 }
 need(board==d.at("board"),"public board mismatch");
 auto& l=lines.back();int pressure=std::min(3,l.ag);
 auto who=[&](int p){return p==pos?"self":p<0?"none":"other";};
 J line=arr({pressure,who(l.last),who(lines.size()>1?lines[lines.size()-2].last:-1),std::min(2,l.checks),std::min(2,l.calls)});
 int odds=bucket(pot+call>0?call/(pot+call):0,{.10,.20,.30,.40}),spr=bucket(maxeff/std::max(pot,.01),{1,2,4,8,16});
 J p0=arr({street==0?positions[pos]:ip?"IP":oop?"OOP":"middle",std::min(4,active),std::min(3,lines[0].ag),pressure}),p1=p0;
 p1.push_back(line);p1.push_back(odds);p1.push_back(spr);
 auto f=features(h,b);bool facing=call>0;J pub=arr({facing,p0,p1});
 std::vector<J> ks={arr({facing}),arr({facing,p0}),pub,arr({pub,f.texture}),
  arr({facing,f.coarse}),arr({facing,f.coarse,f.fine}),arr({facing,arr({p0,f.coarse})}),
  arr({facing,arr({p1,f.fine})}),arr({facing,arr({positions[pos],opos,shape,f.fine,odds,spr})})};
 auto& mask=d.at("legal_mask");need(mask.is_array()&&mask.size()==3,"mask size");
 Query q{};for(int i=0;i<3;++i){need(mask[i].is_boolean(),"mask type");q.mask[i]=mask[i];}
 need(q.mask[0]||q.mask[1]||q.mask[2],"empty mask");
 for(size_t i=0;i<ks.size();++i)q.keys.push_back(arr({mask,ks[i]}));
 return q;
}
void varint(Key& b,uint64_t v){need(v<4294967296ULL,"key varint bound");while(v>=128){b.push_back((v&127)|128);v>>=7;}b.push_back(v);}
void enc(Key& b,const J& j){
 if(j.is_boolean()){b.push_back(j.get<bool>()?1:0);return;}
 if(j.is_number_integer()){int64_t n=j.get<int64_t>();need(n>=-2147483648LL&&n<=2147483647LL,"key integer bound");b.push_back(2);varint(b,n>=0?2*n:-2*n-1);return;}
 if(j.is_array()){b.push_back(3);varint(b,j.size());for(auto& v:j)enc(b,v);return;}
 if(j.is_string()){auto s=j.get<std::string>();auto it=std::find(tokens.begin(),tokens.end(),s);if(it!=tokens.end()){b.push_back(16+int(it-tokens.begin()));return;}
  b.push_back(4);varint(b,s.size());for(unsigned char c:s){need(c<128,"key ASCII");b.push_back(c);}return;}
 throw std::runtime_error("unsupported key type");
}
Key encode(const J& j){Key b;enc(b,j);return b;}
std::string hex(const Key& b){std::string s;const char* h="0123456789abcdef";for(auto x:b){s+=h[x>>4];s+=h[x&15];}return s;}
struct DB{sqlite3* db=nullptr;explicit DB(const char* path){int rc=sqlite3_open_v2(path,&db,SQLITE_OPEN_READONLY,nullptr);if(rc!=SQLITE_OK){if(db)sqlite3_close(db);db=nullptr;throw std::runtime_error("open database");}sqlite3_exec(db,"PRAGMA query_only=ON",nullptr,nullptr,nullptr);}~DB(){sqlite3_close(db);}DB(const DB&)=delete;};
struct Stmt{sqlite3_stmt* s=nullptr;Stmt(DB& d,const char* sql){need(sqlite3_prepare_v2(d.db,sql,-1,&s,nullptr)==SQLITE_OK,"prepare SQL");}~Stmt(){sqlite3_finalize(s);}void integer(int i,int v){need(sqlite3_bind_int(s,i,v)==SQLITE_OK,"bind integer");}void blob(int i,const Key& b){need(sqlite3_bind_blob(s,i,b.data(),int(b.size()),SQLITE_TRANSIENT)==SQLITE_OK,"bind blob");}bool next(){int x=sqlite3_step(s);need(x==SQLITE_ROW||x==SQLITE_DONE,"SQL step");return x==SQLITE_ROW;}int get(int i){need(sqlite3_column_type(s,i)==SQLITE_INTEGER,"SQL integer type");auto v=sqlite3_column_int64(s,i);need(v>=-2147483648LL&&v<=2147483647LL,"SQL integer range");return int(v);}std::string str(int i){auto p=sqlite3_column_text(s,i);need(p,"null text");return reinterpret_cast<const char*>(p);}void reset(){need(sqlite3_reset(s)==SQLITE_OK,"SQL reset");sqlite3_clear_bindings(s);}};
IDs unpack(const Key& b,int n,int expected){
 need(n>=0&&expected>=0&&expected<=n&&n<=1000000,"posting bounds");
 Key raw(size_t(expected)*5+1);z_stream z{};need(inflateInit(&z)==Z_OK,"inflate init");
 z.next_in=const_cast<unsigned char*>(b.data());z.avail_in=unsigned(b.size());z.next_out=raw.data();z.avail_out=unsigned(raw.size());
 int rc=inflate(&z,Z_FINISH);size_t len=z.total_out;unsigned remaining=z.avail_in;inflateEnd(&z);
 need(rc==Z_STREAM_END&&remaining==0&&len<=size_t(expected)*5,"malformed compressed posting");
 IDs ids;ids.reserve(expected);int64_t last=-1;uint64_t v=0;unsigned shift=0;
 for(size_t i=0;i<len;++i){auto c=raw[i];v|=uint64_t(c&127)<<shift;if(c&128){shift+=7;need(shift<35,"posting overflow");continue;}
  need(v>0&&v<=uint64_t(n),"posting delta");last+=v;need(last<n,"posting ordinal bound");ids.push_back(int(last));need(ids.size()<=size_t(expected),"posting count");v=0;shift=0;}
 need(shift==0&&ids.size()==size_t(expected),"posting count mismatch");return ids;
}
struct Node{bool exists=false;std::array<int,9> stat{};Key posting;IDs ids;};
using Nodes=std::array<Node,9>;
struct Partition{int n=0;std::string cohort,street;std::vector<int> labels;};
int aclass(int a){need(a>=0&&a<5,"action enum");return a==0?0:a<3?1:2;}
P uniform(const Query& q){double n=std::count(q.mask.begin(),q.mask.end(),true);P p{};for(int i=0;i<3;++i)p[i]=q.mask[i]?1/n:0;return p;}
P mix(P p,const Query& q,double e){auto u=uniform(q);for(int i=0;i<3;++i)p[i]=(1-e)*p[i]+e*u[i];return p;}
P posterior(Counts c,P p,double a){double n=std::accumulate(c.begin(),c.end(),0);for(int i=0;i<3;++i)p[i]=(c[i]+a*p[i])/(n+a);return p;}
Counts counts(const Node& n){return {n.stat[0],n.stat[1],n.stat[2]};}
int total(const Node& n){return n.stat[0]+n.stat[1]+n.stat[2];}
void valid(P p,const Query& q,double floor=0){need(std::abs(p[0]+p[1]+p[2]-1)<1e-10,"probability normalization");for(int i=0;i<3;++i)need(q.mask[i]?(p[i]>0&&p[i]>=floor-1e-12):p[i]==0,"probability legality");}
struct Raw{P simple,base;std::array<P,5> stages;std::array<int,5> supports;};
Raw raw(const Nodes& n,const Query& q,double prior=0){
 auto upd=[&](int i,P p,double a=20){return n[i].exists?posterior(counts(n[i]),p,a):p;};
 Raw r{};P p=upd(0,uniform(q),3);r.simple=p;
 for(int i=1;i<4;++i){p=upd(i,mix(p,q,prior));}
 r.base=p;
 for(auto chain: {std::vector<int>{4,5},std::vector<int>{6,7,8}}){p=r.base;for(int i:chain){p=upd(i,mix(p,q,prior));r.stages[i-4]=p;r.supports[i-4]=n[i].exists&&n[i].stat[8]?n[i].stat[3]:0;}}
 valid(r.simple,q);valid(r.base,q);for(auto p:r.stages)valid(p,q);return r;
}
IDs difference(const IDs& a,const IDs& b){IDs c;std::set_difference(a.begin(),a.end(),b.begin(),b.end(),std::back_inserter(c));return c;}
IDs unite(const IDs& a,const IDs& b){IDs c;std::set_union(a.begin(),a.end(),b.begin(),b.end(),std::back_inserter(c));return c;}
Counts tally(const IDs& ids,const Partition& p){Counts c{};for(int i:ids)++c[p.labels.at(i)];return c;}
std::vector<int> chain(int stage){std::vector<int> v={0,1,2,3};for(int i=(stage<6?4:6);i<=stage;++i)v.push_back(i);return v;}
std::array<P,9> estimators(Nodes& nodes,const Query& q,const Partition& p,int stage){
 std::vector<int> path;for(int i:chain(stage))if(nodes[i].exists){path.push_back(i);auto& n=nodes[i];if(n.ids.empty())n.ids=unpack(n.posting,p.n,total(n));need(tally(n.ids,p)==counts(n),"posting action counts");}
 need(!path.empty()&&path.back()==stage,"terminal absent");
 auto direct=counts(nodes[stage]);std::vector<std::pair<int,Counts>> unique,shells;
 std::vector<int> seen;for(int i:path){bool duplicate=false;for(int j:seen)if(nodes[i].ids==nodes[j].ids){duplicate=true;break;}if(!duplicate){seen.push_back(i);unique.push_back({i,counts(nodes[i])});}}
 IDs later;for(auto it=path.rbegin();it!=path.rend();++it){int i=*it;auto s=difference(nodes[i].ids,later);later=unite(later,nodes[i].ids);if(!s.empty())shells.push_back({i,tally(s,p)});}
 std::reverse(shells.begin(),shells.end());auto comp=tally(difference(later,nodes[stage].ids),p);
 auto u=uniform(q);std::array<P,9> out{};
 auto fold=[&](const std::vector<std::pair<int,Counts>>& seq,double a){P p=u;for(auto [i,c]:seq)p=posterior(c,p,i==0?3:a);return p;};
 out[0]=mix(fold(unique,20),q,.01);out[1]=mix(fold(shells,20),q,.003);out[2]=mix(fold(shells,20),q,.01);out[3]=mix(fold(shells,50),q,.003);
 out[4]=mix(posterior(direct,posterior(comp,u,3),20),q,.003);out[5]=mix(posterior(direct,posterior(comp,u,3),50),q,.003);
 for(int i=0;i<3;++i)out[6+i]=mix(posterior(direct,u,std::array<int,3>{3,10,20}[i]),q,.003);
 for(auto v:out){valid(v,q,.001);}
 return out;
}
void close(P a,const J& b){need(b.is_array()&&b.size()==3,"gold probability shape");for(int i=0;i<3;++i)need(std::abs(a[i]-b[i].get<double>())<=1e-12,"probability parity");}
class Engine{
 DB db;
 Stmt node,example;
 std::map<int,Partition> parts;
 public:
 explicit Engine(const char* file):db(file),node(db,"SELECT fold_n,passive_n,aggressive_n,hands,sessions,actors,max_session_n,max_actor_n,eligible,postings FROM node WHERE partition_id=? AND name=? AND key=?"),example(db,"SELECT h.source_path,d.action_index,a.pseudonym,d.action,d.amount_bb FROM decision d JOIN hand h ON h.id=d.hand_id JOIN actor a ON a.id=d.actor_id WHERE d.partition_id=? AND d.ordinal=?"){
  Stmt version(db,"PRAGMA user_version");need(version.next()&&version.get(0)==2,"schema version");
  Stmt tok(db,"SELECT v FROM meta WHERE k='key_tokens'");need(tok.next()&&J::parse(tok.str(0))==J(tokens),"token dictionary");
  Stmt p(db,"SELECT id,cohort,street,n FROM partition");while(p.next()){
   int id=p.get(0);Partition x;x.cohort=p.str(1);x.street=p.str(2);x.n=p.get(3);need(x.n>0&&x.n<=1000000,"partition bound");need(x.cohort=="AI"||x.cohort=="human_candidate","unknown cohort");idx(streets,x.street);
   Stmt a(db,"SELECT ordinal,action FROM decision WHERE partition_id=? ORDER BY ordinal");a.integer(1,id);
   while(a.next()){need(a.get(0)==int(x.labels.size()),"label ordinal");x.labels.push_back(aclass(a.get(1)));}need(int(x.labels.size())==x.n,"label count");parts.emplace(id,std::move(x));
  }need(parts.size()==8,"partitions");std::set<std::pair<std::string,std::string>> combinations;for(auto& [id,p]:parts){(void)id;combinations.emplace(p.cohort,p.street);}need(combinations.size()==8,"partition combinations");
 }
 const Partition& partition(int id)const{return parts.at(id);}
 Nodes lookup(int pid,const Query& q){
  Nodes ns{};const auto& p=partition(pid);
  for(int i=0;i<9;++i){auto k=encode(q.keys[i]);struct ResetOnExit{sqlite3_stmt* s;~ResetOnExit(){sqlite3_reset(s);sqlite3_clear_bindings(s);}} guard{node.s};node.integer(1,pid);node.integer(2,i);node.blob(3,k);
   if(node.next()){
    auto& n=ns[i];n.exists=true;for(int j=0;j<9;++j)n.stat[j]=node.get(j);
    for(int j=0;j<3;++j)need(n.stat[j]>=0&&n.stat[j]<=p.n,"node action count bounds");
    need(total(n)>0&&total(n)<=p.n&&n.stat[3]>0&&n.stat[3]<=total(n),"node count bounds");
    int count=total(n);for(int j=4;j<=7;++j)need(n.stat[j]>0&&n.stat[j]<=count,"node diversity bounds");
    bool eligible=n.stat[3]>=10&&n.stat[4]>=5&&n.stat[6]<=.4*count&&(p.cohort!="human_candidate"||(n.stat[5]>=3&&n.stat[7]<=.5*count));
    need(n.stat[8]==int(eligible),"node eligibility inconsistent");
    for(int j=0;j<3;++j)need(n.stat[j]>=0&&(q.mask[j]||n.stat[j]==0),"node legal counts");
    int len=sqlite3_column_bytes(node.s,9);auto ptr=static_cast<const unsigned char*>(sqlite3_column_blob(node.s,9));
    need(ptr&&len>0&&len<=5*p.n+1024,"posting blob bound");n.posting.assign(ptr,ptr+len);need(!node.next(),"duplicate node");
   }
  }return ns;
 }
 J provenance(int pid,Node& n){
  const auto& p=partition(pid);if(n.ids.empty())n.ids=unpack(n.posting,p.n,total(n));
  J out=J::array();for(size_t i=0;i<std::min<size_t>(3,n.ids.size());++i){
   example.integer(1,pid);example.integer(2,n.ids[i]);need(example.next(),"missing provenance");auto path=example.str(0);int ix=example.get(1),a=example.get(3);need(a>=0&&a<5,"provenance action");
   out.push_back({{"decision_id",path+"#"+std::to_string(ix)},{"source_path",path},{"actor",example.str(2)},{"action",actions[a]},{"amount_bb",sqlite3_column_double(example.s,4)}});example.reset();
  }return out;
 }
};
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

} // namespace PokerHistorical
