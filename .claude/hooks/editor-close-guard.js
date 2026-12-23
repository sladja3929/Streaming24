//PreToolUse 훅: 언리얼 에디터를 끄는 명령을 종료 확인 없이 실행하지 못하게 막는다
//-허가 조건: ap_toolset EditorSessionTools.request_editor_close가 남긴 표식(Saved/ClaudeEditorClose.json)이 1분 안에 만들어졌고 pid가 실행 중인 에디터와 같을 것
//-표식은 PIE가 꺼져 있고, 이 세션이 버린다고 밝힌 것 말고는 미저장 패키지가 없을 때만 만들어진다
//-막는 대상: 셸의 프로세스 종료 명령(이름·와일드카드·pid), 에디터를 띄운 백그라운드 작업의 TaskStop, MCP 파이썬 스크립트의 직접 종료 호출
//-한계: 종료 명령의 글자만 본다. 창 제목 등 다른 조건으로 프로세스를 골라 끄는 명령이나 다른 프로그램이 대신 끄는 경우는 잡지 못한다
const fs = require('fs');
const os = require('os');
const path = require('path');
const { execSync } = require('child_process');

const STAMP_MAX_AGE_SECONDS = 60;
const KILL_VERB = /(taskkill|tskill|stop-process|\bspps\b|\bkill\b|pkill|killall|terminate|\.kill\s*\(|closemainwindow)/i;
const EDITOR_NAME = /unreal|ue[45]editor/i;
const EDITOR_IMAGES = ['UnrealEditor', 'UnrealEditor.exe'];
//경로에 들어 있는 unreal 폴더 이름(D:/unreal/..., /d/unreal/...)은 이름 판별에서 제외
const UNREAL_PATH = /(?:[a-z]:|\/[a-z])[\\\/]+unreal(?=[\\\/])/gi;
const PATTERN_KILL = /pkill|killall/i;
const SCRIPT_QUIT = /quit_editor|request_engine_exit|RequestEngineExit|os\._exit|sys\.exit|taskkill|stop-process|["']\s*(exit|quit)\s*\\?["']/i;

function readStdin()
{
    try
    {
        return JSON.parse(fs.readFileSync(0, 'utf8'));
    }
    catch (e)
    {
        return null;
    }
}

function editorPids()
{
    try
    {
        const out = execSync('tasklist /FI "IMAGENAME eq UnrealEditor.exe" /FO CSV /NH', { encoding: 'utf8', timeout: 8000 });
        const pids = [];

        for (const line of out.split(/\r?\n/))
        {
            const match = /^"UnrealEditor\.exe","(\d+)"/i.exec(line);

            if (match)
            {
                pids.push(match[1]);
            }
        }

        return pids;
    }
    catch (e)
    {
        //조회 실패: 실행 여부를 모름
        return null;
    }
}

//명령이 이름으로 에디터를 가리키는지 (정확한 이름, 일부 이름, 와일드카드)
function namesEditor(command)
{
    const text = command.replace(UNREAL_PATH, ' ');

    if (EDITOR_NAME.test(text))
    {
        return true;
    }

    const tokens = text.split(/[\s"'`,;|(){}=]+/).filter((token) => token.length > 0);

    for (const token of tokens)
    {
        if (/[*?]/.test(token))
        {
            const pattern = token.replace(/[.+^${}()|[\]\\]/g, '\\$&').replace(/\*/g, '.*').replace(/\?/g, '.');
            const wildcard = new RegExp('^' + pattern + '$', 'i');

            if (EDITOR_IMAGES.some((image) => wildcard.test(image)))
            {
                return true;
            }
        }
        else if (PATTERN_KILL.test(text) && token.length >= 3 && !token.startsWith('-') && 'unrealeditor.exe'.includes(token.toLowerCase()))
        {
            //pkill·killall은 이름 일부만으로도 맞는다
            return true;
        }
    }

    return false;
}

function stampAllows(projectDir, pids)
{
    try
    {
        const stamp = JSON.parse(fs.readFileSync(path.join(projectDir, 'Saved', 'ClaudeEditorClose.json'), 'utf8'));
        const age = Date.now() / 1000 - Number(stamp.time);
        return age >= 0 && age <= STAMP_MAX_AGE_SECONDS && pids.includes(String(stamp.pid));
    }
    catch (e)
    {
        return false;
    }
}

function deny(reason)
{
    console.log(JSON.stringify({
        hookSpecificOutput: { hookEventName: 'PreToolUse', permissionDecision: 'deny', permissionDecisionReason: reason },
    }));
    process.exit(0);
}

//백그라운드 작업 출력이 언리얼 로그 형식이면 에디터를 띄운 작업으로 본다
function isEditorTask(sessionId, taskId)
{
    if (!sessionId || !taskId || !/^[\w-]+$/.test(taskId))
    {
        return false;
    }

    const root = path.join(os.tmpdir(), 'claude');
    let groups = [];

    try
    {
        groups = fs.readdirSync(root);
    }
    catch (e)
    {
        return false;
    }

    for (const group of groups)
    {
        const file = path.join(root, group, sessionId, 'tasks', taskId + '.output');

        if (!fs.existsSync(file))
        {
            continue;
        }

        try
        {
            const fd = fs.openSync(file, 'r');
            const buffer = Buffer.alloc(4096);
            const size = fs.readSync(fd, buffer, 0, 4096, 0);
            fs.closeSync(fd);
            const lines = buffer.toString('utf8', 0, size).split(/\r?\n/).slice(0, 12);
            return lines.filter((line) => /^Log[A-Za-z0-9]+: /.test(line)).length >= 3;
        }
        catch (e)
        {
            return false;
        }
    }

    return false;
}

const input = readStdin();

if (!input || !input.tool_input)
{
    process.exit(0);
}

const projectDir = process.env.CLAUDE_PROJECT_DIR || input.cwd || process.cwd();
const tool = input.tool_name || '';
const HOW = 'unreal-mcp로 ap_toolset.toolsets.editor_session.EditorSessionTools.request_editor_close를 먼저 호출한다. '
    + '거부되면(사용자가 만든 미저장 변경, 실행 중인 PIE) 끄지 말고 사용자에게 요청한다.';

if (tool === 'Bash' || tool === 'PowerShell')
{
    const command = String(input.tool_input.command || '');

    if (!KILL_VERB.test(command))
    {
        process.exit(0);
    }

    const pids = editorPids();

    if (pids === null)
    {
        //실행 여부를 모르면 이름으로 에디터를 가리키는 종료만 막는다
        if (namesEditor(command))
        {
            deny('언리얼 에디터 실행 여부를 확인하지 못한 채 에디터를 끄는 명령이 실행되려 했다. ' + HOW);
        }

        process.exit(0);
    }

    if (pids.length === 0)
    {
        process.exit(0);
    }

    const numbers = command.match(/\b\d{2,7}\b/g) || [];
    const targetsEditor = namesEditor(command) || numbers.some((n) => pids.includes(n));

    if (!targetsEditor || stampAllows(projectDir, pids))
    {
        process.exit(0);
    }

    deny('언리얼 에디터를 끄는 명령이 종료 확인 없이 실행되려 했다. ' + HOW);
}

if (tool === 'TaskStop')
{
    const taskId = String(input.tool_input.task_id || input.tool_input.shell_id || '');
    const pids = editorPids() || [];

    if (pids.length === 0 || !isEditorTask(input.session_id, taskId) || stampAllows(projectDir, pids))
    {
        process.exit(0);
    }

    deny('이 백그라운드 작업은 언리얼 에디터를 띄운 작업이라 멈추면 에디터가 꺼진다. ' + HOW);
}

if (/unreal-mcp/.test(tool))
{
    const name = String(input.tool_input.tool_name || '');

    if (/request_editor_close/.test(name))
    {
        process.exit(0);
    }

    if (SCRIPT_QUIT.test(JSON.stringify(input.tool_input.arguments || {})))
    {
        deny('MCP 스크립트에서 에디터를 직접 끄려 했다. ' + HOW);
    }
}

process.exit(0);
