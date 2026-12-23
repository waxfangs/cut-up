# turns OpenCV's small frontal face cascade (lbpcascade_frontalface_opencv.xml, 3-clause BSD, ships with scikit-image) into facetab.h
import re,sys
s=open(sys.argv[1]).read(); st=s[s.index('<stages>'):s.index('<features>')]; S=[];W=[]
for b in st.split('<stageThreshold>')[1:]:
    th=float(b[:b.index('<')]); N=re.findall(r'<internalNodes>(.*?)</internalNodes>\s*<leafValues>(.*?)</leafValues>',b,re.S); S.append((len(N),th))
    for n,l in N: n=[int(q) for q in n.split()]; l=[float(q) for q in l.split()]; W.append((n[2],l,n[3:]))
F=[[int(q) for q in r.split()[:4]] for r in re.findall(r'<rect>(.*?)</rect>',s[s.index('<features>'):],re.S)]
o='/* a small face finder\'s knowledge. From OpenCV lbpcascade_frontalface, see licenses/OpenCV-BSD.txt. Made by tools/makeface.py */\n'
o+='static const struct { short n; float t; } FSTAGE[]={'+','.join('{%d,%.6ff}'%q for q in S)+'};\n'
o+='static const struct { short f; float a,b; int s[8]; } FWEAK[]={'+',\n'.join('{%d,%.6ff,%.6ff,{%s}}'%(f,l[0],l[1],','.join('(int)0x%08xu'%(q&0xffffffff) for q in n)) for f,l,n in W)+'};\n'
o+='static const unsigned char FRECT[][4]={'+','.join('{%d,%d,%d,%d}'%tuple(f) for f in F)+'};\n#define NSTAGE %d\n'%len(S)
open('facetab.h','w').write(o); print(len(S),len(W),len(F),len(o))
