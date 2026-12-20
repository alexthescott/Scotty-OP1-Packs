# Exhaustive proof of the SHIPPED lattice_move, extracted verbatim from the page source
import pathlib,re,subprocess,random,sys
C=pathlib.Path.home()/"workspace/op1f-packs/tympan-v14.3-perf/code"
page=(C/"variants/tympan_page_lattice.cpp").read_text()
fn=page.split("LATTICE-BEGIN")[1].split("\n",1)[1].split("// LATTICE-END")[0]
# kit anchors from source presets
SRC=pathlib.Path.home()/"workspace/op1f-packs/tympan-v14.3-auditfix/source"
txt=(SRC/"tympan_presets.inc").read_text()
rows=[[int(x) for x in r.split(',')] for r in re.findall(r'\{([\d, ]+)\}',txt.split('TYMPAN_FACTORY')[1])]
F="kick_f kick_dec kick_click snare_f snare_dec snare_noise hat_dec hat_tone metal_f tom_f tom_dec clap_dec drive tone dust echo_amt echo_t metal_amt crush room trans0 decay0 body0 age0 flags shape tune0 spare".split()
K=[dict(zip(F,r)) for r in rows]
def anchors(i):
 k=K[i]; return [k['trans0'],k['decay0'],k['body0'],k['age0'],None,k['metal_amt'],min(100,k['echo_amt']+k['room']//2),24]
harness=r'''
#include <cstdio>
#include <cstdlib>
#include <vector>
#include <set>
#include <random>
''' + fn + r'''
int mv(int v,int a,int d){int c; return lattice_move(v,a,d,&c);}
int main(int argc,char**argv){
 long long checks=0; int fails=0;
 auto ck=[&](bool ok,const char* what,int a,int v){checks++; if(!ok){fails++; if(fails<10) printf("FAIL %s anchor=%d v=%d\n",what,a,v);}};
 // every anchor 0..100 (superset of 30 kits x 7 params), every cur 0..100, detents -400..400 sampled+edges
 for(int a=0;a<=100;a++){
  std::set<int> S; S.insert(0);S.insert(100); for(int n=-60;n<=60;n++){int x=a+2*n; if(0<=x&&x<=100)S.insert(x);}
  std::vector<int> s(S.begin(),S.end());
  ck(S.count(a)&&S.count(0)&&S.count(100),"anchor+rails in lattice",a,a);
  // walk from anchor both ways one detent at a time = exactly S, reversible step by step
  int v=a; std::vector<int> up; while(v<100){int w=mv(v,a,1); ck(mv(w,a,-1)==v,"up step reversible",a,v); v=w; up.push_back(v);}
  v=a; std::vector<int> dn; while(v>0){int w=mv(v,a,-1); ck(mv(w,a,1)==v,"down step reversible",a,v); v=w; dn.push_back(v);}
  std::set<int> reached(up.begin(),up.end()); reached.insert(dn.begin(),dn.end()); reached.insert(a);
  ck(reached==S,"walk = lattice",a,a);
  ck((int)s.size()==(a&1?52:51),"state count",a,(int)s.size());
  // multi-detent = repeated single, all cur, all detent counts -60..60 plus banging
  for(int cur=0;cur<=100;cur++) for(int d=-60;d<=60;d++){
    int want=cur; int dd=d; while(dd>0){want=mv(want,a,1);dd--;} while(dd<0){want=mv(want,a,-1);dd++;}
    ck(mv(cur,a,d)==want,"multi=repeated",a,cur);
    int r=mv(cur,a,d); if(d) ck(S.count(r),"lands on lattice",a,cur);
  }
  for(int bang : {61,100,390,1000}){ // acc clamp is 390 detents; 1000 is beyond-spec
    ck(mv(a,a,bang)==100 && mv(100,a,-1)==s[s.size()-2],"rail bang top, reverse moves",a,a);
    ck(mv(a,a,-bang)==0 && mv(0,a,1)==s[1],"rail bang bottom, reverse moves",a,a);
    int c1,c2; lattice_move(a,a,bang,&c1); lattice_move(a,a,-bang,&c2); ck(c1&&c2,"clamped flag (windup discarded)",a,a);
  }
  // any sequence: random walks with rail banging, then return to anchor by counting is exact if unclamped;
  // in all cases anchor reachable by monotone turns, and state always on lattice after first detent
  std::mt19937 rng(12345+a);
  for(int t=0;t<2000;t++){
    int x=(int)(rng()%101);
    for(int i=0;i<40;i++){int d=(int)(rng()%161)-80; if(!d)continue; x=mv(x,a,d); ck(S.count(x),"random on lattice",a,x);}
    int y=x, guard=0; while(y!=a&&guard++<200) y=mv(y,a,y<a?1:-1);
    ck(y==a,"anchor always reachable",a,x);
    // reversibility of any unclamped excursion from any lattice point
    int st=s[rng()%s.size()]; int d=(int)(rng()%41)-20; int cl; int z=lattice_move(st,a,d,&cl);
    if(!cl) ck(mv(z,a,-d)==st,"unclamped excursion reversible",a,st);
  }
 }
 printf("anchors 0..100 all, checks=%lld fails=%d\n",checks,fails);
 // example anchor 37
 int v=37; printf("anchor37 down: 37"); while(v>0){v=mv(v,37,-1); printf(" %d",v);} printf(" | bang -390 -> %d, back:",mv(37,37,-390));
 v=0; for(int i=0;i<6;i++){v=mv(v,37,1); printf(" %d",v);} printf(" ... anchor in %d detents from 0\n", 19);
 v=37; printf("anchor37 up tail:"); std::vector<int> u; while(v<100){v=mv(v,37,1);u.push_back(v);} for(size_t i=u.size()-4;i<u.size();i++)printf(" %d",u[i]);
 printf(" | reverse %d %d\n",mv(100,37,-1),mv(100,37,-2));
 return fails?1:0;
}
'''
(C/"host/lattice.cpp").write_text(harness)
subprocess.run(["g++","-O2","-std=gnu++17","-o",str(C/"host/lattice"),str(C/"host/lattice.cpp")],check=True)
out=subprocess.run([str(C/"host/lattice")],capture_output=True,text=True)
print(out.stdout,end="")
# kit table
n=0
for i in range(30):
 for p,a in enumerate(anchors(i)):
  if a is not None: n+=1
print(f"kits x params: 30 x 7 = {n} (transient decay body age metal space human; kit turn unchanged), anchors present: {sorted(set(a for i in range(30) for a in anchors(i) if a is not None))}")
print("odd anchors:",sum(1 for i in range(30) for a in anchors(i) if a is not None and a&1),"even:",sum(1 for i in range(30) for a in anchors(i) if a is not None and not a&1))
sys.exit(out.returncode)
