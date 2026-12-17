from math import *
from pathlib import Path
root=Path(__file__).parent/'level_tracks'
def curve(p,*parts):
 out=[p]
 for a,b,c in parts:
  for i in range(1,201):
   t=i/200;u=1-t
   out.append(tuple(u**3*p[j]+3*u*u*t*a[j]+3*u*t*t*b[j]+t**3*c[j] for j in range(2)))
  p=c
 return out
P=curve((792,726),((990,726),(1060,726),(1160,726)),((1480,726),(1540,400),(1380,216)),((1170,-26),(913,148),(733,356)),((590,521),(540,432),(388,350)),((117,204),(-50,546),(211,683)),((293,726),(480,726),(792,726)))
Q=curve(P[400],((1275,128),(1240,320),(1030,320)),((883,320),(818,258),P[600]))
def distances(p):
 d=[0]
 for a,b in zip(p,p[1:]):d.append(d[-1]+dist(a,b))
 return d
S=distances(P);R=distances(Q);scale=2397.9/S[-1]
def height(s):return 22.5*(1-cos(2*pi*s/2397.9))
def width(s):return 60-20*max(0,min(1,(s-65)/110,(1840-s)/110))
def save(p,d,file,branch):
 with (root/'data'/file).open('w') as f:
  print('x,y,z,width,air',file=f)
  for (x,y),s in zip(p,d):
   station=(S[400]+s/d[-1]*(S[600]-S[400]) if branch else s)*scale
   print('%.6f,%.6f,%.6f,%.3f,0'%((x-792)*scale,(y-726)*scale,height(station),32 if branch else width(station)),file=f)
if __name__=='__main__':
 save(P,S,'01_main.csv',False);save(Q,R,'01_shortcut.csv',True)
 print(scale,[round(s*scale) for s in S[::200]],R[-1]*scale)
 (root/'track_01.py').write_text(f'''NAME="Track_L01"
DISPLAY_NAME="Frydis Valley"
ROAD_WIDTH_M=60.0
ROAD_COLOUR="#d6b79b"
DEFAULT_LAPS=3
THEME="ValleyV5"
CENTRE_LINE="01_main.csv"
BRANCHES=[dict(points="01_shortcut.csv",leave_at={S[400]*scale},join_at={S[600]*scale})]
LEFT=RIGHT=[(2170,2910,("ShortGrass",12)),(1400,1910,("Grass",12))]
TUNNELS=[]
ZONES=[("TurboHub",300,0),("EnergyDock",900,8),("TurboHub",1010,6),("TurboHub",1460,0),("TurboHub",2110,0)]
BOXES=[150,490,650,1075,1560,2040]
''')




