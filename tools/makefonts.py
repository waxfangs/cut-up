# letters as outlines, so any size prints clean: makes fonts.h
from fontTools.ttLib import TTFont
from fontTools.pens.recordingPen import DecomposingRecordingPen
FD=[('ANTON','/usr/share/fonts/truetype/google-fonts/ofl/anton/Anton-Regular.ttf'),('HEROS','/usr/share/texmf/fonts/opentype/public/tex-gyre/texgyreheroscn-bold.otf')]
CH=[chr(c) for c in range(32,127)]; o='/* made by tools/makefonts.py. Anton (OFL) and TeX Gyre Heros Cn Bold (GUST), see licenses/ */\n'; pts=[];ends=[];G=[]
for nm,p in FD:
    f=TTFont(p); gs=f.getGlyphSet(); cm=f.getBestCmap(); u=f['head'].unitsPerEm
    for c in CH:
        g=gs[cm.get(ord(c),'space')]; pen=DecomposingRecordingPen(gs); g.draw(pen); e0=len(ends); cur=None
        for op,a in pen.value:
            if op=='moveTo': cur=a[0]; pts.append(cur)
            elif op=='lineTo': cur=a[0]; pts.append(cur)
            elif op=='qCurveTo':
                P=list(a); q=[]
                for i in range(len(P)-1): e=P[i+1] if i==len(P)-2 else ((P[i][0]+P[i+1][0])/2,(P[i][1]+P[i+1][1])/2); q.append((P[i],e))
                for k,e in q:
                    for t in (.25,.5,.75,1): pts.append(tuple((1-t)**2*cur[j]+2*t*(1-t)*k[j]+t*t*e[j] for j in(0,1)))
                    cur=e
            elif op=='curveTo':
                A,B,E=a
                for t in (.17,.34,.5,.67,.84,1): pts.append(tuple((1-t)**3*cur[j]+3*t*(1-t)**2*A[j]+3*t*t*(1-t)*B[j]+t**3*E[j] for j in(0,1)))
                cur=E
            elif op in('closePath','endPath'): ends.append(len(pts))
        G.append((e0,len(ends),round(g.width*1000/u)))
    pts=[(x,y) if isinstance(x,int) and False else (x,y) for x,y in pts]
    # everything to 1000 per em
    if nm=='ANTON': k0=len(pts); pts=[(x*1000/u,y*1000/u) for x,y in pts]
    else: pts=pts[:k0]+[(x*1000/u,y*1000/u) for x,y in pts[k0:]]
o+='static const short FPT[][2]={'+','.join('{%d,%d}'%(round(x),round(y)) for x,y in pts)+'};\nstatic const unsigned short FEND[]={'+','.join(map(str,ends))+'};\nstatic const struct { unsigned short a,b; short w; } FGL[2][95]={{'+','.join('{%d,%d,%d}'%g for g in G[:95])+'},{'+','.join('{%d,%d,%d}'%g for g in G[95:])+'}};\n'
open('fonts.h','w').write(o); print(len(pts),len(o))
