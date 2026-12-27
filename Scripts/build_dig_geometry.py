"""Build the reusable fracture and excavation meshes for the narrow PrisonLayout shafts."""

import math
import random

import unreal as u


BASE = "/Game/Prison/gameplay/DigSite/Geometry"
ASSETS = u.EditorAssetLibrary
CUBE = "/Engine/BasicShapes/Cube.Cube"
TOP = u.load_asset("/Game/Prison/Materials/M_010_PolishedConcrete_v1")
AT = u.AssetToolsHelpers.get_asset_tools()
EDIT = u.MaterialEditingLibrary


def weathered_material(name, folder, color_name, normal_name, roughness, tile, two_sided=False):
    path = BASE + "/" + name
    existing = u.load_asset(path) if ASSETS.does_asset_exist(path) else None
    if existing:
        return existing
    mat = AT.create_asset(name, BASE, u.Material, u.MaterialFactoryNew())
    mat.set_editor_property("two_sided", two_sided)
    uv = EDIT.create_material_expression(mat, u.MaterialExpressionTextureCoordinate, -640, -30)
    uv.set_editor_property("u_tiling", tile)
    uv.set_editor_property("v_tiling", tile)
    for row, (image, prop, normal) in enumerate(((color_name, u.MaterialProperty.MP_BASE_COLOR, False),
                                                  (normal_name, u.MaterialProperty.MP_NORMAL, True))):
        tex = EDIT.create_material_expression(mat, u.MaterialExpressionTextureSample, -390, row * 245 - 150)
        tex.set_editor_property("texture", u.load_asset(folder + "/" + image))
        if normal:
            tex.set_editor_property("sampler_type", u.MaterialSamplerType.SAMPLERTYPE_NORMAL)
        assert EDIT.connect_material_expressions(uv, "", tex, "UVs")
        assert EDIT.connect_material_property(tex, "RGB", prop)
    value = EDIT.create_material_expression(mat, u.MaterialExpressionConstant, -350, 350)
    value.set_editor_property("r", roughness)
    assert EDIT.connect_material_property(value, "", u.MaterialProperty.MP_ROUGHNESS)
    EDIT.recompile_material(mat)
    assert ASSETS.save_loaded_asset(mat)
    return mat


def write_mesh(name, groups, materials):
    dest = BASE + "/" + name
    if ASSETS.does_asset_exist(dest):
        return u.load_asset(dest)
    mesh = ASSETS.duplicate_asset(CUBE, dest)
    dynamic = u.DynamicMesh()
    for material_index, group in enumerate(groups):
        vertices = []
        triangles = []
        uvs = []
        for face, face_uvs in group:
            start = len(vertices)
            vertices.extend(u.Vector(*p) for p in face)
            uvs.extend(u.Vector2D(*p) for p in face_uvs)
            triangles.append(u.IntVector(start, start + 1, start + 2))
        buf = u.GeometryScriptSimpleMeshBuffers()
        buf.set_editor_property("vertices", vertices)
        buf.set_editor_property("uv0", uvs)
        buf.set_editor_property("triangles", triangles)
        u.GeometryScript_MeshEdits.append_buffers_to_mesh(dynamic, buf, material_id=material_index)
    options = u.GeometryScriptCopyMeshToAssetOptions()
    options.set_editor_property("replace_materials", True)
    options.set_editor_property("new_materials", materials)
    options.set_editor_property("enable_recompute_normals", True)
    options.set_editor_property("enable_recompute_tangents", True)
    _, outcome = u.GeometryScript_AssetUtils.copy_mesh_to_static_mesh(dynamic, mesh, options, u.GeometryScriptMeshWriteLOD())
    assert outcome == u.GeometryScriptOutcomePins.SUCCESS, name
    body = mesh.get_editor_property("body_setup")
    body.set_editor_property("collision_trace_flag", u.CollisionTraceFlag.CTF_USE_COMPLEX_AS_SIMPLE)
    body.set_editor_property("double_sided_geometry", True)
    assert ASSETS.save_loaded_asset(mesh)
    return mesh


def region(seed, seeds):
    # Clip each cell by its neighbors' perpendicular bisectors. Boundary coordinates match across cells.
    poly = [(-48., -48.), (48., -48.), (48., 48.), (-48., 48.)]
    for other in seeds:
        if other == seed:
            continue
        nx, ny = other[0] - seed[0], other[1] - seed[1]
        cut = (other[0] ** 2 + other[1] ** 2 - seed[0] ** 2 - seed[1] ** 2) * .5
        result = []
        for a, b in zip(poly, poly[1:] + poly[:1]):
            da, db = nx * a[0] + ny * a[1] - cut, nx * b[0] + ny * b[1] - cut
            if da <= 0.000001:
                result.append(a)
            if (da < -0.000001 and db > 0.000001) or (db < -0.000001 and da > 0.000001):
                t = da / (da - db)
                result.append((a[0] + (b[0] - a[0]) * t, a[1] + (b[1] - a[1]) * t))
        poly = result
    return poly


