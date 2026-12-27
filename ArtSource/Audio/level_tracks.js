//레코드판 곡의 체감 음량(LUFS)을 맞추고 끝의 긴 무음을 잘라 UE 임포트용 WAV로 변환
//사용: node ArtSource/Audio/level_tracks.js <원본 파일 또는 폴더>...
//결과: WorkData/Record/audio/SW_Record_<원본 이름>.wav (git 미추적. 원본에서 언제든 다시 만듦)
//ffmpeg이 PATH에 있어야 함
const { spawnSync } = require("child_process");
const fs = require("fs");
const path = require("path");

//모든 곡을 맞추는 음량. 압축 없이 크기만 바꿈
const TARGET_LUFS = -20;

//키웠을 때 넘지 않을 최고점. 넘으면 곡이 목표보다 작게 나오고 결과에 표시
const MAX_TRUE_PEAK = -1;

//이보다 작으면 무음으로 봄
const SILENCE_DB = -60;

//곡 끝의 무음을 이만큼만 남김. 길면 다음 곡으로 넘어갈 때 음악이 멈춘 것처럼 들림
const TAIL_SECONDS = 2;

const OUT_DIR = path.join(__dirname, "../../WorkData/Record/audio");
const SOURCE_TYPES = [".flac", ".wav", ".mp3", ".ogg"];

function run(args)
{
	const result = spawnSync("ffmpeg", ["-hide_banner", "-nostdin", ...args], { encoding: "utf8", maxBuffer: 1 << 28 });

	if (result.error || result.status !== 0)
	{
		throw new Error(`ffmpeg 실패: ${args.join(" ")}\n${result.error || result.stderr.slice(-800)}`);
	}

	return result.stderr;
}

function measure(file)
{
	const log = run(["-i", file, "-map", "0:a:0", "-af", `silencedetect=n=${SILENCE_DB}dB:d=0.2,ebur128=peak=true:framelog=quiet`, "-f", "null", "-"]);
	const summary = log.slice(log.lastIndexOf("Summary:"));
	const time = [...log.matchAll(/time=(\d+):(\d+):([\d.]+)/g)].pop();
	const length = time[1] * 3600 + time[2] * 60 + Number(time[3]);
	const starts = [...log.matchAll(/silence_start: (-?[\d.]+)/g)].map(m => Number(m[1]));
	const ends = [...log.matchAll(/silence_end: ([\d.]+)/g)].map(m => Number(m[1]));
	const last = starts.length - 1;

	return {
		lufs: Number(summary.match(/I:\s+(-?[\d.]+) LUFS/)[1]),
		range: Number(summary.match(/LRA:\s+(-?[\d.]+) LU/)[1]),
		peak: Number(summary.match(/Peak:\s+(-?[\d.]+) dBFS/)[1]),
		length,
		head: starts.length && starts[0] <= 0.05 ? ends[0] : 0,
		tail: last >= 0 && (ends.length <= last || length - ends[last] < 0.1) ? length - starts[last] : 0
	};
}

const files = process.argv.slice(2).flatMap(arg =>
	fs.statSync(arg).isDirectory()
		? fs.readdirSync(arg).filter(name => SOURCE_TYPES.includes(path.extname(name).toLowerCase())).map(name => path.join(arg, name))
		: [arg]);

if (!files.length)
{
	console.error("원본 파일이나 폴더를 넘겨야 함");
	process.exit(1);
}

fs.mkdirSync(OUT_DIR, { recursive: true });

for (const file of files)
{
	const name = path.basename(file, path.extname(file));

	//에셋 이름이 되므로 영문·숫자만
	if (!/^[A-Za-z0-9]+$/.test(name))
	{
		throw new Error(`원본 이름은 영문과 숫자만 써야 함: ${path.basename(file)}`);
	}

	const before = measure(file);
	const gain = Math.min(TARGET_LUFS - before.lufs, MAX_TRUE_PEAK - before.peak);
	const keep = before.length - Math.max(before.tail - TAIL_SECONDS, 0);
	const fade = `afade=t=out:st=${(keep - 1).toFixed(3)}:d=1`;
	const out = path.join(OUT_DIR, `SW_Record_${name}.wav`);
	run(["-y", "-i", file, "-map", "0:a:0", "-map_metadata", "-1", "-af", `atrim=end=${keep.toFixed(3)},${before.tail > TAIL_SECONDS ? fade + "," : ""}volume=${gain.toFixed(2)}dB:precision=float,aresample=osf=s16:dither_method=triangular`, "-c:a", "pcm_s16le", out]);
	const after = measure(out);
	const short = after.lufs < TARGET_LUFS - 0.5 ? "  ※ 최고점 때문에 목표보다 작음" : "";
	console.log(`${path.basename(out)}  ${before.length.toFixed(1)} → ${after.length.toFixed(1)}초  ${before.lufs} → ${after.lufs} LUFS (${gain.toFixed(1)}dB)  최고점 ${after.peak}dB  음량 폭 ${after.range}LU  앞 무음 ${after.head.toFixed(1)}초  뒤 무음 ${after.tail.toFixed(1)}초${short}`);
}
