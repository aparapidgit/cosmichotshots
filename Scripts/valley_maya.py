import os,json
import maya.standalone as standalone
standalone.initialize(name='python')
import maya.api.OpenMaya as om
import maya.cmds as cmds
root=os.path.dirname(os.path.abspath(__file__))
scene=os.path.join(os.path.dirname(root),'FrydisValley_V5.ma')
cmds.file(new=True,force=True)
cmds.currentUnit(linear='cm')
with open(os.path.join(root,'source.json')) as fp: data=json.load(fp)
for name,(v,f,c) in sorted(data.items()):
 fn=om.MFnMesh()
 obj=fn.create([om.MPoint(100*x,100*z,100*y) for x,y,z in v],[3]*len(f),[i for a,b,d in f for i in (a,d,b)])
 fn=om.MFnMesh(om.MFnDagNode(obj).child(0))
 tr=cmds.rename(om.MFnDagNode(obj).fullPathName(),name)
 shape=cmds.listRelatives(tr,shapes=True)[0]
 cmds.sets(shape,edit=True,forceElement='initialShadingGroup')
 cmds.polyColorSet(shape,create=True,colorSet='ValleyColor',representation='RGBA')
 fn.setCurrentColorSetName('ValleyColor')
 fn.setVertexColors([om.MColor([r,g,b,1.0]) for r,g,b in c],list(range(len(c))))
 cmds.setAttr(shape+'.displayColors',1)
 cmds.xform(tr,centerPivots=True)
 if name.startswith('Rotor'):
  cmds.xform(tr,pivots=[(v[0][0]+v[4][0])*50,v[0][2]*100+285,v[0][1]*100],worldSpace=True)
for cam in ['persp','top','front','side']:
 cmds.setAttr(cam+'Shape.farClipPlane',1000000)
cmds.select(all=True);cmds.viewFit('persp');cmds.viewFit('top');cmds.select(clear=True)
cmds.file(rename=scene);cmds.file(save=True,type='mayaAscii')
cmds.file(scene,open=True,force=True)
result={}
for name in data:
 sel=om.MSelectionList();sel.add(name);path=sel.getDagPath(0);path.extendToShape();mesh=om.MFnMesh(path)
 v=[(round(p.x/100,4),round(p.z/100,4),round(p.y/100,4)) for p in mesh.getPoints(om.MSpace.kWorld)]
 ids=list(mesh.getVertices()[1]);f=list(zip(ids[::3],ids[2::3],ids[1::3]))
 c=[(round(p.r,3),round(p.g,3),round(p.b,3)) for p in mesh.getVertexColors()]
 assert len(v)==len(data[name][0]) and len(f)==len(data[name][1]) and len(c)==len(v)
 result[name]=v,f,c
with open(os.path.join(root,'maya.json'),'w') as fp:json.dump(result,fp,separators=(',',':'))
print('MAYA CHECK',len(result),sum(len(m[1]) for m in result.values()))
standalone.uninitialize()


