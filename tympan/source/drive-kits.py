import json,os,struct,sys,pathlib
sys.path.insert(0,os.path.expanduser('~/workspace/op1f-packs/tympan-slots/emu'))
from make_aif import aif
src=pathlib.Path.home()/"workspace/op1f-packs/tympan-v14.4-handoff/drum/tympan"
out=pathlib.Path.home()/"workspace/op1f-packs/tympan-drive/prototype/B-drive/kits-tympan"; out.mkdir(parents=True,exist_ok=True)
def danch(i): return 16 if i==29 else 12 if i in (5,10,17,28) else 20
n=0
for f in sorted(src.glob("*.aif")):
 d=f.read_bytes(); i=d.find(b'APPL'); ln=struct.unpack('>I',d[i+4:i+8])[0]; m=json.loads(d[i+12:i+8+ln])
 v=m['op1f_more']['engine']['values']; assert len(v)==9,v
 m['op1f_more']['engine']['values']=v+[danch(v[4])]
 data=aif(m,1.0); (out/f.name).write_bytes(data); n+=1
 print(f.name,m['op1f_more']['engine']['values'])
print(n,"kits")
