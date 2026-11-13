import bpy, math, json, os
from mathutils import Vector

OUT=os.path.dirname(os.path.abspath(__file__))
def clear():
 bpy.ops.object.select_all(action='SELECT'); bpy.ops.object.delete(use_global=False)
 root=bpy.data.collections.get('Collection')
 if root: root.name='WORLD_ASSETS'
 return root
def mat(n,c):
 m=bpy.data.materials.new('MAT_'+n); m.diffuse_color=(*c,1); return m
M={n:mat(n,c) for n,c in {'Dust':(.42,.31,.22),'DustLight':(.60,.46,.30),'Soil':(.26,.18,.12),'Stone':(.37,.39,.36),'StoneLight':(.55,.53,.44),'StoneDark':(.22,.25,.24),'Wood':(.34,.22,.13),'WoodLight':(.53,.36,.20),'WoodDark':(.19,.14,.10),'Leaf':(.28,.42,.17),'LeafLight':(.50,.60,.24),'LeafDark':(.13,.25,.15),'Moss':(.22,.34,.19),'Mushroom':(.70,.49,.40),'MushroomLight':(.83,.67,.48),'Water':(.17,.39,.43),'WaterLight':(.38,.62,.60),'Blue':(.25,.47,.60),'Reed':(.60,.54,.26),'Crop':(.69,.60,.27),'Cloth':(.48,.28,.17),'Iron':(.27,.32,.31),'Gold':(.76,.57,.25),'Seed':(.83,.66,.31),'Crystal':(.34,.69,.63),'Potion':(.65,.22,.17),'Bone':(.78,.70,.53),'Rope':(.64,.50,.31)}.items()}
def link(o,c):
 for old in list(o.users_collection): old.objects.unlink(o)
 c.objects.link(o); return o
def data_name(o,n): o.name=n; o.data.name=n; return o
def ico(n,p,s,m,c,sub=1):
 bpy.ops.mesh.primitive_ico_sphere_add(subdivisions=sub,radius=1,location=p); o=bpy.context.object; o.scale=s; o.data.materials.append(m); return link(data_name(o,n),c)
def cube(n,p,s,m,c,b=0):
 bpy.ops.mesh.primitive_cube_add(size=1,location=p); o=bpy.context.object; o.dimensions=s; bpy.ops.object.transform_apply(location=False,rotation=False,scale=True); o.data.materials.append(m); link(data_name(o,n),c)
 if b: mod=o.modifiers.new('LowPoly_Edges','BEVEL'); mod.width=b; mod.segments=1; o.modifiers.new('WeightedNormals','WEIGHTED_NORMAL')
 return o
def cone(n,p,r1,r2,d,m,c,v=6,rot=(0,0,0)):
 bpy.ops.mesh.primitive_cone_add(vertices=v,radius1=r1,radius2=r2,depth=d,location=p,rotation=rot); o=bpy.context.object; o.data.materials.append(m); return link(data_name(o,n),c)
def cyl(n,p,r,d,m,c,v=8,rot=(0,0,0)):
 bpy.ops.mesh.primitive_cylinder_add(vertices=v,radius=r,depth=d,location=p,rotation=rot); o=bpy.context.object; o.data.materials.append(m); return link(data_name(o,n),c)
def rod(n,a,b,r,m,c,v=6,r2=None):
 a,b=Vector(a),Vector(b); d=b-a
 bpy.ops.mesh.primitive_cone_add(vertices=v,radius1=r,radius2=r if r2 is None else r2,depth=d.length,location=(a+b)/2); o=bpy.context.object; o.rotation_mode='QUATERNION'; o.rotation_quaternion=d.to_track_quat('Z','Y'); o.data.materials.append(m); return link(data_name(o,n),c)
def newcol(root,name):
 c=bpy.data.collections.new(name); root.children.link(c); c['world_region']='Ashwind Frontier'; return c
