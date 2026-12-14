import math, os
OUT="" + __import__("os").path.dirname(__import__("os").path.abspath(__file__)) + ""
BG,SILK,LCD,FAINT,BOX="#0B0E10","#8FB0BA","#C3D6DC","#33565E","#54707A"
BLUE,OCHRE,GREY,RED="#4C7DA8","#B0824A","#A2A4A6","#E52817"
F='font-family="Barlow Semi Condensed,Arial Narrow,sans-serif"'

def warp(x,a):  # saw-style phase bend: knee a (0.5 = identity)
    return x*0.5/a if x<a else 0.5+(x-a)*0.5/(1-a)
def sqr(x,a):   # square-style
    if x<a: return x*0.25/a
    if x<0.5: return 0.25+(x-a)*0.25/(0.5-a)*0 +0  # hold
    return x
def amap(kind,d):
    a=0.5-0.47*d
    if kind=="saw": return lambda x: warp(x,a)
    if kind=="square":
        h=0.5*(1-0.94*d)
        return lambda x: 0.5*min(x/h,1) if x<0.5 else 0.5+0.5*min((x-0.5)/h,1)
    return lambda x:x
def lerp(a,b,t): return a+(b-a)*t

def wavept(kind,d,x):
    return math.cos(2*math.pi*amap(kind,d)(x%1))

def path(pts): return "M"+" L".join(f"{x:.1f} {y:.1f}" for x,y in pts)
def P(d,stroke,w=1,fill="none",extra=""): return f'<path d="{d}" fill="{fill}" stroke="{stroke}" stroke-width="{w}" {extra}/>'
def T(x,y,s,txt,fill=LCD,anchor="start",w=600): return f'<text x="{x}" y="{y}" font-size="{s}" fill="{fill}" text-anchor="{anchor}" font-weight="{w}" {F}>{txt}</text>'

def frame(shift, title, name):
    o=[f'<svg xmlns="http://www.w3.org/2000/svg" width="480" height="220" viewBox="0 0 480 220">',
       f'<rect width="480" height="220" fill="{BG}"/>']
    o.append(T(20,24,13,"CZ",SILK,w=700)+T(41,24,9,"PHASE DIST.",FAINT))
    o.append(T(240,24,13,name,LCD,"middle"))
    o.append(T(460,24,10,"SHIFT" if shift else "",RED,"end",700))
    o.append(P("M20 34 H460",FAINT)); o.append(P("M20 190 H460",FAINT))
    return o

def legend(o,shift,vals,names_a,names_b):
    cols=[BLUE,OCHRE,GREY,RED]
    for i in range(4):
        x=20+i*110
        o.append(f'<circle cx="{x+3}" cy="201" r="3" fill="{cols[i]}"/>')
        a,b=names_a[i],names_b[i]
        on,off=(b,a) if shift else (a,b)
        v=vals[2*i+1] if shift else vals[2*i]
        o.append(T(x+10,205,11,on,LCD,w=700))
        o.append(T(x+10,216,8.5,("shift: " if not shift else "turn: ")+off,SILK))
        o.append(T(x+100,205,11,str(v),cols[i],"end",700))

