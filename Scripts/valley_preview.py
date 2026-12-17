import struct,zlib,math,json,os
os.chdir(os.path.dirname(os.path.abspath(__file__)))
data=json.load(open('maya.json'))
W,H=1152,720
pix=bytearray(W*H*3);Z=[-1e6]*(W*H)
for name,(v,f,c) in data.items():
 p=[(x+576,y+556-.29*z,z) for x,y,z in v]
 for i,j,k in f:
  x,y,z=p[i];X,Y,A=p[j];u,vv,B=p[k]
  a=X-x;b=Y-y;d=u-x;e=vv-y;det=a*e-b*d
  if abs(det)<1e-8:continue
  nx=b*(B-z)-e*(A-z);ny=d*(A-z)-a*(B-z)
  lum=.48+.55*max(0,(det-.32*nx-.43*ny)/math.hypot(nx,ny,det)/1.14)
  color=bytes([min(255,round((c[i][l]+c[j][l]+c[k][l])*85*lum)) for l in range(3)])
  for h in range(max(0,math.ceil(min(y,Y,vv))),min(H,int(max(y,Y,vv))+1)):
   for w in range(max(0,math.ceil(min(x,X,u))),min(W,int(max(x,X,u))+1)):
    s=((w-x)*e-(h-y)*d)/det;t=((h-y)*a-(w-x)*b)/det
    if min(s,t,1-s-t)<-1e-7:continue
    l=h*W+w;zz=z+s*(A-z)+t*(B-z)
    if zz>Z[l]:Z[l]=zz;pix[3*l:3*l+3]=color
def ch(a,b):return struct.pack('>I',len(b))+a+b+struct.pack('>I',zlib.crc32(a+b))
open('../FrydisValley_V5.png','wb').write(b'\x89PNG\r\n\x1a\n'+ch(b'IHDR',struct.pack('>IIBBBBB',W,H,8,2,0,0,0))+ch(b'IDAT',zlib.compress(b''.join(b'\0'+pix[i:i+3*W] for i in range(0,len(pix),3*W))))+ch(b'IEND',b''))
