"""정식 빌드 후 플레이어 시작 연출 애셋을 한 번만 연결한다."""

import unreal


def configure_player_startup():
    """새 C++ 속성이 로드되었을 때만 블루프린트 기본값을 저장한다."""
    assets = unreal.EditorAssetLibrary
    character_path = "/Game/Blueprints/Player/BP_LostArkCharacter"
    montage_path = "/Game/PlayerCharacter/Animations/AM_Player_KneelToStand"
    animation_path = "/Game/PlayerCharacter/Animations/ABP_PlayerCharacter"
    if not all(assets.does_asset_exist(path) for path in (character_path, montage_path, animation_path)):
        return

    character = unreal.load_asset(character_path)
    if assets.get_metadata_tag(character, "PlayerStartupSetup") == "1":
        return

    defaults = unreal.get_default_object(character.generated_class())
    try:
        # 빌드 전 DLL에는 이 속성이 없으므로 기존 블루프린트를 건드리지 않는다.
        defaults.get_editor_property("startup_montage")
    except Exception:
        unreal.log("Player startup setup deferred until the updated C++ module is built.")
        return

    animation = unreal.load_asset(animation_path)
    montage = unreal.load_asset(montage_path)
    mesh = defaults.get_editor_property("mesh")
    if not mesh or not animation or not montage:
        unreal.log_error("Player startup setup failed: required animation assets or mesh are missing.")
        return

    defaults.set_editor_property("startup_montage", montage)
    mesh.set_editor_property("animation_mode", unreal.AnimationMode.ANIMATION_BLUEPRINT)
    mesh.set_editor_property("anim_class", animation.generated_class())
    if not unreal.BlueprintEditorLibrary.compile_blueprint(character):
        unreal.log_error("Player startup setup failed: character Blueprint could not compile.")
        return

    # 성공 후에는 향후 에디터 설정 변경을 덮어쓰지 않는다.
    assets.set_metadata_tag(character, "PlayerStartupSetup", "1")
    if assets.save_loaded_asset(character):
        unreal.log("Player startup montage and AnimBP linked successfully.")
    else:
        assets.remove_metadata_tag(character, "PlayerStartupSetup")
        unreal.log_error("Player startup setup could not save the character Blueprint.")


# 쿠킹·검증 명령에서는 애셋을 저장하지 않고 일반 에디터 실행에서만 연결한다.
if "-run=" not in unreal.SystemLibrary.get_command_line().lower():
    configure_player_startup()