def panel_a(vals,name,fn):
    bend,wave,sweep,key,det,dbl,cho,vib=vals
    # panel A
    o=frame(False,"",name)
    # left pane: PHASE MAP
    px,py,pw,ph=20,42,150,142
    o.append(P(f"M{px} {py} H{px+pw} V{py+ph} H{px} z",BOX,1.3))
    o.append(T(px+6,py+12,9,"PHASE",SILK))
    o.append(P(f"M{px} {py+ph} L{px+pw} {py}",FAINT,1,extra='stroke-dasharray="3 3"'))
    d=bend/100
    f=amap("saw",d)
    pts=[(px+pw*x/100, py+ph-ph*f(x/100)) for x in range(101)]
    o.append(P(path(pts),BLUE,2.2))
    o.append(T(px+pw-6,py+ph-6,9,"d="+str(bend),BLUE,"end"))
    # wave pane
    wx,wy,ww,wh=180,42,280,70
    o.append(P(f"M{wx} {wy} H{wx+ww} V{wy+wh} H{wx} z",BOX,1.3))
    o.append(T(wx+6,wy+12,9,"WAVE",SILK))
    o.append(P(f"M{wx} {wy+wh/2} H{wx+ww}",FAINT,1))
    ghost=[(wx+ww*x/200, wy+wh/2-wh*0.40*wavept("saw",0,x/100)) for x in range(201)]
    o.append(P(path(ghost),FAINT,1))
    pts=[(wx+ww*x/200, wy+wh/2-wh*0.40*wavept("saw",d,x/100)) for x in range(201)]
    o.append(P(path(pts),LCD,1.8))
    # harmonics pane (the unit's own ADSR is not drawn here)
    ex,ey,ew,eh=180,118,280,66
    o.append(P(f"M{ex} {ey} H{ex+ew} V{ey+eh} H{ex} z",BOX,1.3))
    o.append(T(ex+6,ey+12,9,"HARMONICS",SILK))
    o.append(T(ex+ew-6,ey+12,9,f"d={int(d*100*0.75)} of ceiling {bend}",BLUE,"end"))
    def spec(dd):
        w=[wavept("saw",dd,i/128) for i in range(128)]
        out=[]
        for k in range(1,21):
            re=sum(w[i]*math.cos(2*math.pi*k*i/128) for i in range(128)); im=sum(w[i]*math.sin(2*math.pi*k*i/128) for i in range(128))
            m=math.hypot(re,im)*2/128
            out.append(min(1,max(0,(20*math.log10(max(m,1e-5))+60)/60)))
        return out
    base=ey+eh-6; hg=eh-24; bw=(ew-16)/20
    cur,ceil=spec(d*0.75),spec(d)
    for k in range(20):
        x=ex+8+k*bw
        o.append(f'<rect x="{x+1:.1f}" y="{base-hg*ceil[k]:.1f}" width="{bw-2:.1f}" height="{hg*ceil[k]:.1f}" fill="none" stroke="{FAINT}"/>')
        o.append(f'<rect x="{x+1:.1f}" y="{base-hg*cur[k]:.1f}" width="{bw-2:.1f}" height="{hg*cur[k]:.1f}" fill="{BLUE}"/>')
    o.append(P(f"M{ex+8} {base} H{ex+ew-8}",BOX,1))
    legend(o,False,vals,["BEND","SWEEP","DETUNE","CHORUS"],["WAVE","KEY","DOUBLE","VIB"])
    o.append("</svg>")
    open(f"{OUT}/{fn}","w").write("\n".join(o))

def panel_b(vals,name,fn):
    o=frame(True,"",name)
    bend,wave,sweep,key,det,dbl,cho,vib=vals
    # left pane: wave ring
    px,py,pw,ph=20,42,150,142
    o.append(P(f"M{px} {py} H{px+pw} V{py+ph} H{px} z",BOX,1.3))
    o.append(T(px+6,py+12,9,"WAVE RING",SILK))
    names=["SAW","SQR","PULSE","DBL","S-P","RES1","RES2","RES3"]
    cx,cy,r=px+pw/2,py+ph/2+6,52
    pos=wave/100*8
    for i in range(8):
        a=-math.pi/2+2*math.pi*i/8
        x,y=cx+r*math.cos(a),cy+r*math.sin(a)
        near=abs(((pos-i+4)%8)-4)
        col=RED if near<0.5 else (LCD if near<1.5 else FAINT)
        o.append(f'<circle cx="{x:.1f}" cy="{y:.1f}" r="{9 if near<0.5 else 6}" fill="none" stroke="{BLUE if near<1.5 else FAINT}" stroke-width="1.5"/>')
        o.append(T(x,y+(3 if near<0.5 else 2.6),6.5 if near>=0.5 else 7.5,names[i],LCD if near<1.5 else SILK,"middle"))
    a=-math.pi/2+2*math.pi*pos/8
    o.append(f'<circle cx="{cx+r*math.cos(a):.1f}" cy="{cy+r*math.sin(a):.1f}" r="3.2" fill="{RED}"/>')
    o.append(T(cx,cy+3,9,"morph",SILK,"middle"))
    # wave pane: blended between saw and square at d
    wx,wy,ww,wh=180,42,280,70
    o.append(P(f"M{wx} {wy} H{wx+ww} V{wy+wh} H{wx} z",BOX,1.3))
    o.append(T(wx+6,wy+12,9,"WAVE  (line 1 solid, line 2 dashed)",SILK))
    o.append(P(f"M{wx} {wy+wh/2} H{wx+ww}",FAINT,1))
    d=bend/100; t=(pos%1)
    for k,(dash,sh,wd,col) in enumerate([("",0,1.8,LCD),('stroke-dasharray="4 3"',det/400,1.2,SILK)]):
        pts=[]
        for x in range(201):
            xx=x/100+ sh
            v=lerp(wavept("saw",d,xx),wavept("square",d,xx),t)
            pts.append((wx+ww*x/200, wy+wh/2-wh*0.40*v))
        o.append(P(path(pts),col,wd,extra=dash))
    # key follow + vib / chorus strip
    ex,ey,ew,eh=180,118,280,66
    o.append(P(f"M{ex} {ey} H{ex+ew} V{ey+eh} H{ex} z",BOX,1.3))
    o.append(T(ex+6,ey+12,9,"KEY  ·  DOUBLE  ·  VIB",SILK))
    # key follow: bend vs pitch, line
    kx=ex+10; kw=120
    o.append(T(kx,ey+26,8,"KEY: dull low  ->  bright high",SILK))
    o.append(P(f"M{kx} {ey+58} L{kx+kw} {ey+58-(key/100)*30-8}",OCHRE,2))
    o.append(P(f"M{kx} {ey+58} H{kx+kw}",FAINT,1))
    # double bar
    bx=ex+160
    o.append(T(bx,ey+26,8,"DOUBLE  (line 2 level)",SILK))
    o.append(P(f"M{bx} {ey+38} H{bx+100} V{ey+44} H{bx} z",FAINT,0,fill=FAINT))
    o.append(P(f"M{bx} {ey+38} H{bx+dbl} V{ey+44} H{bx} z",GREY,0,fill=GREY))
    o.append(T(bx,ey+60,8,"VIB depth  "+str(vib),SILK))
    o.append(P(f"M{bx} {ey+63} H{bx+100} V{ey+67} H{bx} z",FAINT,0,fill=FAINT))
    o.append(P(f"M{bx} {ey+63} H{bx+vib} V{ey+67} H{bx} z",RED,0,fill=RED))
    legend(o,True,vals,["BEND","SWEEP","DETUNE","CHORUS"],["WAVE","KEY","DOUBLE","VIB"])
    o.append("</svg>")
    open(f"{OUT}/{fn}","w").write("\n".join(o))

