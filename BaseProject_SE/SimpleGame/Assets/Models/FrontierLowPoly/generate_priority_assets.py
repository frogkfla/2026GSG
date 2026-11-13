import bpy, math, json, os
from mathutils import Vector

OUT=os.path.dirname(os.path.abspath(__file__))
def clear():
    bpy.ops.object.select_all(action='SELECT'); bpy.ops.object.delete(use_global=False)
    for d in bpy.data.collections:
        if d.name!='Collection': bpy.data.collections.remove(d)
    col=bpy.data.collections.get('Collection')
    if col: col.name='PRIORITY_ASSETS'

def mat(name, color):
    m=bpy.data.materials.new(name); m.diffuse_color=(*color,1); return m
M={n:mat('MAT_'+n,c) for n,c in {
 'SoilDry':(.30,.20,.13),'SoilTurned':(.22,.13,.09),'SoilWet':(.12,.20,.19),'Leaf':(.30,.46,.19),
 'LeafLight':(.55,.67,.26),'LeafDark':(.16,.29,.14),'Wood':(.30,.19,.12),'WoodLight':(.49,.33,.20),
 'Stone':(.34,.35,.32),'StoneLight':(.51,.50,.42),'Ruins':(.28,.31,.27),'Water':(.18,.40,.43),
 'Blue':(.22,.49,.58),'Gold':(.77,.55,.22),'Mole':(.35,.22,.16),'MoleLight':(.57,.39,.28),
 'MoleDark':(.20,.12,.10),'Claw':(.82,.73,.56),'Eye':(.88,.61,.19),'Boss':(.28,.37,.32),
 'BossLight':(.48,.53,.43),'BossDark':(.15,.23,.22),'Glow':(.71,.75,.34),'Red':(.58,.22,.13)
}.items()}
# Keep viewport, offline render and glTF baseColorFactor on the same authored palette.
for material in M.values():
    material.use_nodes=True
    shader=material.node_tree.nodes.get('Principled BSDF')
    if shader:
        shader.inputs['Base Color'].default_value=material.diffuse_color
        shader.inputs['Roughness'].default_value=.82
def move_col(obj,col):
    for c in list(obj.users_collection): c.objects.unlink(obj)
    col.objects.link(obj)
def mesh_obj(name, verts, faces, material, col):
    me=bpy.data.meshes.new(name+'_MeshData'); me.from_pydata(verts,[],faces); me.materials.append(material); me.update()
    ob=bpy.data.objects.new(name,me); col.objects.link(ob); return ob
def name_mesh_data(obj,mesh_name):
    if obj.type=='MESH': obj.data.name=mesh_name
    return obj
def ico(name,loc,scale,material,col,sub=1):
    bpy.ops.mesh.primitive_ico_sphere_add(subdivisions=sub,radius=1,location=loc); o=bpy.context.object; o.name=name; o.scale=scale; name_mesh_data(o,name); o.data.materials.append(material); move_col(o,col); return o
def cube(name,loc,scale,material,col,bevel=0):
    bpy.ops.mesh.primitive_cube_add(size=1,location=loc); o=bpy.context.object; o.name=name; o.dimensions=scale; bpy.ops.object.transform_apply(location=False,rotation=False,scale=True); name_mesh_data(o,name); o.data.materials.append(material); move_col(o,col)
    if bevel:
        mod=o.modifiers.new('LowPoly_Chamfer','BEVEL'); mod.width=bevel; mod.segments=1
        o.modifiers.new('Weighted_Normals','WEIGHTED_NORMAL')
    return o
def cone(name,loc,r1,r2,depth,material,col,vertices=6,rot=(0,0,0)):
    bpy.ops.mesh.primitive_cone_add(vertices=vertices,radius1=r1,radius2=r2,depth=depth,location=loc,rotation=rot); o=bpy.context.object; o.name=name; name_mesh_data(o,name); o.data.materials.append(material); move_col(o,col); return o
