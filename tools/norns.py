# norns.py out.png cols name...  the last sheet's characters as the norns would show them
import sys,numpy as np
from PIL import Image
F3={c:r for c,r in zip("ABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789.-, '&","25755 65656 34443 65556 74647 74644 34553 55755 72227 11152 55655 44447 57755 65555 25552 65644 25563 65655 34216 72222 55557 55552 55775 55255 55222 71247 75557 26227 61247 61216 55711 74616 34652 71222 25252 25316 00002 00700 00024 00000 22000 25253".split())}
def px(a,t,x,y,v,k):
    for c in t:
        for j,r in enumerate(F3.get(c,'00000')):
            for i in range(3):
                if int(r)>>(2-i)&1: a[y+j*k:y+j*k+k,x+i*k:x+i*k+k]=v
        x+=4*k
out,C=sys.argv[1],int(sys.argv[2]); L=[l.split('|') for l in open(sys.argv[3])]; S=np.fromfile('/tmp/small.raw','u1').reshape(-1,64,64); T=[]
for l,s in zip(L,S):
    a=np.zeros((64,128),int); Y,X=np.mgrid[0:64,0:128]; a[X<66-Y//16]=7; a[(np.hypot(X-32,Y-30)<27)&(X<62)]=11; v=s!=255; q=a[:,:64]; q[v]=s[v]
    y=6; W=l[4].split(); R=[]
    for w in W:
        if R and len(R[-1])+1+len(w)<=7: R[-1]+=' '+w
        else: R.append(w)
    for w in R[:4]:
        while w and y<44: k=2 if len(w)<=7 else 1; m=7 if k==2 else 14; px(a,w[:m],70,y,15 if w not in('THE',) else 8,k); w=w[m:]; y+=13 if k==2 else 8
    a[50,70:124]=5; st=l[8].split(); px(a,'VOL '+st[1],70,55,6,1); px(a,'WT '+st[3],104,55,6,1)
    t=(a[:64,:128]/15.)[...,None]*np.array([236,244,255.]); t[a[:64,:128]==0]=(5,6,9); b=np.kron(t,np.ones((5,5,1))); b[4::5]*=.82; b[:,4::5]*=.82; T.append(np.pad(b,((6,6),(6,6),(0,0))))
while len(T)%C: T.append(T[0]*0)
Image.fromarray(np.vstack([np.hstack(T[i:i+C]) for i in range(0,len(T),C)]).clip(0,255).astype('u1')).save(out)
