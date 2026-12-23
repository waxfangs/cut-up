# sheet.py out.jpg cols W H name:seed ...  -> names printed under each, like the wall
import sys,subprocess,numpy as np
from PIL import Image,ImageDraw,ImageFont
out,C,W,H=sys.argv[1],int(sys.argv[2]),int(sys.argv[3]),int(sys.argv[4]);A=sys.argv[5:];R=(len(A)+C-1)//C
BIN='/tmp/sheet_a' if '-a' in A else '/tmp/sheet'; A=[a for a in A if a!='-a'];R=(len(A)+C-1)//C
r=subprocess.run([BIN,'/tmp/s.raw',str(W),str(H),str(C),str(R)]+['/home/claude/raw/'+a.split(':')[0]+'.raw:'+a.split(':')[1] for a in A],capture_output=True,text=True); print(r.stderr[:3000]); 
im=Image.fromarray(np.fromfile('/tmp/s.raw','u1').reshape(R*H,C*W,3)); d=ImageDraw.Draw(im); F='/usr/share/fonts/truetype/google-fonts/ofl/anton/Anton-Regular.ttf'
INK=[(0xec,0xe8,0xde),(0x1c,0x1a,0x20)]
for a,l in zip(A,r.stdout.splitlines()):
    x,y,bg,n=l.split('|')[:4]; s=int(H*.085); 
    while ImageFont.truetype(F,s).getlength(n)>W*.9: s-=1
    d.text((int(x)+W*.05,int(y)+H*.955),n,font=ImageFont.truetype(F,s),fill=INK[0 if int(bg) in(1,2,5) else 1],anchor='ls')
im.save(out,quality=92); open(out+'.txt','w').write('\n'.join(a+'|'+l for a,l in zip(A,r.stdout.splitlines())))
