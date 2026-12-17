import unreal as u,collections
world=u.EditorLoadingAndSavingUtils.load_map('/Game/Maps/Track_L01')
sub=u.get_editor_subsystem(u.EditorActorSubsystem)
counts=collections.Counter()
for a in sub.get_all_level_actors():
 n=a.get_actor_label()
 if isinstance(a,u.StaticMeshActor):
  m=a.static_mesh_component
  if n.startswith('FV5_'):
   assert m.static_mesh and m.get_material(0)
   counts['art']+=1
  if m.get_editor_property('visible'):counts[n.split('_')[0]]+=1
 else:counts[a.get_class().get_name()]+=1
u.log_warning('FV5 VERIFY '+str(counts))
assert counts['art']==18
for i in range(12):
 name='/Game/Data/Adventure/DA_AdventureLevel_S%d_L%d'%(1+i//4,1+i%4)
 a=u.EditorAssetLibrary.load_asset(name);t=a.get_editor_property('track')
 assert t.get_name()=='DA_Track_L%02d'%(i+1)
 u.log_warning('FV5 LEVEL %d %s %d'%(i+1,t.get_name(),a.get_editor_property('num_laps')))
u.log_warning('FV5 VERIFIED')
