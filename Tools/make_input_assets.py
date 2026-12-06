# Creates the mod's rebindable key assets (run headless in the editor, see the command below).
# The game lists child input mapping contexts parented to MC_PlayerActions in Options > Controls > Keybinds,
# one section per context, with every action that has PlayerMappableKeySettings.
#
#   UnrealEditor-Cmd.exe FactoryGame.uproject -run=pythonscript -script="<this file>" -unattended -nop4 -nosplash
import unreal

FOLDER = "/FicsitPowerArmor/Input"
CATEGORY = "FICSIT Exosuit"
PARENT = "/Game/FactoryGame/Inputs/Player/MC_PlayerActions.MC_PlayerActions"

# Asset name, mapping name (saved in the player's key settings), shown name, default key.
ACTIONS = [
    ("IA_FPA_ModuleScreen", "FPA_ModuleScreen", "Open Module Screen", "K"),
    ("IA_FPA_ThirdPerson", "FPA_ThirdPerson", "Toggle Third Person View", "L"),
    ("IA_FPA_Boost", "FPA_Boost", "Boost Jets (dash in the air)", "LeftAlt"),
]

tools = unreal.AssetToolsHelpers.get_asset_tools()
lib = unreal.EditorAssetLibrary


def set_prop(obj, names, value):
    for name in names:
        try:
            obj.set_editor_property(name, value)
            return
        except Exception as error:
            last = error
    raise last


def make_asset(name, cls):
    path = FOLDER + "/" + name
    if lib.does_asset_exist(path):
        lib.delete_asset(path)
    factory = unreal.DataAssetFactory()
    factory.set_editor_property("data_asset_class", cls)
    asset = tools.create_asset(name, FOLDER, cls, factory)
    if not asset:
        raise RuntimeError("Could not create " + path)
    return asset


def make_key(name):
    key = unreal.Key()
    try:
        key.set_editor_property("key_name", name)
    except Exception:
        key.import_text(name)
    return key


context = make_asset("MC_FicsitPowerArmor", unreal.FGChildInputMappingContext)
set_prop(context, ["m_display_name", "mDisplayName"], CATEGORY)
set_prop(context, ["m_menu_priority", "mMenuPriority"], 100.0)
set_prop(context, ["m_parent_context", "mParentContext"], unreal.load_asset(PARENT))

for asset_name, mapping_name, display_name, key_name in ACTIONS:
    action = make_asset(asset_name, unreal.InputAction)
    action.set_editor_property("value_type", unreal.InputActionValueType.BOOLEAN)
    settings = unreal.new_object(unreal.PlayerMappableKeySettings, outer=action)
    settings.set_editor_property("name", mapping_name)
    settings.set_editor_property("display_name", display_name)
    settings.set_editor_property("display_category", CATEGORY)
    action.set_editor_property("player_mappable_key_settings", settings)
    lib.save_loaded_asset(action, only_if_is_dirty=False)
    context.map_key(action, make_key(key_name))
    unreal.log("FPA input: {} -> {} ({})".format(asset_name, key_name, display_name))

lib.save_loaded_asset(context, only_if_is_dirty=False)
for mapping in context.get_editor_property("mappings"):
    unreal.log("FPA input mapping: {} = {}".format(mapping.get_editor_property("action").get_name(),
                                                 mapping.get_editor_property("key").get_editor_property("key_name")))
unreal.log("FPA input assets done")