def broken_edge(poly):
    outline = []
    for a, b in zip(poly, poly[1:] + poly[:1]):
        outline.append(a)
        length = math.dist(a,b)
        if length < 7 or any(abs(a[axis] - b[axis]) < .001 and abs(abs(a[axis]) - 48) < .001 for axis in (0,1)):
            continue
        lo, hi = sorted((a,b))
        dx, dy = hi[0]-lo[0], hi[1]-lo[1]
        phase = math.sin(lo[0]*2.21 + lo[1]*3.67 + hi[0]*.97 + hi[1])
        mid = ((a[0]+b[0])*.5 + dy / length * phase * 1.8,
               (a[1]+b[1])*.5 - dx / length * phase * 1.8)
        outline.append((max(-48.,min(48.,mid[0])),max(-48.,min(48.,mid[1]))))
    return outline


def add_face(group, points, uv=None, shift=(0,0)):
    if uv is None:
        uv = [((p[0] + shift[0]) / 95., (p[1] + shift[1]) / 95.) for p in points]
    group.append((points, uv))


def concrete_shapes(aggregate):
    rng = random.Random(4129)
    centers = [((i % 4 - 1.5) * 24., (i // 4 - 1.5) * 24.) for i in range(16)]
    seeds = [(p[0]+rng.uniform(-8.,8.), p[1]+rng.uniform(-8.,8.)) for p in centers]
    meshes = []
    for i, (seed, center) in enumerate(zip(seeds,centers)):
        poly = broken_edge(region(seed, seeds))
        dx,dy=center
        top = [(x-dx,y-dy,10.) for x,y in poly]
        bottom = [(x-dx+(seed[0]-x)*.055,y-dy+(seed[1]-y)*.055,-8.5+3.*math.sin(x*.31-y*.48)) for x,y in poly]
        lid = [(seed[0]-dx,seed[1]-dy,10.)]
        under = (seed[0]-dx,seed[1]-dy,-10.)
        front, edges = [], []
        for j in range(len(top)):
            k=(j+1)%len(top)
            add_face(front, lid+[top[j],top[k]], shift=center)
            add_face(edges,[under,bottom[k],bottom[j]])
            side_uv = [(0.,0.),(math.dist(top[j],top[k])/32.,0.),(math.dist(top[j],top[k])/32.,.65),(0.,.65)]
            add_face(edges,[top[j],bottom[j],bottom[k]],[side_uv[0],side_uv[3],side_uv[2]])
            add_face(edges,[top[j],bottom[k],top[k]],[side_uv[0],side_uv[2],side_uv[1]])
        meshes.append(write_mesh("SM_Slab_Fracture_%02d" % i,[front,edges],[TOP,aggregate]))
    return meshes


def excavation_meshes(earth):
    # Same rim on every step, a scoop-shaped depression that gets wider and deeper.
    rng=random.Random(938)
    size=12
    grid=[]
    for row in range(size+1):
        for col in range(size+1):
            edge=col in (0,size) or row in (0,size)
            jitter=lambda: 0. if edge else rng.uniform(-1.6,1.6)
            grid.append((-48.+col*96./size+jitter(),-48.+row*96./size+jitter(),edge))
    meshes=[]
    for stage in range(7):
        fraction=stage/6.
        vertices=[]
        for x,y,edge in grid:
            radius=math.hypot((x-7.)/43.,(y+5.)/42.)
            hollow=max(0.,1.-radius**1.8)
            rock=math.sin(x*.39+y*.12)*1.5+math.cos(y*.43-x*.12)*1.25
            ridge=math.sin(y*.28+x*.04)*2.1
            z=4.5 + (rock*.45 if edge else rock + ridge*.85 - (3.+14.*fraction)*hollow)
            vertices.append((x,y,z))
        faces=[]
        for row in range(size):
            for col in range(size):
                a=row*(size+1)+col
                b=a+1
                c=a+size+1
                d=c+1
                for indices in ((a,b,d),(a,d,c)) if (row+col)%2==0 else ((a,b,c),(b,d,c)):
                    add_face(faces,[vertices[i] for i in indices])
        meshes.append(write_mesh("SM_Excavation_%02d"%stage,[faces],[earth]))
    return meshes


def dirt_wall(earth):
    # Preserve the conservative collision dimensions of the shell. Jagged strata face the passage.
    faces=[]
    n=8
    for axis in range(3):
        for side in (-1,1):
            points=[]
            for row in range(n+1):
                for col in range(n+1):
                    a=-50.+col*100./n
                    b=-50.+row*100./n
                    rim=col in (0,n) or row in (0,n)
                    ridge=math.sin(a*.17+b*.27)*3.1+math.sin(b*.31+a*.069)*3.2
                    depth=50.-(0. if rim else 2.8+abs(ridge))
                    p=[side*depth,a,b]
                    points.append(tuple(p[-axis:]+p[:-axis]) if axis else tuple(p))
            for row in range(n):
                for col in range(n):
                    a=row*(n+1)+col
                    ids=((a,a+1,a+n+2),(a,a+n+2,a+n+1))
                    for tri in ids:
                        if side<0:
                            tri=tri[::-1]
                        add_face(faces,[points[i] for i in tri],[(i%(n+1)/n,i//(n+1)/n) for i in tri])
    return write_mesh("SM_DigRoughEarthShell",[faces],[earth])


def build_geometry():
    concrete = weathered_material("M_DigExposedAggregate","/Game/Prison/Materials/Concrete",
        "Dirty_Concrete_Floor_tjencicew_2K_BaseColor","Dirty_Concrete_Floor_tjencicew_2K_Normal",.92,1.8)
    earth = weathered_material("M_DigFreshEarth","/Game/Abandoned_Court/Textures/Tiling",
        "TT_Dirt_Basecolor","TT_Dirt_Normal",.96,2.4,True)
    return concrete_shapes(concrete), excavation_meshes(earth), dirt_wall(earth), earth


def rough_edges():
    """Create the chipped lip and a small collision-enabled clod for impact bursts."""
    aggregate = u.load_asset(BASE + "/M_DigExposedAggregate")
    outer, inner = [], []
    rng = random.Random(545)
    for i in range(32):
        angle = math.tau*i/32
        x,y=math.cos(angle),math.sin(angle)
        radius=48./max(abs(x),abs(y))
        edge=radius*.82 + rng.uniform(-1.6,2.4)
        outer.append((radius*x,radius*y,.08))
        inner.append((edge*x,edge*y,.1+rng.uniform(-1.7,.45)))
    top,side=[],[]
    for i in range(len(inner)):
        j=(i+1)%len(inner)
        add_face(top,[inner[i],outer[i],outer[j]])
        add_face(top,[inner[i],outer[j],inner[j]])
        a,b=inner[i],inner[j]
        lower_a=(a[0]*1.018,a[1]*1.018,-15.+rng.uniform(-2,2))
        lower_b=(b[0]*1.018,b[1]*1.018,-15.+rng.uniform(-2,2))
        add_face(side,[a,b,lower_a],[(0,0),(.25,0),(0,.5)])
        add_face(side,[lower_a,b,lower_b],[(0,.5),(.25,0),(.25,.5)])
    rim=write_mesh("SM_DigRaggedRim",[top,side],[TOP,aggregate])

    ring=[(1.7,0.,.1),(.8,1.43,-.1),(-1.25,1.05,.32),(-1.7,-.45,0.),(-.3,-1.45,-.22),(1.2,-1.0,.2)]
    peak=(.23,-.25,1.05)
    foot=(-.19,.1,-.83)
    shard=[]
    for i in range(len(ring)):
        j=(i+1)%len(ring)
        add_face(shard,[peak,ring[i],ring[j]],[(.3,.4),(0.,0.),(.85,.2)])
        add_face(shard,[foot,ring[j],ring[i]],[(.6,.3),(.85,.2),(0.,0.)])
    clod=write_mesh("SM_DigLooseClod",[shard],[aggregate])
    body=clod.get_editor_property("body_setup")
    collision=body.get_editor_property("agg_geom")
    collision.set_editor_property("box_elems",[])
    sphere=u.KSphereElem()
    sphere.set_editor_property("radius",1.3)
    collision.set_editor_property("sphere_elems",[sphere])
    body.set_editor_property("agg_geom",collision)
    body.set_editor_property("collision_trace_flag",u.CollisionTraceFlag.CTF_USE_SIMPLE_AND_COMPLEX)
    assert ASSETS.save_loaded_asset(clod)
    return rim,clod
