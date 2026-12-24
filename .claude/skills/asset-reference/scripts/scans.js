//CC0 스캔(Poly Haven, ambientCG)을 찾고 받는 도구
//  node scans.js find <말> [말...]            이름·태그에 말이 하나라도 든 것 (영어로)
//  node scans.js thumbs <폴더> <이름...>      미리보기 그림을 폴더에 받음
//  node scans.js size <이름...>               받을 파일 수와 크기 (아무것도 받지 않음)
//  node scans.js get <이름...>                ArtSource/Scans/<이름>/에 2K로 받음 (matkit.scan_file이 읽는 배치)
//이름으로 출처를 가림: Poly Haven은 pine_bark처럼 소문자, ambientCG는 Bark010처럼 대문자로 시작
const fs = require('fs');
const path = require('path');
const { execFileSync } = require('child_process');

const SCANS = path.resolve(__dirname, '../../../../ArtSource/Scans');
const HOSTS = /(^|\.)(polyhaven\.(com|org)|ambientcg\.com)$|^acg-(media|download)\.struffelproductions\.com$/;
const AGENT = { 'User-Agent': 'asset-fetch/1.0' };
const MAPS = [['Diffuse', 'diff'], ['nor_gl', 'nor'], ['Rough', 'rough'], ['Displacement', 'disp'], ['AO', 'ao']];

async function request(url)
{
    const check = u =>
    {
        if (!HOSTS.test(new URL(u).hostname)) throw new Error('허용하지 않은 주소: ' + new URL(u).hostname);
    };

    check(url);
    const r = await fetch(url, { headers: AGENT, signal: AbortSignal.timeout(120000) });
    check(r.url);                                        //넘겨받은 주소도 확인 (ambientCG는 내려받기 서버로 넘김)

    if (!r.ok) throw new Error(`${r.status} ${url}`);

    return r;
}

const json = async url => (await request(url)).json();
const isAmbient = id => /^[A-Z]/.test(id);

async function save(url, file)
{
    fs.mkdirSync(path.dirname(file), { recursive: true });
    fs.writeFileSync(file, Buffer.from(await (await request(url)).arrayBuffer()));
}

async function ambient(params)
{
    return (await json('https://ambientcg.com/api/v2/full_json?' + new URLSearchParams(params))).foundAssets || [];
}

function checkId(id)
{
    if (!/^[\w-]+$/.test(id)) throw new Error('이름에 쓸 수 없는 글자: ' + id);
}

//받을 파일 목록: [주소, Scans 폴더 기준 경로, 크기]
async function plan(id)
{
    checkId(id);

    if (isAmbient(id))
    {
        const found = (await ambient({ id, include: 'downloadData' })).find(a => a.assetId === id);

        if (!found) throw new Error('ambientCG에 없음: ' + id);

        const zips = Object.values(found.downloadFolders || {}).flatMap(f => f.downloadFiletypeCategories?.zip?.downloads || []);
        const zip = zips.find(d => d.attribute === '2K-JPG');

        if (!zip) throw new Error(`${id}: 2K-JPG가 없음. 있는 것 ${zips.map(d => d.attribute).join(' ')}`);

        return [[`https://ambientcg.com/get?file=${id}_2K-JPG.zip`, `${id}/${id}.zip`, Number(zip.size)]];
    }

    const d = await json('https://api.polyhaven.com/files/' + id);
    const MODEL = 2;                                     //info의 type. 텍스처(1)에도 glTF가 있어 파일 목록만으로는 가릴 수 없음

    if ((await json('https://api.polyhaven.com/info/' + id)).type === MODEL)
    {
        const g = d.gltf['2k'].gltf;
        return [[g.url, `${id}/${id}.gltf`, g.size], ...Object.entries(g.include || {}).map(([p, f]) => [f.url, `${id}/${p}`, f.size])];
    }

    return MAPS.flatMap(([map, name]) =>
    {
        const e = d[map]?.['2k'];
        const f = e && (map === 'Displacement' ? e.png || e.jpg : e.jpg || e.png);

        if (!f) console.log(`${id}: ${map} 없음`);

        return f ? [[f.url, `${id}/${name}.${f.url.split('.').pop()}`, f.size]] : [];
    });
}

