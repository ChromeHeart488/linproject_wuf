"""Create only missing prototype content using the installed Unreal Editor."""
import unreal as ue

root = "/Game/G1"
tools = ue.AssetToolsHelpers.get_asset_tools()
assets = ue.EditorAssetLibrary
mat = ue.MaterialEditingLibrary
prop = ue.MaterialProperty
assets.make_directory(root)


def save(obj):
    if not assets.save_loaded_asset(obj, False):
        raise RuntimeError(obj.get_path_name())


def create_material(name, monitor=False):
    if assets.does_asset_exist(root + "/" + name):
        return
    material = tools.create_asset(name, root, ue.Material, ue.MaterialFactoryNew())
    if monitor:
        material.set_editor_property("shading_model", ue.MaterialShadingModel.MSM_UNLIT)
        feed = mat.create_material_expression(material, ue.MaterialExpressionTextureSampleParameter2D, -450, 0)
        feed.set_editor_property("parameter_name", "Feed")
        feed.set_editor_property("texture", ue.load_asset("/Engine/EngineResources/DefaultTexture"))
        assert mat.connect_material_property(feed, "RGB", prop.MP_EMISSIVE_COLOR)
    else:
        for i, (param, channel, default) in enumerate([
            ("Paint", prop.MP_BASE_COLOR, .5), ("Glow", prop.MP_EMISSIVE_COLOR, 0)]):
            value = mat.create_material_expression(material, ue.MaterialExpressionVectorParameter, -400, i*300)
            value.set_editor_property("parameter_name", param)
            value.set_editor_property("default_value", ue.LinearColor(default, default, default, 1))
            assert mat.connect_material_property(value, "", channel)
    # The editor compiles the saved graph on first rendered load.
    save(material)


create_material("M_Enamel")
create_material("M_CRT", True)
for parent, name in [("DobroiMode", "BP_G1Mode"), ("DobroiPost", "BP_Post06")]:
    if assets.does_asset_exist(root + "/" + name):
        continue
    cls = ue.load_class(None, "/Script/Dobroi." + parent)
    if not cls:
        raise RuntimeError("Rebuild C++ module for " + parent)
    factory = ue.BlueprintFactory()
    factory.set_editor_property("parent_class", cls)
    bp = tools.create_asset(name, root, ue.Blueprint, factory)
    ue.BlueprintEditorLibrary.compile_blueprint(bp)
    save(bp)

mode = ue.EditorAssetLibrary.load_blueprint_class(root + "/BP_G1Mode")
post = ue.EditorAssetLibrary.load_blueprint_class(root + "/BP_Post06")
ue.get_default_object(mode).set_editor_property("post_class", post)
save(ue.load_asset(root + "/BP_G1Mode"))

level = root + "/Post06"
if not assets.does_asset_exist(level):
    editor = ue.get_editor_subsystem(ue.LevelEditorSubsystem)
    assert editor.new_level(level)
    assert editor.save_current_level()
ue.log("DOBROI_ASSETS_READY")
