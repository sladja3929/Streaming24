"""에셋 저장 보조 툴세트.

-엔진 툴이 값을 바꾸고도 패키지를 dirty로 표시하지 않으면 AssetToolset.SaveAsset가 저장을 건너뜀
 (5.8의 BlueprintToolset.SetPinValue가 그랬음. 5.9 SetPinValue는 dirty를 표시함을 확인)
-5.8 AssetToolset.UpdateMetadataTags는 remove_tags로 태그를 지울 수 없었음
 (5.9 AssetToolset.UpdateMetadataTags의 removeTags는 동작함을 확인. 이 툴세트의 remove_metadata_tags는 호환용)
"""

import json

import unreal

import toolset_registry


def _load(asset_path: str) -> unreal.Object:
    if not asset_path or not asset_path.startswith('/'):
        raise RuntimeError(f'Invalid asset path: "{asset_path}"')

    if not unreal.EditorAssetLibrary.does_asset_exist(asset_path):
        raise RuntimeError(f'Asset does not exist: {asset_path}')

    asset = unreal.EditorAssetLibrary.load_asset(asset_path)

    if asset is None:
        raise RuntimeError(f'Failed to load asset: {asset_path}')

    return asset


def _dirty_package_names() -> set:
    return {package.get_name() for package in unreal.EditorLoadingAndSavingUtils.get_dirty_content_packages()}


@unreal.uclass()
class AssetMaintenanceTools(unreal.ToolsetDefinition):
    """Marks assets dirty so they can be saved, and removes package metadata tags."""

    @toolset_registry.tool_call
    @staticmethod
    def mark_assets_dirty(asset_paths: list[str]) -> str:
        """Marks assets as modified so AssetToolset.SaveAsset really writes them.

        Use after a tool changed an asset without marking it dirty: AssetToolset.SaveAsset skips
        packages that are not dirty. Check with AssetToolset.IsDirty
        or the file's modification time. Safe to call again. Uses Object.modify, so an entry is
        added to the editor undo buffer.

        Args:
            asset_paths: Content paths such as /Game/Folder/Asset or /PluginName/Folder/Asset.

        Returns:
            JSON with the asset paths that are dirty after the call and the packages still not dirty.
            Raises before changing anything if a path is invalid or an asset does not exist.
        """
        if not asset_paths:
            raise RuntimeError('asset_paths is empty')

        assets = {path: _load(path) for path in asset_paths}

        for asset in assets.values():
            asset.modify(True)

        dirty_packages = _dirty_package_names()
        dirty = []
        failed = []

        for path, asset in assets.items():
            package_name = asset.get_outermost().get_name()

            if package_name in dirty_packages:
                dirty.append(path)
            else:
                failed.append({'asset': path, 'reason': f'Package {package_name} is still not dirty'})

        return json.dumps({'dirty': dirty, 'failed': failed})

    @toolset_registry.tool_call
    @staticmethod
    def remove_metadata_tags(asset_path: str, tags: list[str]) -> str:
        """Removes package metadata tags from an asset and marks it dirty (save with AssetToolset.SaveAsset).

        Kept for compatibility: in 5.8 AssetToolset.UpdateMetadataTags failed to convert remove_tags (works in 5.9).
        Tag names match case-insensitively (FName). Removing a tag that does not exist is a no-op.

        Args:
            asset_path: Content path such as /Game/Folder/Asset.
            tags: Metadata tag names to remove.

        Returns:
            JSON with the removed tags (stored names), the tags that were not present, the remaining
            tags and whether the package is dirty.
        """
        if not tags:
            raise RuntimeError('tags is empty')

        asset = _load(asset_path)
        existing = {str(key).lower(): str(key) for key in unreal.EditorAssetLibrary.get_metadata_tag_values(asset).keys()}
        removed = sorted({existing[tag.lower()] for tag in tags if tag.lower() in existing})
        missing = [tag for tag in tags if tag.lower() not in existing]

        if removed:
            asset.modify(True)

        for tag in removed:
            unreal.EditorAssetLibrary.remove_metadata_tag(asset, tag)

        remaining = {str(key): str(value) for key, value in unreal.EditorAssetLibrary.get_metadata_tag_values(asset).items()}
        remaining_lower = {key.lower() for key in remaining}
        still_present = [tag for tag in removed if tag.lower() in remaining_lower]

        if still_present:
            raise RuntimeError(f'Failed to remove metadata tags {still_present} from {asset_path}')

        dirty = asset.get_outermost().get_name() in _dirty_package_names()

        return json.dumps({'removed': removed, 'not_present': missing, 'remaining': remaining, 'dirty': dirty})