def cylinder(name,loc,r,depth,material,col,vertices=8,rot=(0,0,0)):
    bpy.ops.mesh.primitive_cylinder_add(vertices=vertices,radius=r,depth=depth,location=loc,rotation=rot); o=bpy.context.object; o.name=name; name_mesh_data(o,name); o.data.materials.append(material); move_col(o,col); return o
def rod(name,a,b,r,material,col,vertices=6,r2=None):
    a,b=Vector(a),Vector(b); d=b-a
    bpy.ops.mesh.primitive_cone_add(vertices=vertices,radius1=r,radius2=(r if r2 is None else r2),depth=d.length,location=(a+b)/2); o=bpy.context.object; o.name=name; o.rotation_mode='QUATERNION'; o.rotation_quaternion=d.to_track_quat('Z','Y'); name_mesh_data(o,name); o.data.materials.append(material); move_col(o,col); return o
def create():
 clear(); scene=bpy.context.scene; scene.unit_settings.system='METRIC'
 # Dedicated collections within one Blender library.
 root=bpy.data.collections.get('PRIORITY_ASSETS')
 specs=[('ASSET_MOLE_TOTO','A_MoleToto'),('ASSET_FARM_PLOTS','B_FarmPlots'),('ASSET_BOSS_GATEKEEPER','C_Gatekeeper'),('ASSET_INTERACTION_SITES','D_InteractionSites')]
 cols={}
 for n,_ in specs:
  c=bpy.data.collections.new(n); root.children.link(c); cols[n]=c
 # Toto is an animal companion: long low quadruped silhouette, no biped clothes or hand tools.
 # Front faces -Y; all limb contact points sit close to the ground for a natural four-foot stance.
 c=cols['ASSET_MOLE_TOTO']; parts=[]
 def add(obj,bone='Root'): parts.append((obj,bone)); return obj
 add(ico('NPC_TOTO_MOLE_Body',(0,.10,.70),(.43,.69,.39),M['Mole'],c,2),'Spine')
 add(ico('NPC_TOTO_MOLE_Belly',(0,-.04,.47),(.32,.52,.19),M['MoleLight'],c,1),'Spine')
 add(ico('NPC_TOTO_MOLE_ShoulderHump',(0,-.36,.88),(.48,.38,.32),M['Mole'],c,1),'Spine')
 add(ico('NPC_TOTO_MOLE_Head',(0,-.69,.89),(.39,.40,.34),M['Mole'],c,2),'Head')
 add(ico('NPC_TOTO_MOLE_Muzzle',(0,-.99,.73),(.24,.32,.20),M['MoleLight'],c,1),'Head')
 add(ico('NPC_TOTO_MOLE_SpadeNose',(0,-1.23,.77),(.16,.16,.12),M['Red'],c,1),'Head')
 for s,label in [(-1,'L'),(1,'R')]:
  add(ico('NPC_TOTO_MOLE_Ear_'+label,(s*.29,-.63,1.17),(.14,.13,.18),M['MoleLight'],c,1),'Head')
  add(ico('NPC_TOTO_MOLE_Eye_'+label,(s*.25,-.91,.98),(.060,.045,.060),M['Eye'],c,1),'Head')
  # Front digging legs are broader and more powerful than the hind legs.
  add(ico('NPC_TOTO_MOLE_Foreleg_'+label,(s*.30,-.43,.43),(.19,.25,.34),M['Mole'],c,1),'Foreleg.'+label)
  add(ico('NPC_TOTO_MOLE_Forepaw_'+label,(s*.32,-.59,.18),(.22,.28,.15),M['MoleLight'],c,1),'Foreleg.'+label)
  for j in range(3):
   add(cone('NPC_TOTO_MOLE_ForeClaw_'+label+str(j+1),(s*.32+(j-1)*.12,-.82,.15),.085,.012,.30,M['Claw'],c,4,(math.pi/2,0,0)),'Foreleg.'+label)
  add(ico('NPC_TOTO_MOLE_Hindleg_'+label,(s*.29,.55,.39),(.17,.22,.31),M['MoleDark'],c,1),'Hindleg.'+label)
  add(ico('NPC_TOTO_MOLE_Hindpaw_'+label,(s*.30,.48,.16),(.19,.24,.13),M['MoleLight'],c,1),'Hindleg.'+label)
 # Short tapered tail and a low-profile seed satchel/harness for the farming companion role.
 add(rod('NPC_TOTO_MOLE_Tail',(0,.68,.70),(0,1.12,.60),.14,M['MoleDark'],c,5,.035),'Spine')
 add(ico('NPC_TOTO_MOLE_SaddlePad',(0,.20,1.03),(.31,.40,.12),M['LeafDark'],c,1),'Spine')
 add(ico('NPC_TOTO_MOLE_SeedPouch',(-.32,.36,.81),(.17,.20,.20),M['WoodLight'],c,1),'Spine')
 # Four-leg rig with separate fore/hind joints, head, spine and tail for later quadruped gait animation.
 for name,loc in [('NPC_TOTO_MOLE_SOCKET_BACK',(0,.20,1.20)),('NPC_TOTO_MOLE_SOCKET_HARNESS',(0,.20,.99))]:
  o=bpy.data.objects.new(name,None); c.objects.link(o); o.location=loc; o.empty_display_type='SPHERE'; o.empty_display_size=.08; o['modular_slot']=name.rsplit('_',1)[-1]
 armdata=bpy.data.armatures.new('RIG_TOTO_MOLE_Armature'); rig=bpy.data.objects.new('RIG_TOTO_MOLE',armdata); c.objects.link(rig); rig.show_in_front=True; rig.display_type='WIRE'; bpy.context.view_layer.objects.active=rig; rig.select_set(True); bpy.ops.object.mode_set(mode='EDIT')
 bones={'Root':((0,0,0),(0,0,.32),None),'Spine':((0,.15,.52),(0,.15,.93),'Root'),'Head':((0,-.48,.72),(0,-.84,.93),'Spine'),'Foreleg.L':((-.30,-.42,.52),(-.32,-.60,.16),'Spine'),'Foreleg.R':((.30,-.42,.52),(.32,-.60,.16),'Spine'),'Hindleg.L':((-.29,.52,.49),(-.30,.48,.14),'Root'),'Hindleg.R':((.29,.52,.49),(.30,.48,.14),'Root'),'Tail':((0,.58,.69),(0,1.03,.59),'Spine')}
 for nm,(h,t,par) in bones.items():
  b=armdata.edit_bones.new(nm); b.head=h; b.tail=t
  if par:b.parent=armdata.edit_bones[par]
 bpy.ops.object.mode_set(mode='OBJECT'); rig.select_set(False)
 for o,bone in parts:
  vg=o.vertex_groups.new(name=bone); vg.add(list(range(len(o.data.vertices))),1.0,'REPLACE'); o.parent=rig; mod=o.modifiers.new('Skin_TotoRig','ARMATURE'); mod.object=rig
 rig['asset_type']='AnimalCompanion'; rig['character_id']='TOTO_MOLE'; rig['locomotion']='Quadruped'; rig['scale_height_m']=1.35
 # Farm plots: distinct 1.8m reusable square modules, 5 states + crop stages
 c=cols['ASSET_FARM_PLOTS']; tile=1.8; h=.10
 def base_tile(n,x,y,topmat):
  return cube(n,(x,y,h/2),(tile,tile,h),topmat,c,.035)
 states=[('PLOT_DRY','SoilDry'),('PLOT_TILLED','SoilTurned'),('PLOT_IRRIGATED','SoilWet'),('PLOT_PLANTED','SoilTurned'),('PLOT_GROWING','SoilTurned'),('PLOT_HARVEST_READY','SoilTurned')]
 for idx,(state,material) in enumerate(states):
  x=idx*2.15; base_tile('FARM_'+state+'_Tile',x,0,M[material])
  if state=='PLOT_TILLED':
   for j in range(5): cube('FARM_TILLED_Furrow_%02d'%j,(x-0.68+j*.34,-.02,.115),(.10,1.48,.045),M['SoilDry'],c,.012)
  if state in ('PLOT_IRRIGATED','PLOT_PLANTED','PLOT_GROWING','PLOT_HARVEST_READY'):
   cube('FARM_'+state+'_WaterChannel',(x+.69,0,.14),(.17,1.72,.07),M['Water'],c,.025)
  if state in ('PLOT_PLANTED','PLOT_GROWING','PLOT_HARVEST_READY'):
   for row in range(3):
    for col in range(3):
     px=x-.48+col*.48; py=-.55+row*.52
     if state=='PLOT_PLANTED': ico('FARM_SEED_MOUND_%d_%d'%(row,col),(px,py,.16),(.10,.09,.055),M['SoilDry'],c,1)
     else:
      height=.22 if state=='PLOT_GROWING' else .45
      rod('FARM_CROP_STEM_%s_%d_%d'%(state,row,col),(px,py,.14),(px,py,.14+height),.035,M['LeafDark'],c,4)
      for s in [-1,1]: ico('FARM_CROP_LEAF_%s_%d_%d_%d'%(state,row,col,s),(px+s*.09,py,.20+height*.45),(.14,.07,.055),M['Leaf'],c,1)
      if state=='PLOT_HARVEST_READY': ico('FARM_CROP_POD_%d_%d'%(row,col),(px,py,.55),(.12,.13,.14),M['Gold'],c,1)
 # Boss: massive drowned stone-and-root sentinel with gate-pump silhouette
 c=cols['ASSET_BOSS_GATEKEEPER']; shift=Vector((0,6,0))
 def B(obj): obj.location+=shift; return obj
 for o in [ico('BOSS_GATEKEEPER_Core',(0,0,3.0),(1.45,.86,1.62),M['Boss'],c,2),ico('BOSS_GATEKEEPER_ChestSeal',(0,-.80,3.25),(.72,.20,.75),M['BossDark'],c,1),ico('BOSS_GATEKEEPER_Heart',(0,-1.0,3.32),(.34,.13,.42),M['Glow'],c,1),ico('BOSS_GATEKEEPER_Head',(0,-.10,4.85),(.88,.70,.66),M['BossLight'],c,1),ico('BOSS_GATEKEEPER_Jaw',(0,-.48,4.39),(.65,.50,.25),M['BossDark'],c,1)]: B(o)
 # central waterwheel halo
 for i in range(12):
  a=2*math.pi*i/12; B(rod('BOSS_GATEKEEPER_WheelSpoke_%02d'%i,(1.18*math.cos(a),.22,3.0+1.18*math.sin(a)),(2.02*math.cos(a),.22,3.0+2.02*math.sin(a)),.075,M['StoneLight'],c,5))
 B(cylinder('BOSS_GATEKEEPER_WheelHub',(0,.20,3.0),.38,.58,M['Gold'],c,10,(math.pi/2,0,0)))
 for s,label in [(-1,'L'),(1,'R')]:
  B(ico('BOSS_GATEKEEPER_Shoulder_'+label,(s*1.65,0,3.72),(.75,.72,.80),M['BossLight'],c,1))
  B(rod('BOSS_GATEKEEPER_Arm_'+label,(s*1.68,0,3.65),(s*2.05,-.12,2.18),.34,M['BossDark'],c,5,.42))
  B(ico('BOSS_GATEKEEPER_Fist_'+label,(s*2.08,-.18,2.0),(.52,.5,.48),M['Boss'],c,1))
  B(rod('BOSS_GATEKEEPER_Leg_'+label,(s*.72,.05,2.10),(s*.80,.08,.55),.34,M['BossDark'],c,5,.43))
  B(cube('BOSS_GATEKEEPER_Foot_'+label,(s*.82,-.34,.42),(.95,1.0,.42),M['Stone'],c,.08))
  B(cone('BOSS_GATEKEEPER_CrownHorn_'+label,(s*.64,-.10,5.72),.36,.02,.86,M['BossDark'],c,5,(0,s*.22,s*.14)))
  B(ico('BOSS_GATEKEEPER_Eye_'+label,(s*.36,-.71,4.98),(.10,.08,.12),M['Glow'],c,1))
 # pump wheel and sluice details, roots
 B(cube('BOSS_GATEKEEPER_SluicePlate',(0,.87,2.90),(1.20,.28,1.35),M['Stone'],c,.08))
 for z in [2.40,2.68,2.96,3.24,3.52]: B(cube('BOSS_GATEKEEPER_Grate_%02d'%int(z*100),(0,.70,z),(.98,.12,.06),M['Water'],c,.015))
 for s in [-1,1]: B(rod('BOSS_GATEKEEPER_RootLeg_%s'%s,(s*.4,.55,1.85),(s*.72,.62,.08),.18,M['Wood'],c,5,.04))
 # simple fitted boss rig; meshes parented to control bones for later animator refinement
 armdata=bpy.data.armatures.new('RIG_GATEKEEPER_Armature'); rig=bpy.data.objects.new('RIG_GATEKEEPER',armdata); c.objects.link(rig); rig.show_in_front=True; rig.display_type='WIRE'; bpy.context.view_layer.objects.active=rig; rig.select_set(True); bpy.ops.object.mode_set(mode='EDIT')
 bs={'Root':((0,6,0),(0,6,1),None),'Spine':((0,6,1),(0,6,3.8),'Root'),'Head':((0,6,3.8),(0,6,5.4),'Spine'),'Arm.L':((-.8,6,3.7),(-2.1,5.9,2.0),'Spine'),'Arm.R':((.8,6,3.7),(2.1,5.9,2.0),'Spine'),'Leg.L':((-.6,6,2.1),(-.8,6,.4),'Root'),'Leg.R':((.6,6,2.1),(.8,6,.4),'Root')}
 for nm,(h,t,p) in bs.items():
  b=armdata.edit_bones.new(nm); b.head=h; b.tail=t
  if p:b.parent=armdata.edit_bones[p]
 bpy.ops.object.mode_set(mode='OBJECT'); rig.select_set(False)
 for o in list(c.objects):
  if o.type=='MESH':
   o.parent=rig; bone='Spine'
   if '_Head' in o.name or '_CrownHorn_' in o.name or '_Eye_' in o.name or '_Jaw' in o.name: bone='Head'
   elif '_Arm_' in o.name or '_Fist_' in o.name or '_Shoulder_' in o.name: bone='Arm.L' if '_L' in o.name else 'Arm.R'
   elif '_Leg_' in o.name or '_Foot_' in o.name or '_RootLeg_' in o.name: bone='Leg.L' if '_L' in o.name else 'Leg.R'
   vg=o.vertex_groups.new(name=bone); vg.add(list(range(len(o.data.vertices))),1.0,'REPLACE'); mod=o.modifiers.new('Skin_GatekeeperRig','ARMATURE'); mod.object=rig
   o['rig_binding']=bone
 rig['asset_type']='Boss'; rig['boss_id']='BOSS_SLUICE_GATEKEEPER'; rig['scale_height_m']=6.2
 # Interaction landmarks: gate crank, fogwood gate, floodplain entrance with readable silhouettes.
 c=cols['ASSET_INTERACTION_SITES']
 # sluice control at x=0
 cube('SITE_SLUICE_BASE',(0,0,.18),(1.30,.85,.36),M['Stone'],c,.06)
 for x in [-.48,.48]: cube('SITE_SLUICE_POST',(x,0,1.05),(.17,.20,1.45),M['Wood'],c,.035)
 cube('SITE_SLUICE_HEADER',(0,0,1.76),(1.25,.24,.22),M['WoodLight'],c,.035)
 cylinder('SITE_SLUICE_CRANK_HUB',(0,-.30,1.15),.16,.24,M['Gold'],c,8,(math.pi/2,0,0))
 rod('SITE_SLUICE_CRANK_ARM',(0,-.44,1.15),(.55,-.44,1.15),.055,M['StoneLight'],c,6)
 cylinder('SITE_SLUICE_HANDLE',(.55,-.44,1.15),.105,.24,M['Wood'],c,8,(math.pi/2,0,0))
 cube('SITE_SLUICE_INTERACT_PANEL',(0,-.24,.68),(.62,.12,.44),M['Blue'],c,.035)
 ico('SITE_SLUICE_ROOT_EMBLEM',(0,-.32,.69),(.13,.055,.16),M['Glow'],c,1)
 # fogwood arch y=5
 for x in [-1.5,1.5]:
  cube('SITE_FOGWOOD_GATE_PILLAR',(x,5,1.6),(.52,.48,3.1),M['Ruins'],c,.07)
  for z in [.55,1.3,2.1]: ico('SITE_FOGWOOD_PILLAR_MOSS',(x-.12,4.72,z),(.29,.13,.18),M['LeafDark'],c,1)
 cube('SITE_FOGWOOD_GATE_LINTEL',(0,5,3.13),(3.60,.54,.46),M['Stone'],c,.08)
 ico('SITE_FOGWOOD_GATE_ROOTSIGIL',(0,4.68,3.1),(.38,.14,.32),M['Glow'],c,1)
 for s in [-1,1]:
  rod('SITE_FOGWOOD_ROOT_ARCH_%s'%s,(s*1.42,5,3.1),(s*.72,5,3.95),.22,M['Wood'],c,5,.08)
 # floodplain levee gate y=10
 for x in [-1.7,1.7]:
  cube('SITE_FLOODPLAIN_GATE_ABUTMENT',(x,10,.95),(.46,1.10,1.9),M['StoneLight'],c,.06)
 cube('SITE_FLOODPLAIN_LEVEE',(0,10,.40),(3.5,1.35,.80),M['SoilTurned'],c,.04)
 for x in [-1.0,-.5,0,.5,1.0]: cylinder('SITE_FLOODPLAIN_REED_%02d'%int((x+1)*10),(x,10.55,1.55),.045,1.8,M['LeafDark'],c,5)
 cube('SITE_FLOODPLAIN_WATERWAY',(0,9.13,.10),(2.8,.48,.06),M['Water'],c,.01)
 cube('SITE_FLOODPLAIN_SIGNPOST',(2.25,9.7,1.0),(.13,.13,2.0),M['Wood'],c,.02)
 cube('SITE_FLOODPLAIN_SIGN',(2.25,9.62,1.70),(.74,.14,.44),M['WoodLight'],c,.035)
 # standardized anchor metadata for runtime placement
 for col in cols.values():
  for o in col.objects:
   if o.type=='MESH': o['asset_name']=o.name; o['style']='Ashwind low poly'; o['unit']='meter'
 # overview camera, studio-like lighting; all four groups visible, farm row may be wide so top view.
 scene.render.engine='CYCLES'; scene.cycles.samples=16; scene.render.resolution_x=1700; scene.render.resolution_y=850; scene.render.resolution_percentage=100
 scene.world.color=(.055,.07,.065)
 bpy.ops.object.light_add(type='AREA',location=(5,-8,12)); key=bpy.context.object; key.name='Preview_Key'; key.data.energy=1800; key.data.shape='DISK'; key.data.size=9; key.rotation_euler=(math.radians(24),0,math.radians(25))
 bpy.ops.object.light_add(type='AREA',location=(-8,5,7)); fill=bpy.context.object; fill.name='Preview_Fill'; fill.data.energy=950; fill.data.size=8; fill.rotation_euler=(math.radians(20),0,math.radians(-35))
 bpy.ops.object.camera_add(location=(13,-21,17)); cam=bpy.context.object; cam.name='CAM_PriorityAssets'; target=Vector((5.0,4.0,1.6)); cam.rotation_euler=(target-Vector(cam.location)).to_track_quat('-Z','Y').to_euler(); cam.data.type='ORTHO'; cam.data.ortho_scale=27; scene.camera=cam
 # don't export helper lights/camera
 scene.render.image_settings.file_format='PNG'; scene.render.filepath=os.path.join(OUT,'priority_models_preview.png')
 scene.view_settings.view_transform='Standard'; scene.view_settings.look='Medium High Contrast'; scene.display.shading.light='STUDIO'
 # separate art preview and library source. Keep meshes organized and hidden per group in viewport at open.
 for col in cols.values():
  col['asset_category']=col.name.replace('ASSET_','').lower()
  col['world_region']='Ashwind Frontier'
 # Main file preserves editable objects and preview camera.
 bpy.ops.wm.save_as_mainfile(filepath=os.path.join(OUT,'frontier_priority_models.blend'))
 bpy.ops.render.render(write_still=True)
 # Isolated quadruped close-up for checking Toto's animal silhouette and four ground contacts.
 saved_camera=scene.camera
 for o in list(scene.objects):
  if o.type not in {'LIGHT','CAMERA'} and o.name not in cols['ASSET_MOLE_TOTO'].objects: o.hide_render=True
 bpy.ops.object.camera_add(location=(3.0,-4.2,2.45)); toto_cam=bpy.context.object; toto_cam.name='CAM_TotoQuadrupedPreview'; toto_cam.data.type='ORTHO'; toto_cam.data.ortho_scale=3.35
 toto_cam.rotation_euler=(Vector((0,0,.62))-Vector(toto_cam.location)).to_track_quat('-Z','Y').to_euler(); scene.camera=toto_cam
 scene.render.resolution_x=1000; scene.render.resolution_y=800; scene.render.filepath=os.path.join(OUT,'priority_toto_quadruped_preview.png'); bpy.ops.render.render(write_still=True)
 for o in list(scene.objects): o.hide_render=False
 scene.camera=saved_camera
 # Export isolated GLBs by collection, including rig for Toto and boss; active collection filtering is via selection.
 exports=[]
 targets=[('priority_mole_toto.glb',cols['ASSET_MOLE_TOTO'],'NPC_TOTO_MOLE_*'),('priority_farm_plots.glb',cols['ASSET_FARM_PLOTS'],'FARM_*'),('priority_sluice_gatekeeper.glb',cols['ASSET_BOSS_GATEKEEPER'],'BOSS_GATEKEEPER_*'),('priority_interaction_sites.glb',cols['ASSET_INTERACTION_SITES'],'SITE_*')]
 for filename,col,prefix in targets:
  bpy.ops.object.select_all(action='DESELECT')
  chosen=[o for o in col.objects if o.type in {'MESH','ARMATURE'}]
  for o in chosen:o.select_set(True)
  if chosen:
   bpy.context.view_layer.objects.active=chosen[0]
   bpy.ops.export_scene.gltf(filepath=os.path.join(OUT,filename),export_format='GLB',use_selection=True,export_apply=True,export_animations=(filename in ['priority_mole_toto.glb','priority_sluice_gatekeeper.glb']),export_skins=True,export_morph=False,export_yup=True)
   exports.append((filename,col.name,prefix,chosen))
 # manifest with exact file mesh/object names and integration hooks
 manifest={'schemaVersion':1,'coordinateSystem':{'up':'Y (glTF)','sourceUp':'Z','front':'-Y','unit':'meter'},'style':'Ashwind frontier low-poly, warm dusty palette with regrowth accents','assets':[]}
 for filename,colname,prefix,chosen in exports:
  col=cols[colname]; asset={'file':filename,'collection':colname,'meshNames':[o.data.name for o in chosen if o.type=='MESH'],'objectNames':[o.name for o in chosen if o.type=='MESH'],'rigNames':[o.name for o in chosen if o.type=='ARMATURE'],'modularSlots':[],'instances':[]}
  if colname=='ASSET_MOLE_TOTO':
   asset['characterId']='TOTO_MOLE'; asset['locomotion']='Quadruped'; asset['modularSlots']=['Body','Head','Back','Harness']; asset['rigBones']=[b.name for b in next(o for o in chosen if o.type=='ARMATURE').data.bones]; asset['animationClips']=[]; asset['note']='Low-bodied four-footed mole with enlarged digging forepaws, three claws per forepaw, short tail and seed satchel. The loader can use each mesh name as part index.'
  if colname=='ASSET_FARM_PLOTS':
   asset['instances']=[{'id':'FARM_DRY','mesh':'FARM_PLOT_DRY_Tile','growthIndex':0},{'id':'FARM_TILLED','mesh':'FARM_PLOT_TILLED_Tile','growthIndex':1},{'id':'FARM_IRRIGATED','mesh':'FARM_PLOT_IRRIGATED_Tile','growthIndex':2},{'id':'FARM_PLANTED','mesh':'FARM_PLOT_PLANTED_Tile','growthIndex':3},{'id':'FARM_GROWING','mesh':'FARM_PLOT_GROWING_Tile','growthIndex':4},{'id':'FARM_HARVEST_READY','mesh':'FARM_PLOT_HARVEST_READY_Tile','growthIndex':5}]; asset['tileSizeMeters']=[tile,tile]
  if colname=='ASSET_BOSS_GATEKEEPER': asset['characterId']='BOSS_SLUICE_GATEKEEPER'; asset['rigBones']=[b.name for b in next(o for o in chosen if o.type=='ARMATURE').data.bones]; asset['animationClips']=[]; asset['note']='Poseable rigid low-poly segmented armor attached to named bones; no action clips authored yet.'
  if colname=='ASSET_INTERACTION_SITES': asset['instances']=[{'id':'SITE_SLUICE_CONTROL','meshPrefix':'SITE_SLUICE_'},{'id':'SITE_FOGWOOD_GATE','meshPrefix':'SITE_FOGWOOD_'},{'id':'SITE_FLOODPLAIN_ENTRANCE','meshPrefix':'SITE_FLOODPLAIN_'}]
  manifest['assets'].append(asset)
 with open(os.path.join(OUT,'priority_model_manifest.json'),'w',encoding='utf8') as f: json.dump(manifest,f,ensure_ascii=False,indent=2)
 # concise runtime catalog additions, respecting existing catalog's model id/category convention.
 catalog=os.path.abspath(os.path.join(OUT,'..','model_assets.txt'))
 lines=['TOTO_MOLE|npc|FrontierLowPoly/priority_mole_toto.glb|NPC_TOTO_MOLE_*','FARM_PLOTS|prop|FrontierLowPoly/priority_farm_plots.glb|FARM_*','BOSS_SLUICE_GATEKEEPER|monster|FrontierLowPoly/priority_sluice_gatekeeper.glb|BOSS_GATEKEEPER_*','FRONTIER_INTERACTION_SITES|prop|FrontierLowPoly/priority_interaction_sites.glb|SITE_*']
 with open(catalog,'r',encoding='utf8') as f: existing=f.read()
 missing=[line for line in lines if line not in existing]
 if missing:
  with open(catalog,'a',encoding='utf8') as f: f.write(('\n' if not existing.endswith('\n') else '')+'\n# Priority Ashwind models\n'+'\n'.join(missing)+'\n')
 print('ASSET_EXPORTS',[(x[0],len([o for o in x[3] if o.type=='MESH'])) for x in exports]); print('BLEND',os.path.join(OUT,'frontier_priority_models.blend')); print('MANIFEST',os.path.join(OUT,'priority_model_manifest.json'))

create()
