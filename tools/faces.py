import cv2,sys,subprocess,numpy as np
O='/home/claude/raw/';T=[];C=[(60,60,255),(255,200,0),(0,200,0),(255,0,255),(0,220,255),(255,255,255),(255,255,0),(0,0,255),(0,255,255),(255,255,255)]
for n in sys.argv[2:]:
    r=subprocess.run([sys.argv[1],O+n+'.raw','960','720'],capture_output=True,text=True);  a=cv2.imdecode(np.fromfile(O+n+'.jpg','u1'),1); a=cv2.resize(a,(480,360)); a=(a*.6).astype('u1')
    for l in r.stdout.split('\n')[1:][-(1 if n[0]!='p' else 7):]:
        q=l.split()
        if q: P=np.array(q[3:],float).reshape(-1,2)/2; cv2.polylines(a,[(P*8).astype(int)],True,C[int(q[0])],2 if float(q[1])>.45 else 1,cv2.LINE_AA,3)
    cv2.putText(a,n,(6,20),0,.6,(255,255,255),2); T.append(a)
while len(T)%4: T.append(T[0]*0)
cv2.imwrite('/home/claude/look/finds.jpg',np.vstack([np.hstack(T[i:i+4]) for i in range(0,len(T),4)]))
