import unreal as u,os,json
D='/Game/FrydisValley'
E=u.EditorAssetLibrary
E.make_directory(D)
level='/Game/Maps/Track_L01'
world=u.EditorLoadingAndSavingUtils.load_map(level)
assert world
sub=u.get_editor_subsystem(u.EditorActorSubsystem)
with open(os.path.join(os.path.dirname(__file__),'maya.json')) as fp:models=json.load(fp)
path=D+'/M_Valley'
if E.does_asset_exist(path):mat=E.load_asset(path)
else:
 mat=u.AssetToolsHelpers.get_asset_tools().create_asset('M_Valley',D,u.Material,u.MaterialFactoryNew())
 mat.set_editor_property('two_sided',True)
 ml=u.MaterialEditingLibrary
 col=ml.create_material_expression(mat,u.MaterialExpressionVertexColor,-450,0)
 assert ml.connect_material_property(col,'',u.MaterialProperty.MP_BASE_COLOR)
 ml.recompile_material(mat)
 assert E.save_loaded_asset(mat)
for a in sub.get_all_level_actors():
 label=a.get_actor_label()
 if label.startswith(('KerbL_','KerbR_','FV5_')):sub.destroy_actor(a)
 elif label.startswith(('WallL_','WallR_','BranchWall','GroundL_','GroundR_')):
  a.static_mesh_component.set_editor_property('visible',False)
  a.static_mesh_component.set_editor_property('hidden_in_game',True)
for name,(verts,faces,colors) in models.items():
 if name.startswith('Road_'):continue
 asset=D+'/SM_'+name
 origin=[0,0,0]
 if name.startswith('Rotor'):
  origin=[sum(v[k] for v in verts[:45])/45 for k in range(3)]
 if E.does_asset_exist(asset):sm=E.load_asset(asset)
 else:
  mesh=u.DynamicMesh()
  buf=u.GeometryScriptSimpleMeshBuffers()
  buf.set_editor_property('vertices',[u.Vector(*[(p[k]-origin[k])*100 for k in range(3)]) for p in verts])
  buf.set_editor_property('triangles',[u.IntVector(i,k,j) for i,j,k in faces])
  buf.set_editor_property('vertex_colors',[u.LinearColor(r**2.2,g**2.2,b**2.2,1) for r,g,b in colors])
  buf.set_editor_property('uv0',[u.Vector2D(p[0]/20,p[1]/20) for p in verts])
  u.GeometryScript_MeshEdits.append_buffers_to_mesh(mesh,buf)
  u.GeometryScript_Normals.recompute_normals(mesh,u.GeometryScriptCalculateNormalsOptions())
  opts=u.GeometryScriptCreateNewStaticMeshAssetOptions()
  sm,outcome=u.GeometryScript_NewAssetUtils.create_new_static_mesh_asset_from_mesh(mesh,asset,opts)
  assert sm,name
  sm.set_material(0,mat)
  E.save_loaded_asset(sm,False)
 actor=sub.spawn_actor_from_class(u.StaticMeshActor,u.Vector(*[100*q for q in origin]))
 actor.set_actor_label('FV5_'+name);actor.set_folder_path('FrydisValley/Art')
 comp=actor.static_mesh_component
 comp.set_static_mesh(sm);comp.set_material(0,mat)
 comp.set_collision_enabled(u.CollisionEnabled.NO_COLLISION)
 u.log_warning('FV5 imported '+name)
assert u.EditorLoadingAndSavingUtils.save_map(world,level)
u.log_warning('FV5 SAVED')
