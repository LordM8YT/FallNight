"""Sea for Sildholmen: rolling normal-mapped water and a foam band along the coast. Commandlet, editor closed.
A launcher sets FN_SEA_DIR (folder with T_FN_Sea_Normal.png, T_FN_Sea_Foam.png, SM_FN_Sea_Foam.obj).
Creates M_FN_Sea and M_FN_SeaFoam in /Game/FallNight/Sea, puts M_FN_Sea on the 'Hav' plane and the foam band at the origin.
The old M_FN_Hav is kept (not deleted), so going back is a material swap on the Hav actor.
"""
import os
import unreal

SRC = os.environ["FN_SEA_DIR"]
DEST = "/Game/FallNight/Sea"
MAP = "/Game/FallNight/Playtest/L_FN_Sildholmen"
AT = unreal.AssetToolsHelpers.get_asset_tools()
MEL = unreal.MaterialEditingLibrary
lib = unreal.EditorAssetLibrary


def imp(fn):
    t = unreal.AssetImportTask()
    t.set_editor_property("filename", os.path.join(SRC, fn))
    t.set_editor_property("destination_path", DEST)
    t.set_editor_property("automated", True)
    t.set_editor_property("save", True)
    t.set_editor_property("replace_existing", True)
    AT.import_asset_tasks([t])
    return [unreal.load_asset(p) for p in t.get_editor_property("imported_object_paths")]


normal = imp("T_FN_Sea_Normal.png")[0]
normal.set_editor_property("compression_settings", unreal.TextureCompressionSettings.TC_NORMALMAP)
normal.set_editor_property("srgb", False)
lib.save_loaded_asset(normal, False)
foamtex = imp("T_FN_Sea_Foam.png")[0]
foamtex.set_editor_property("compression_settings", unreal.TextureCompressionSettings.TC_GRAYSCALE)
foamtex.set_editor_property("srgb", False)
lib.save_loaded_asset(foamtex, False)
foam_mesh = [a for a in imp("SM_FN_Sea_Foam.obj") if isinstance(a, unreal.StaticMesh)][0]


def new_material(name):
    path = "%s/%s" % (DEST, name)
    if lib.does_asset_exist(path):
        lib.delete_asset(path)
    return AT.create_asset(name, DEST, unreal.Material, unreal.MaterialFactoryNew())


def node(m, cls, x, y):
    return MEL.create_material_expression(m, cls, x, y)


# ---- M_FN_Sea: opaque water, two panning normal layers in world space, fresnel colour.
m = new_material("M_FN_Sea")
wp = node(m, unreal.MaterialExpressionWorldPosition, -1400, 0)
mask = node(m, unreal.MaterialExpressionComponentMask, -1200, 0)
mask.set_editor_property("r", True); mask.set_editor_property("g", True)
MEL.connect_material_expressions(wp, "", mask, "")
layers = []
for i, (scale, sx, sy) in enumerate(((3200.0, 0.012, 0.007), (1300.0, -0.016, 0.005))):
    div = node(m, unreal.MaterialExpressionDivide, -1000, i * 300)
    div.set_editor_property("const_b", scale)
    MEL.connect_material_expressions(mask, "", div, "A")
    pan = node(m, unreal.MaterialExpressionPanner, -800, i * 300)
    pan.set_editor_property("speed_x", sx); pan.set_editor_property("speed_y", sy)
    MEL.connect_material_expressions(div, "", pan, "Coordinate")
    ts = node(m, unreal.MaterialExpressionTextureSample, -600, i * 300)
    ts.set_editor_property("texture", normal)
    ts.set_editor_property("sampler_type", unreal.MaterialSamplerType.SAMPLERTYPE_NORMAL)
    MEL.connect_material_expressions(pan, "", ts, "UVs")
    layers.append(ts)
sumn = node(m, unreal.MaterialExpressionAdd, -400, 100)
MEL.connect_material_expressions(layers[0], "RGB", sumn, "A")
MEL.connect_material_expressions(layers[1], "RGB", sumn, "B")
blend = node(m, unreal.MaterialExpressionNormalize, -250, 100)
MEL.connect_material_expressions(sumn, "", blend, "VectorInput")
MEL.connect_material_property(blend, "", unreal.MaterialProperty.MP_NORMAL)
deep = node(m, unreal.MaterialExpressionConstant3Vector, -600, -400)
deep.set_editor_property("constant", unreal.LinearColor(0.004, 0.035, 0.05, 1))
shallow = node(m, unreal.MaterialExpressionConstant3Vector, -600, -250)
shallow.set_editor_property("constant", unreal.LinearColor(0.03, 0.11, 0.13, 1))
fres = node(m, unreal.MaterialExpressionFresnel, -600, -100)
fres.set_editor_property("exponent", 4.0)
lerp = node(m, unreal.MaterialExpressionLinearInterpolate, -300, -300)
MEL.connect_material_expressions(deep, "", lerp, "A")
MEL.connect_material_expressions(shallow, "", lerp, "B")
MEL.connect_material_expressions(fres, "", lerp, "Alpha")
MEL.connect_material_property(lerp, "", unreal.MaterialProperty.MP_BASE_COLOR)
rough = node(m, unreal.MaterialExpressionConstant, -300, 300)
rough.set_editor_property("r", 0.07)
MEL.connect_material_property(rough, "", unreal.MaterialProperty.MP_ROUGHNESS)
spec = node(m, unreal.MaterialExpressionConstant, -300, 400)
spec.set_editor_property("r", 0.6)
MEL.connect_material_property(spec, "", unreal.MaterialProperty.MP_SPECULAR)
MEL.recompile_material(m)
lib.save_loaded_asset(m, False)

