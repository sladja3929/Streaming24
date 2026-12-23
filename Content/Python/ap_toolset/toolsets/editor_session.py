"""에디터 세션 관리 툴세트.

Claude가 에디터를 직접 끌 때 사용자의 미저장 작업을 잃지 않도록 확인하는 용도.
- request_editor_close: PIE 여부와 미저장 패키지를 확인하고, 문제가 없을 때만 종료 허가 표식을 남기거나 에디터를 정상 종료
- 허가 표식(Saved/ClaudeEditorClose.json)은 .claude/hooks/editor-close-guard.js가 읽는다. 표식 없이 에디터를 끄는 명령은 훅이 막는다
"""

import json
import os
import time

import unreal

import toolset_registry


STAMP_NAME = 'ClaudeEditorClose.json'
QUIT_DELAY_SECONDS = 1.5

_quit_state = {'handle': None, 'elapsed': 0.0}


def _stamp_path() -> str:
    saved = unreal.Paths.convert_relative_path_to_full(unreal.Paths.project_saved_dir())
    return os.path.join(saved, STAMP_NAME).replace('\\', '/')


def _dirty_packages() -> list:
    utils = unreal.EditorLoadingAndSavingUtils
    packages = list(utils.get_dirty_content_packages()) + list(utils.get_dirty_map_packages())
    return sorted({str(package.get_name()) for package in packages})


def _remove_stamp(path: str) -> None:
    if os.path.isfile(path):
        os.remove(path)


def _quit_tick(delta_seconds: float) -> None:
    #툴 응답이 먼저 나가도록 잠시 뒤에 종료
    _quit_state['elapsed'] += delta_seconds

    if _quit_state['elapsed'] < QUIT_DELAY_SECONDS:
        return

    if _quit_state['handle'] is not None:
        unreal.unregister_slate_post_tick_callback(_quit_state['handle'])
        _quit_state['handle'] = None

    #기다리는 사이 미저장 변경이 생겼으면 저장 확인 창이 뜨지 않게 종료를 취소
    if _dirty_packages() or unreal.get_editor_subsystem(unreal.LevelEditorSubsystem).is_in_play_in_editor():
        _remove_stamp(_stamp_path())
        unreal.log_warning('request_editor_close: unsaved changes appeared, quit cancelled')
        return

    unreal.SystemLibrary.quit_editor()


@unreal.uclass()
class EditorSessionTools(unreal.ToolsetDefinition):
    """Checks that closing the editor loses none of the user's unsaved work, then allows or performs the close."""

    @toolset_registry.tool_call
    @staticmethod
    def request_editor_close(own_unsaved_packages: str = '', quit_now: bool = True) -> str:
        """Checks whether the editor can be closed, and closes it when nothing would be lost.

        The close is refused while Play-In-Editor is running, or while any unsaved (dirty) package
        exists that is not listed in own_unsaved_packages. On refusal nothing is closed: ask the
        user to save or close the editor themselves, and show them the returned package list.

        Save your own changes before calling. List a package in own_unsaved_packages only when
        this session itself changed it and the change is meant to be thrown away (for example a
        temporary actor placed for a capture). Never list a package you did not change.

        Args:
            own_unsaved_packages: Comma-separated package names (e.g. /Game/Main) that this
                session changed and wants to discard. Empty when everything of yours is saved.
            quit_now: When True and no unsaved package is left at all, the editor quits by itself
                about 1.5 seconds after this call returns. When False, only the check is done and
                no close permission is left behind (call again with True to actually close).

        Returns:
            JSON with allowed, reason, pie_running, dirty, not_mine, discard, closing, pid.
            closing is 'graceful' (the editor is quitting), 'needs_force' (only your own
            discardable changes remain; a normal quit would open a save prompt, so end the
            process by pid within 1 minute; the permission expires after that) or 'none'.
        """
        path = _stamp_path()
        pie_running = unreal.get_editor_subsystem(unreal.LevelEditorSubsystem).is_in_play_in_editor()
        dirty = _dirty_packages()
        own = {name.strip() for name in own_unsaved_packages.split(',') if name.strip()}
        not_mine = [name for name in dirty if name not in own]
        discard = [name for name in dirty if name in own]
        result = {'allowed': False, 'reason': '', 'pie_running': pie_running, 'dirty': dirty, 'not_mine': not_mine,
                  'discard': discard, 'closing': 'none', 'pid': os.getpid()}

        if pie_running:
            result['reason'] = 'Play-In-Editor is running. Stop it only if this session started it, otherwise ask the user.'
        elif not_mine:
            result['reason'] = 'Unsaved packages that this session did not declare as its own. Ask the user before closing.'

        if result['reason']:
            _remove_stamp(path)
            return json.dumps(result)

        result['allowed'] = True

        #확인만 하는 호출은 종료 허가를 남기지 않는다 (확인과 종료 사이에 생긴 변경을 놓치지 않게)
        if not quit_now:
            _remove_stamp(path)
            return json.dumps(result)

        with open(path, 'w', encoding='utf-8') as file:
            json.dump({'time': time.time(), 'pid': os.getpid(), 'discard': discard}, file)

        if discard:
            result['closing'] = 'needs_force'
            return json.dumps(result)

        if _quit_state['handle'] is None:
            _quit_state['elapsed'] = 0.0
            _quit_state['handle'] = unreal.register_slate_post_tick_callback(_quit_tick)

        result['closing'] = 'graceful'
        return json.dumps(result)
