from math import *
from random import Random
import json,os
import build_level_track as kit
t=kit.load_track('track_01')
rng=Random(31);U=rng.uniform
models={}
def group(name):
 global v,f,c
 v,f,c=models.setdefault(name,([],[],[]))
def point(p,col,k=1):
 v.append([round(q,4) for q in p]);c.append([round(min(1,int(col[i:i+2],16)/255*k),3) for i in (0,2,4)])
 return len(v)-1
def quad(a,b,d,e):
 f.extend([(a,b,d),(a,d,e)])
def tube(A,B,r,s,col,n=9):
 axis=[b-a for a,b in zip(A,B)];L=hypot(*axis);x,y,z=[a/L for a in axis]
 h=hypot(x,y);a=(-y/h,x/h,0) if h else (1,0,0);b=(-z*a[1],z*a[0],x*a[1]-y*a[0])
 start=len(v)
 for p,R in [(A,r),(B,s)]:
  for i in range(n):
   u=tau*i/n;point([p[j]+R*(a[j]*cos(u)+b[j]*sin(u)) for j in range(3)],col,1+.07*cos(u))
 for i in range(n):
  l=start+i;m=start+(i+1)%n;quad(l,m,m+n,l+n)
 for i in range(1,n-1):f.extend([(start,start+i+1,start+i),(start+n,start+n+i,start+n+i+1)])
def rock(x,y,z,w,d,H,col,n=9):
 start=len(v)
 for j,(u,k) in enumerate([(-.95,.37),(-.48,.89),(.15,1),(.74,.72),(.99,.29)]):
  for i in range(n):
   angle=tau*(i+.23*(j%2))/n;r=U(.84,1.13)*k
   point((x+w*r*cos(angle),y+d*r*sin(angle),z+H*(u+U(-.1,.1))),col,U(.88,1.08)*(.72+j*.083))
  if j:
   for i in range(n):
    a=start+(j-1)*n+i;b=start+(j-1)*n+(i+1)%n;quad(a,b,b+n,a+n)
 for i in range(1,n-1):f.extend([(start,start+i+1,start+i),(start+4*n,start+4*n+i,start+4*n+i+1)])
roads=[[(x,y,t.height(s),t.half_width(s)) for s,x,y,*_ in t.samples],[(x,y,z,16) for (_,x,y,_),z in zip(t.branches[0]['points'],t.branches[0]['heights'])]]
ref=[]
for k,path in enumerate(roads):
 group(['Road_Main','Road_Blossom'][k])
 ref.extend(path[::4 if not k else 2])
 for i,(x,y,z,w) in enumerate(path if k else path+[path[0]]):
  prev=path[max(i-1,0) if k else (i-1)%len(path)];nxt=path[min(i+1,len(path)-1) if k else (i+1)%len(path)]
  a=atan2(nxt[1]-prev[1],nxt[0]-prev[0])
  for side in [-1,1]:m=point((x-side*w*sin(a),y+side*w*cos(a),z+.015*k),'D6B79B')
  if i:quad(m-3,m-1,m,m-2)
def river(y):return -370+50*sin((y+80)/65)
def water(y):return 1-.074*y
def sat(x):return min(1,max(0,x))
def ground(x,y):
 q=sorted((((x-a)**2+(y-b)**2,z,w) for a,b,z,w in ref[::2]),key=lambda a:a[0])[:5]
 ds,z,w=q[0];d=sqrt(ds)-w
 # Smooth elevation over the interior of the valley.
 near=sum(p[1] for p in q)/len(q)
 smooth=total=0
 for X,Y,Z,W in ref[::5]:
  weight=1/(((X-x)**2+(Y-y)**2+100)**2.5)
  smooth+=Z*weight
  total+=weight
 mix=sat((d-4)/32)
 z=near+(smooth/total-near)*mix*mix*(3-2*mix)
 h=z-.72+sat((d-6)/45)*(7+5*sin(x/24)*cos(y/35)+6*sin((x-y)/46))+max(0,d-76)*.34
 sand=((x-310)/98)**2+((y+142)/79)**2
 if sand<1:h+=sat((d-7)/24)*(1-sand)*(11+6*sin(x/10+y/13))
 r=abs(x-river(y))
 if y>-410 and r<28:h+=(water(y)-3-h)*sat((28-r)/13)
 return h,d,sand,r
group('Meadows')
for j,y in enumerate(range(-720,301,5)):
 for i,x in enumerate(range(-800,801,5)):
  z,d,s,r=ground(x,y)
  col='D3AF79' if d<3 else 'B9BD61' if d<7 else 'EBC079' if s<1 else '83B941' if d<55 else '66A042'
  m=point((x,y,z),col,U(.94,1.04)+.10*sin(x/13)*cos(y/16))
  if i and j:quad(m-322,m-321,m,m-1)