# ---- M_FN_SeaFoam: translucent white band, broken up by the foam mask, fading towards open water.
f = new_material("M_FN_SeaFoam")
f.set_editor_property("blend_mode", unreal.BlendMode.BLEND_TRANSLUCENT)
f.set_editor_property("two_sided", True)
tc = node(f, unreal.MaterialExpressionTextureCoordinate, -1200, 0)
tc.set_editor_property("u_tiling", 1.0); tc.set_editor_property("v_tiling", 0.35)
pan = node(f, unreal.MaterialExpressionPanner, -1000, 0)
pan.set_editor_property("speed_x", 0.015); pan.set_editor_property("speed_y", -0.03)
MEL.connect_material_expressions(tc, "", pan, "Coordinate")
ft = node(f, unreal.MaterialExpressionTextureSample, -800, 0)
ft.set_editor_property("texture", foamtex)
ft.set_editor_property("sampler_type", unreal.MaterialSamplerType.SAMPLERTYPE_GRAYSCALE)
MEL.connect_material_expressions(pan, "", ft, "UVs")
tc2 = node(f, unreal.MaterialExpressionTextureCoordinate, -1000, 300)
vmask = node(f, unreal.MaterialExpressionComponentMask, -850, 300)
vmask.set_editor_property("g", True)
MEL.connect_material_expressions(tc2, "", vmask, "")
inv = node(f, unreal.MaterialExpressionOneMinus, -700, 300)
MEL.connect_material_expressions(vmask, "", inv, "")
pw = node(f, unreal.MaterialExpressionPower, -550, 300)
pw.set_editor_property("const_exponent", 1.6)
MEL.connect_material_expressions(inv, "", pw, "Base")
mul = node(f, unreal.MaterialExpressionMultiply, -400, 100)
MEL.connect_material_expressions(ft, "R", mul, "A")
MEL.connect_material_expressions(pw, "", mul, "B")
add = node(f, unreal.MaterialExpressionAdd, -250, 150)
MEL.connect_material_expressions(mul, "", add, "A")
MEL.connect_material_expressions(pw, "", add, "B")
k = node(f, unreal.MaterialExpressionMultiply, -100, 150)
k.set_editor_property("const_b", 0.45)
MEL.connect_material_expressions(add, "", k, "A")
MEL.connect_material_property(k, "", unreal.MaterialProperty.MP_OPACITY)
white = node(f, unreal.MaterialExpressionConstant3Vector, -250, -150)
white.set_editor_property("constant", unreal.LinearColor(0.85, 0.9, 0.92, 1))
MEL.connect_material_property(white, "", unreal.MaterialProperty.MP_BASE_COLOR)
MEL.recompile_material(f)
lib.save_loaded_asset(f, False)
foam_mesh.set_material(0, f)
body = foam_mesh.get_editor_property("body_setup")
lib.save_loaded_asset(foam_mesh, False)

world = unreal.EditorLoadingAndSavingUtils.load_map(MAP)
foam_actor = None
for a in unreal.EditorLevelLibrary.get_all_level_actors():
    if isinstance(a, unreal.StaticMeshActor):
        if a.get_actor_label() == "Hav":
            a.static_mesh_component.set_material(0, m)
            unreal.log("FNSea: Hav -> M_FN_Sea")
        sm = a.static_mesh_component.static_mesh
        if sm and sm.get_name() == "SM_FN_Sea_Foam":
            foam_actor = a
if not foam_actor:
    foam_actor = unreal.EditorLevelLibrary.spawn_actor_from_class(unreal.StaticMeshActor, unreal.Vector(0, 0, 0), unreal.Rotator(0, 0, 0))
    foam_actor.set_actor_label("FN_SeaFoam")
foam_actor.static_mesh_component.set_static_mesh(foam_mesh)
foam_actor.static_mesh_component.set_collision_enabled(unreal.CollisionEnabled.NO_COLLISION)
foam_actor.static_mesh_component.set_editor_property("cast_shadow", False)
unreal.EditorLoadingAndSavingUtils.save_map(world, MAP)
unreal.log("FNSea: DONE")