def create():
 root=clear(); groups={}
 for group in ['A_WASTELAND','B_FOGWOOD_FLOODPLAIN','C_VILLAGE','D_DROPS']:
  groups[group]=newcol(root,'WORLD_'+group)
 # Wasteland: snap-ready 2m terrain chunks, clear playable ledges and walkable road segments.
 c=groups['A_WASTELAND']
 cube('TERRAIN_WASTELAND_DRY_GROUND',(0,0,-.12),(2,2,.24),M['Dust'],c,.025)
 # cliff chunk west edge with readable vertical face and stepped top
 cube('TERRAIN_CLIFF_BASE',(4,0,.50),(2,2,1.0),M['Dust'],c,.035)
 cube('TERRAIN_CLIFF_CAP',(4,.02,1.06),(2.06,1.92,.20),M['DustLight'],c,.035)
 for x,y,z,s in [(3.35,-.72,.75,.35),(4.3,.74,.69,.42),(4.75,-.55,.90,.28)]: ico('TERRAIN_CLIFF_ROCK',(x,y,z),(s,s*.8,s*.6),M['Stone'],c,1)
 # rubble scatter is separate pieces to allow blockout and collision selection
 for i,(x,y,s) in enumerate([(-.72,-.60,.28),(-.35,-.64,.20),(.55,-.50,.33),(.75,.58,.22),(-.55,.58,.19)]):
  ico('PROP_WASTELAND_RUBBLE_%02d'%i,(x,y,.10+s*.28),(s,s*.74,s*.6),M['Stone'] if i%2 else M['StoneLight'],c,1)
 # compact 2m road segments in straight and curved variant
 cube('TERRAIN_DIRT_PATH_STRAIGHT',(0,4,0),(1.05,2,.12),M['DustLight'],c,.045)
 cube('TERRAIN_DIRT_PATH_EDGE_L',(-.62,4,.015),(.10,2,.10),M['Soil'],c,.02)
 cube('TERRAIN_DIRT_PATH_EDGE_R',(.62,4,.015),(.10,2,.10),M['Soil'],c,.02)
 # ruined wall kit: straight, corner and broken end pieces
 cube('RUIN_WALL_STRAIGHT',(4,4,.58),(2,.34,1.16),M['StoneDark'],c,.035)
 cube('RUIN_WALL_CAP',(4,4,1.18),(2.1,.42,.15),M['Stone'],c,.025)
 for x in [3.35,4.05,4.75]: cube('RUIN_WALL_BLOCK',(x,3.80,.35),(.58,.10,.42),M['StoneLight'],c,.025)
 cube('RUIN_WALL_CORNER',(6.6,4,.57),(.34,2.0,1.14),M['StoneDark'],c,.03)
 cube('RUIN_WALL_BROKEN',(8.8,4,.32),(1.45,.34,.64),M['StoneDark'],c,.04)
 ico('RUIN_WALL_FALLEN_BLOCK',(8.5,3.48,.18),(.48,.28,.20),M['Stone'],c,1)
 # distinctable navigation barricade / boundary post
 for x in [11,12.6]: cyl('PROP_FRONTIER_BOUNDARY_STONE',(x,4,.55),.20,1.1,M['StoneLight'],c,5)
 rod('PROP_FRONTIER_BOUNDARY_ROPE',(11,4,.78),(12.6,4,.78),.045,M['Rope'],c,5)
 # Fogwood giant tree, roots and canopy clusters, mushrooms and gatherable herb.
 c=groups['B_FOGWOOD_FLOODPLAIN']
 cone('NATURE_FOGWOOD_OLDTREE_TRUNK',(0,0,2.0),.75,.50,4.0,M['WoodDark'],c,7)
 for s in [-1,1]:
  rod('NATURE_FOGWOOD_OLDTREE_ROOT_'+str(s),(s*.28,-.04,.28),(s*1.22,-.12,.08),.24,M['Wood'],c,5,.05)
 for i,(x,y,z,s) in enumerate([(-.8,0,4.1,.88),(.15,.15,4.5,1.0),(.95,.10,4.0,.85),(-.3,-.55,3.85,.7)]): ico('NATURE_FOGWOOD_CANOPY_%02d'%i,(x,y,z),(s,s*.82,s*.72),M['LeafDark'] if i%2 else M['Leaf'],c,1)
 # dangling moss ribbons
 for i,x in enumerate([-.52,.0,.46]): cone('NATURE_FOGWOOD_HANGING_MOSS_%02d'%i,(x,-.38,3.25),.12,.035,.8,M['Moss'],c,5)
 for i,(x,y) in enumerate([(-1.4,-.6),(1.25,-.9),(.9,.8)]):
  cone('NATURE_FOGWOOD_MUSHROOM_STEM_%02d'%i,(x,y,.23),.075,.06,.38,M['MushroomLight'],c,5)
  ico('NATURE_FOGWOOD_MUSHROOM_CAP_%02d'%i,(x,y,.45),(.25,.25,.12),M['Mushroom'],c,1)
 # herb rosette with identifiable harvestable leaves
 for i in range(6):
  a=math.tau*i/6; rod('NATURE_FOGWOOD_MOONHERB_LEAF_%02d'%i,(2,0,.10),(2+.32*math.cos(a),.32*math.sin(a),.31),.07,M['LeafLight'],c,4,.015)
 ico('NATURE_FOGWOOD_MOONHERB_BUD',(2,0,.34),(.09,.09,.12),M['Gold'],c,1)
 # Floodplain bank modules, reed clumps, rice paddies and channel water strips.
 for idx,x in enumerate([4.8,7.1]):
  cube('TERRAIN_FLOODPLAIN_LEVEE_%02d'%idx,(x,0,.20),(2,2,.40),M['Soil'],c,.05)
  cube('TERRAIN_FLOODPLAIN_WATER_%02d'%idx,(x,0,.42),(1.55,1.55,.05),M['Water'],c,.015)
  for row in range(3):
   for col in range(4):
    px=x-.58+col*.38; py=-.54+row*.50
    rod('NATURE_FLOODPLAIN_RICE_STEM_%02d_%02d_%02d'%(idx,row,col),(px,py,.45),(px,py,.86),.025,M['LeafDark'],c,4)
    for s in [-1,1]: ico('NATURE_FLOODPLAIN_RICE_LEAF',(px+s*.09,py,.68),(.13,.045,.035),M['Leaf'],c,1)
    if row==1: cone('NATURE_FLOODPLAIN_RICE_HEAD',(px,py,.91),.035,.018,.22,M['Crop'],c,4)
 # reed cluster modular source placed at edge
 for i in range(9):
  x=10+(i%3)*.22; y=(i//3)*.24
  rod('NATURE_FLOODPLAIN_REED_STEM_%02d'%i,(x,y,.05),(x+(.07 if i%2 else -.04),y,1.0+(i%3)*.12),.035,M['Reed'],c,5,.018)
  cone('NATURE_FLOODPLAIN_REED_HEAD_%02d'%i,(x,y,1.1+(i%3)*.12),.07,.015,.28,M['Reed'],c,5)
 # Village: house kit, well, quest board, fence, workbench, storage crate.
 c=groups['C_VILLAGE']
 # modest frontier cottage with visible timber frame and patchable roof pieces
 cube('BLDG_VILLAGE_COTTAGE_STONEBASE',(0,0,.30),(3.2,2.5,.60),M['Stone'],c,.055)
 cube('BLDG_VILLAGE_COTTAGE_WALLS',(0,0,1.55),(3.0,2.3,2.0),M['WoodLight'],c,.04)
 # door and windows on front (-Y)
 cube('BLDG_VILLAGE_COTTAGE_DOOR',(0,-1.17,.98),(.62,.08,1.25),M['WoodDark'],c,.025)
 for x in [-.98,.98]:
  cube('BLDG_VILLAGE_COTTAGE_WINDOW_FRAME',(x,-1.19,1.73),(.60,.10,.62),M['WoodDark'],c,.025)
  cube('BLDG_VILLAGE_COTTAGE_WINDOW_GLASS',(x,-1.25,1.73),(.43,.035,.43),M['Water'],c,.01)
  cube('BLDG_VILLAGE_COTTAGE_WINDOW_CROSS',(x,-1.28,1.73),(.06,.04,.43),M['WoodLight'],c,.008)
  cube('BLDG_VILLAGE_COTTAGE_WINDOW_CROSS',(x,-1.28,1.73),(.43,.04,.06),M['WoodLight'],c,.008)
 # gabled roof panels
 for s in [-1,1]:
  # Each roof plane spans from the center ridge to the eave on its own side.
  # Keep a modest wall overhang and align both ends with the roof shell.
  p1=Vector((0,-1.32,3.40)); p2=Vector((s*1.62,-1.32,2.55)); p3=Vector((s*1.62,1.32,2.55)); p4=Vector((0,1.32,3.40))
  verts=[p1,p2,p3,p4]; me=bpy.data.meshes.new('BLDG_VILLAGE_COTTAGE_ROOF_PANEL'); me.from_pydata(verts,[],[(0,1,2,3)]); me.materials.append(M['WoodDark']); o=bpy.data.objects.new('BLDG_VILLAGE_COTTAGE_ROOF_PANEL',me); c.objects.link(o)
 # well with stone ring, water, crank roof
 cyl('PROP_VILLAGE_WELL_BASE',(4,0,.17),.77,.34,M['Stone'],c,10)
 cyl('PROP_VILLAGE_WELL_WATER',(4,0,.36),.48,.04,M['Water'],c,10)
 for i in range(10):
  a=math.tau*i/10; cube('PROP_VILLAGE_WELL_STONE_%02d'%i,(4+.60*math.cos(a),.60*math.sin(a),.52),(.33,.22,.38),M['StoneLight'],c,.025)
 for x in [3.5,4.5]: cube('PROP_VILLAGE_WELL_POST',(x,0,1.30),(.12,.14,1.30),M['Wood'],c,.02)
 rod('PROP_VILLAGE_WELL_CROSSBAR',(3.48,0,1.85),(4.52,0,1.85),.07,M['WoodDark'],c,5)
 cone('PROP_VILLAGE_WELL_ROOF',(4,0,2.20),.65,.04,.70,M['WoodLight'],c,4)
 # noticeboard legible sign shape, blank in-game surface
 for x in [6.7,7.8]: cube('PROP_VILLAGE_QUESTBOARD_LEG',(x,0,.90),(.13,.16,1.8),M['Wood'],c,.02)
 cube('PROP_VILLAGE_QUESTBOARD_FRAME',(7.25,-.03,1.82),(1.35,.20,1.05),M['WoodDark'],c,.025)
 cube('PROP_VILLAGE_QUESTBOARD_SURFACE',(7.25,-.15,1.82),(1.08,.04,.76),M['WoodLight'],c,.01)
 for x,z in [(6.98,1.95),(7.25,1.7),(7.54,1.98)]: cube('PROP_VILLAGE_QUEST_NOTE',(x,-.19,z),(.16,.025,.22),M['Cloth'],c,.005)
 # fence modular segment with two rails and pickets
 for x in [9.0,11.0]: cube('PROP_VILLAGE_FENCE_POST',(x,0,.55),(.15,.16,1.1),M['WoodDark'],c,.025)
 for z in [.36,.78]: cube('PROP_VILLAGE_FENCE_RAIL',(10,z and 0 or 0,z),(2,.12,.12),M['Wood'],c,.02)
 for i in range(5): cone('PROP_VILLAGE_FENCE_PICKET_%02d'%i,(9.2+i*.4,0,.56),.08,.045,1.08,M['WoodLight'],c,4)
 # workbench and modular storage
 cube('PROP_VILLAGE_WORKBENCH_TOP',(13,0,.96),(1.8,.82,.18),M['WoodLight'],c,.035)
 for x in [12.3,13.7]: cube('PROP_VILLAGE_WORKBENCH_LEG',(x,0,.46),(.14,.72,.95),M['Wood'],c,.02)
 cube('PROP_VILLAGE_WORKBENCH_SHELF',(13,0,.30),(1.65,.70,.12),M['WoodDark'],c,.02)
 cube('PROP_VILLAGE_STORAGE_CRATE',(15,0,.42),(.85,.82,.84),M['Wood'],c,.035)
 for x in [14.68,15.32]: cube('PROP_VILLAGE_CRATE_STRAP',(x,-.42,.42),(.10,.035,.82),M['Iron'],c,.01)
 cube('PROP_VILLAGE_STORAGE_SACK',(16.2,0,.42),(.76,.65,.78),M['Cloth'],c,.12)
 # simple waterskin jug
 cyl('PROP_VILLAGE_WATER_JUG',(17.5,0,.48),.30,.84,M['Blue'],c,7)
 cone('PROP_VILLAGE_WATER_JUG_NECK',(17.5,0,.98),.13,.10,.22,M['WoodLight'],c,6)
 # drops: obvious silhouettes/readable icons when placed on ground.
 c=groups['D_DROPS']
 # seed sack with tie
 ico('DROP_SEED_SACK_BAG',(0,0,.27),(.40,.32,.30),M['Cloth'],c,1); cone('DROP_SEED_SACK_TIE',(0,0,.58),.12,.035,.18,M['Rope'],c,5)
 for i in range(3): ico('DROP_SEED_PODS_%02d'%i,(-.15+i*.15,-.30,.26),(.09,.08,.08),M['Seed'],c,1)
 # fertilizer root, bone, crystal resource tokens
 ico('DROP_FERTILIZER_RICHROOT',(2,0,.25),(.18,.55,.16),M['Wood'],c,1)
 for x in [1.7,1.95,2.25]: ico('DROP_FERTILIZER_ROOTLET',(x,-.05,.32),(.09,.30,.10),M['Soil'],c,1)
 rod('DROP_FERTILIZER_TWIG',(2,0,.28),(2.08,0,.67),.07,M['LeafDark'],c,5,.025)
 for i in range(3): cone('DROP_BEAST_BONE_%02d'%i,(4+i*.28,0,.16),.09,.09,.55,M['Bone'],c,6,(0,math.pi/2,0))
 # potion bottle facets and liquid; stopper separate mesh
 cyl('DROP_HEALING_POTION_GLASS',(7,0,.32),.21,.48,M['Potion'],c,6)
 cone('DROP_HEALING_POTION_SHOULDER',(7,0,.61),.21,.11,.20,M['Potion'],c,6)
 cyl('DROP_HEALING_POTION_NECK',(7,0,.76),.10,.16,M['Crystal'],c,6)
 cone('DROP_HEALING_POTION_CORK',(7,0,.88),.10,.08,.12,M['Wood'],c,5)
 # ironwood upgrade shard
 cone('DROP_WEAPON_UPGRADE_IRONWOOD',(9,0,.35),.24,.03,.72,M['Iron'],c,5)
 ico('DROP_WEAPON_UPGRADE_GEM',(9,0,.49),(.12,.10,.16),M['Crystal'],c,1)
 # cleanly separable entities, source bounds convention and family metadata
 for col in groups.values():
  for o in col.objects:
   if o.type=='MESH': o['asset_name']=o.name; o['style']='Ashwind low poly'; o['unit']='meter'
 scene=bpy.context.scene; scene.unit_settings.system='METRIC'; scene.render.engine='BLENDER_EEVEE'; scene.render.resolution_x=1800; scene.render.resolution_y=1150; scene.render.resolution_percentage=100
 for material in M.values():
  material.use_nodes=True; material.node_tree.nodes.get('Principled BSDF').inputs['Base Color'].default_value=material.diffuse_color
 scene.world.color=(.055,.065,.06); scene.view_settings.view_transform='Standard'; scene.view_settings.look='Medium High Contrast'
 bpy.ops.object.light_add(type='AREA',location=(8,-12,20)); key=bpy.context.object; key.name='Preview_Key'; key.data.energy=2600; key.data.size=12; key.rotation_euler=(Vector((5,4,1))-Vector(key.location)).to_track_quat('-Z','Y').to_euler()
 bpy.ops.object.light_add(type='AREA',location=(-10,4,10)); fill=bpy.context.object; fill.name='Preview_Fill'; fill.data.energy=1300; fill.data.size=10; fill.rotation_euler=(Vector((5,4,1))-Vector(fill.location)).to_track_quat('-Z','Y').to_euler()
 bpy.ops.object.camera_add(location=(16,-20,30)); cam=bpy.context.object; cam.name='CAM_WorldAssetsPreview'; target=Vector((5.0,4.1,1.1)); cam.rotation_euler=(target-Vector(cam.location)).to_track_quat('-Z','Y').to_euler(); cam.data.type='ORTHO'; cam.data.ortho_scale=33; scene.camera=cam
 scene.render.image_settings.file_format='PNG'; scene.render.filepath=os.path.join(OUT,'world_assets_preview.png')
 bpy.ops.wm.save_as_mainfile(filepath=os.path.join(OUT,'frontier_world_assets.blend')); bpy.ops.render.render(write_still=True)
 exports=[]
 for filename,key in [('world_wasteland_terrain.glb','A_WASTELAND'),('world_fogwood_floodplain.glb','B_FOGWOOD_FLOODPLAIN'),('world_village_props.glb','C_VILLAGE'),('world_drops.glb','D_DROPS')]:
  bpy.ops.object.select_all(action='DESELECT'); col=groups[key]; chosen=[o for o in col.objects if o.type=='MESH']
  for o in chosen:o.select_set(True)
  if chosen:
   bpy.context.view_layer.objects.active=chosen[0]; bpy.ops.export_scene.gltf(filepath=os.path.join(OUT,filename),export_format='GLB',use_selection=True,export_apply=True,export_animations=False,export_skins=True,export_yup=True)
   exports.append({'file':filename,'collection':col.name,'meshNames':[o.data.name for o in chosen],'objectNames':[o.name for o in chosen]})
 manifest={'schemaVersion':1,'coordinateSystem':{'sourceUp':'Z','glTFUp':'Y','front':'-Y','unit':'meter'},'style':'Ashwind frontier low-poly; dry earth and weathered wood with fogwood/floodplain recovery accents','assetFamilies':[]}
 descriptions={'A_WASTELAND':{'family':'Wasteland terrain kit','modules':['2m dry ground chunk','cliff ledge with vertical face','rubble scatter','straight dirt path with clear edges','straight/corner/broken ruin walls','rope boundary posts']},'B_FOGWOOD_FLOODPLAIN':{'family':'Fogwood and floodplain nature kit','modules':['ancient fogwood tree with hanging moss','moonherb gatherable plant','mushroom cluster','watered rice paddy tiles','reed cluster']},'C_VILLAGE':{'family':'Frontier village buildings and props','modules':['small cottage with stone footing, timber frame, gabled roof, windows and door','stone well','blank quest notice board','fence segment','workbench','crate','sack','water jug']},'D_DROPS':{'family':'Combat and farming drops','modules':['seed sack','fertilizer root','beast bones','healing potion','weapon upgrade shard']}}
 for item in exports:
  item.update(descriptions[next(k for k in descriptions if groups[k].name==item['collection'])]); manifest['assetFamilies'].append(item)
 with open(os.path.join(OUT,'world_asset_manifest.json'),'w',encoding='utf8') as f: json.dump(manifest,f,ensure_ascii=False,indent=2)
 catalog=os.path.abspath(os.path.join(OUT,'..','model_assets.txt')); lines=['WASTELAND_TERRAIN_KIT|terrain|FrontierLowPoly/world_wasteland_terrain.glb|TERRAIN_*','FOGWOOD_FLOODPLAIN_NATURE|nature|FrontierLowPoly/world_fogwood_floodplain.glb|NATURE_*','VILLAGE_BUILDINGS_PROPS|building|FrontierLowPoly/world_village_props.glb|BLDG_*','COMBAT_FARMING_DROPS|prop|FrontierLowPoly/world_drops.glb|DROP_*']
 with open(catalog,'a',encoding='utf8') as f: f.write('\n# World expression kits\n'+'\n'.join(lines)+'\n')
 print('WORLD_EXPORTS',[(e['file'],len(e['meshNames'])) for e in exports]); print('WORLD_BLEND',os.path.join(OUT,'frontier_world_assets.blend'))

create()