group('River')
for y in range(-410,301,3):
 for i in range(9):
  x=river(y)+(i-4)*4
  m=point((x,y,water(y)+U(-.12,.12)), '74E3D6' if i in (0,8) else '24BFC0',U(.92,1.09))
  if i and y>-410:quad(m-10,m-9,m,m-1)
group('Falls')
x=river(-410)
for i in range(23):
 a=x+U(-33,33);rock(a,-424,U(37,52),11,15,23,'988578')
for i in range(17):
 a=x+2*i-16;tube((a,-412,64+U(0,2)),(a,-402,30),1.6,2.1,rng.choice(['B3F3EE','8FDDE7','DBFCFA']))
 rock(a,-401,31,4,5,2,'C6FFFC',6)
group('StoneArch')
x,y,z,w=roads[0][1460];ang=t.samples[1460][3]
for i in range(19):
 a=pi*i/18;r=34*cos(a);h=32*sin(a)
 X=x-r*sin(ang);Y=y+r*cos(ang)
 rock(X,Y,z+h,8,8,8,rng.choice(['B09B86','C3A781','AD9578']))
 if i%2==0:rock(X,Y,z+h+6,7,6,3,'8BAD43')
group('Blossom')
x,y=225,-350;z=ground(x,y)[0]-2
p=(x,y,z)
for i in range(6):
 a=i*tau/6;tube((x+14*cos(a),y+13*sin(a),z+1),(x,y,z+9),1,5,'744132')
for dx,dy,h,r,s in [(5,0,13,7,5),(-2,2,24,5,4),(2,0,33,4,2)]:
 q=(x+dx,y+dy,z+h);tube(p,q,r,s,'794136');p=q
for i in range(18):
 a=i*2.4;R=U(12,33);X=x+R*cos(a);Y=y+R*sin(a);H=z+49-R*.52+U(-4,4)
 b=((X+x)/2,(Y+y)/2,H-11)
 tube((x,y,z+21),b,2.7,1.5,'753C32');tube(b,(X,Y,H),1.6,.8,'71392E')
 for j in range(5):rock(X+U(-7,7),Y+U(-6,6),H+U(-3,5),U(7,12),9,7,rng.choice(['F987B4','FFBDCF','F96B99','FFADC8']))
for i,(x,y) in enumerate([(38,95),(159,124),(250,79),(372,54),(511,10)]):
 group('Turbine_%02d'%i);z=ground(x,y)[0]-3;H=z+62
 tube((x,y,z),(x,y,H),3.5,1.45,'EBEDE5',14);tube((x,y-5,H),(x,y+6,H),2.4,2.8,'D7E0DA')
 group('Rotor_%02d'%i);rock(x,y-6,H,3,3,3,'EFF4F5')
 for j in range(3):
  a=.4+i*.6+j*tau/3
  def blade(r,d):return (x+r*cos(a)-d*sin(a),y-6,H+r*sin(a)+d*cos(a))
  tube(blade(0,0),blade(8,0),.85,1.65,'E8F2F4')
  tube(blade(8,0),blade(31,-3),1.65,.18,'FFFFFF')
group('Wilds')
for i in range(1100):
 x=U(-690,680);y=U(-600,180);z,d,s,r=ground(x,y)
 if d<20 or r<27 or s<1 or hypot(x-225,y+350)<52:continue
 k=U(1,6)
 if i%4==0:
  tube((x,y,z-2),(x,y,z+2*k),.34*k,.23*k,'775638',6)
  rock(x,y,z+2.3*k,1.6*k,1.5*k,1.7*k,rng.choice(['438548','5C983A','8DBA35']),7)
 elif i%13==0:
  for j in range(3):tube((x+j*1.8,y,z-1),(x+j*3,y,z+U(3,10)),1.8,.08,'AE8AE6',5)
 else:rock(x,y,z-.5,k*1.6,k,k*.88,rng.choice(['9AAB41','78A639','B29C7D','9ABF3C']),6)
group('Flowers')
for i in range(420):
 x,y=U(-550,520),U(-480,80);z,d,s,r=ground(x,y)
 if d<8 or r<24 or s<1:continue
 for j in range(6):
  X=x+U(-3,3);Y=y+U(-2,2)
  rock(X,Y,z+.62,.55,.55,.52,['FFFFFF','FFD33D','719CF7'][i%3],5)
group('Grid')
for i in range(40):
 for j in range(3):
  m=len(v)
  for a,b in [(0,0),(1,0),(1,1),(0,1)]:point(((j+a-1.5)*1.5,(i+b)*1.5-30,.08),'F8F8ED' if (i+j)%2 else '172234')
  quad(m,m+1,m+2,m+3)
for name,(v,f,c) in models.items():print(name,len(v),len(f))
with open(os.path.join(os.path.dirname(__file__),'source.json'),'w') as out:json.dump(models,out,separators=(',',':'))