const commands = {
    async find(words)
    {
        words = words.map(w => w.replace(/[^\w -]/g, '').trim()).filter(Boolean);

        if (!words.length) throw new Error('영어 낱말로 찾는다');

        const re = new RegExp(words.join('|'), 'i');

        for (const type of ['textures', 'models'])
        {
            const all = Object.entries(await json('https://api.polyhaven.com/assets?t=' + type));
            const hit = all.filter(([id, v]) => re.test([id, v.name, ...(v.tags || [])].join(' '))).map(([id]) => id);
            console.log(`Poly Haven ${type} ${hit.length}: ${hit.join(' ')}`);
        }

        for (const q of words)
        {
            const hit = await ambient({ q, type: 'Material', limit: 60 });
            console.log(`ambientCG "${q}" ${hit.length}: ${hit.map(a => a.assetId).join(' ')}`);
        }
    },

    async thumbs([folder, ...ids])
    {
        if (!ids.length) throw new Error('thumbs <폴더> <이름...>');

        ids.forEach(checkId);
        const names = ids.filter(isAmbient);
        const found = names.length ? await ambient({ id: names.join(','), include: 'imageData', limit: names.length }) : [];

        await Promise.all(ids.map(async id =>
        {
            const images = found.find(a => a.assetId === id)?.previewImage;
            const url = isAmbient(id) ? images && (images['256-JPG-FFFFFF'] || images['256-PNG'] || Object.values(images)[0])
                : `https://cdn.polyhaven.com/asset_img/thumbs/${id}.png?width=256&height=256`;

            if (!url) return console.log('미리보기 없음: ' + id);

            await save(url, path.join(folder, `${id}.${/\.jpg/i.test(url) ? 'jpg' : 'png'}`));
        }));
        console.log(`${ids.length}개 → ${folder}`);
    },

    async size(ids)
    {
        for (const id of ids)
        {
            const files = await plan(id);
            console.log(`${id}: ${(files.reduce((a, f) => a + f[2], 0) / 1e6).toFixed(1)} MB, ${files.map(f => f[1].slice(id.length + 1)).join(' ')}`);
        }
    },

    async get(ids)
    {
        for (const id of ids)
        {
            const dir = path.join(SCANS, id);

            if (fs.existsSync(dir))
            {
                console.log(`${id}: 이미 있음`);
                continue;
            }

            //다 받은 뒤에만 제자리로 옮김. 중간에 끊긴 폴더를 "이미 있음"으로 보지 않게
            const files = await plan(id);
            fs.mkdirSync(SCANS, { recursive: true });
            const tmp = fs.mkdtempSync(path.join(SCANS, '.tmp_'));

            try
            {
                for (const [url, rel] of files)
                {
                    const file = path.resolve(tmp, rel);

                    if (!file.startsWith(path.join(tmp, id) + path.sep)) throw new Error('폴더 밖을 가리키는 경로: ' + rel);

                    await save(url, file);
                }

                const zip = path.join(tmp, id, id + '.zip');

                if (fs.existsSync(zip))
                {
                    execFileSync('C:/Windows/System32/tar.exe', ['-xf', zip, '-C', path.join(tmp, id)]);

                    for (const f of fs.readdirSync(path.join(tmp, id)))
                    {
                        if (!/\.(jpg|png)$/i.test(f) || /NormalDX/.test(f)) fs.rmSync(path.join(tmp, id, f), { recursive: true });
                    }
                }

                fs.renameSync(path.join(tmp, id), dir);
            }
            finally
            {
                fs.rmSync(tmp, { recursive: true, force: true });
            }

            console.log(`${id}: ${fs.readdirSync(dir).join(' ')}`);
        }

        console.log('docs/AssetLicenses.md "CC0 스캔" 표에 받은 것을 적는다');
    },
};

const [command, ...args] = process.argv.slice(2);

if (!commands[command] || !args.length)
{
    console.log(fs.readFileSync(__filename, 'utf8').split('\n').slice(0, 7).join('\n'));
    process.exit(1);
}

commands[command](args).catch(e =>
{
    console.error(e.message);
    process.exit(1);
});