V=[62,18,72,55,57,60,40,10]   # bend wave sweep key detune double chorus vib
panel_a(V,"GLASS KEYS","page-main.svg")
panel_b(V,"GLASS KEYS","page-shift.svg")

# concept: how the global ADSR and DCW relate (old vs new)
o=['<svg xmlns="http://www.w3.org/2000/svg" width="1040" height="380" viewBox="0 0 1040 380">',f'<rect width="1040" height="380" fill="{BG}"/>']
def adsrp(x0,y0,w,h,A,D,S,R):
    xs=[0,A,A+D,0.72,0.72+R]; ys=[0,1,S,S,0]
    return [(x0+w*x,y0-h*y) for x,y in zip(xs,ys)]
o.append(T(30,30,16,"BEFORE: cz 5000 replica",LCD,w=700))
o.append(T(540,30,16,"AFTER: one ADSR, and DCW rides it",LCD,w=700))
# before
pts=adsrp(30,180,380,110,0.08,0.2,0.6,0.25)
o.append(P(path(pts),GREY,2)); o.append(T(30,200,11,"base ADSR (amp, applied after the engine)",GREY))
dca=[(30+380*x,180-110*y) for x,y in [(0,0),(0.03,1),(0.18,0.8),(0.35,0.55),(0.6,0.25),(0.72,0.25),(0.9,0)]]
o.append(P(path(dca),RED,1.6,extra='stroke-dasharray="5 3"')); o.append(T(30,216,11,"engine DCA, 8 steps  -> two amp envelopes fight",RED))
dcw=[(30+380*x,330-90*y) for x,y in [(0,0),(0.04,1),(0.15,0.6),(0.3,0.4),(0.5,0.26),(0.72,0.26),(0.9,0)]]
o.append(P(path(dcw),BLUE,2)); o.append(T(30,262,11,"engine DCW, 8 steps x 2 lines  -> a menu of 32 points",BLUE))
# after
ax=540; 
pts=adsrp(ax,180,380,110,0.08,0.2,0.6,0.25)
o.append(P(path(pts),GREY,2)); o.append(T(ax,200,11,"the unit's ADSR: amp, as for every engine",GREY))
for s,col,lab in [(1.0,BLUE,"SWEEP +: bright attack, closes as ADSR decays"),(0.0,OCHRE,"SWEEP 0: static bend"),(-1.0,"#6FA39A","SWEEP -: opens as it sustains (swell)")]:
    pass
o.append(T(ax,230,11,"BEND = ceiling. SWEEP = how much of the ADSR shape DCW borrows:",SILK))
y0=330
for k,(s,col,lab) in enumerate([(1.0,BLUE,"SWEEP +100"),(0.5,BLUE,"SWEEP +50"),(0.0,OCHRE,"SWEEP 0"),(-1.0,"#6FA39A","SWEEP -100")]):
    yy=252+k*26
    A,D,S,R=0.08,0.2,0.6,0.25
    def a(t):
        if t<A: return t/A
        if t<A+D: return 1-(1-S)*(t-A)/D
        if t<0.72: return S
        return S*max(0,1-(t-0.72)/R)
    seg=[]
    for i in range(101):
        t=i/100; amp=a(t)
        if s>=0: v=(1-s)+s*amp
        else: v=(1+s)+(-s)*(1-amp)*0.9
        if t>0.72 and s<0: v=v
        seg.append((ax+380*t, yy+20-18*v*0.9))
    o.append(P(path(seg),col,1.8)); o.append(T(ax+388,yy+16,10,lab,col))
o.append('</svg>')
open(f"{OUT}/adsr-relation.svg","w").write("\n".join(o))
