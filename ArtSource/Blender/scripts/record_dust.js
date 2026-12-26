//판 위 먼지 무늬(T_RecordDust_Mask.png). R 채널만 쓰고 같은 시드라 다시 돌려도 같은 그림
//실행: node ArtSource/Blender/scripts/record_dust.js
const fs = require('fs'), path = require('path'), zlib = require('zlib');
const N = 512;
let seed = 20261226;
const rnd = () => { seed = (seed + 0x6D2B79F5) | 0; let t = Math.imul(seed ^ (seed >>> 15), 1 | seed); t = (t + Math.imul(t ^ (t >>> 7), 61 | t)) ^ t; return ((t ^ (t >>> 14)) >>> 0) / 4294967296; };
const px = new Float32Array(N * N);

function noise(cells)
{
	const g = Array.from({ length: (cells + 1) ** 2 }, rnd), s = t => t * t * (3 - 2 * t);
	return (x, y) =>
	{
		const u = x / N * cells, v = y / N * cells, i = Math.floor(u), j = Math.floor(v), a = s(u - i), b = s(v - j), w = cells + 1;
		return (g[j * w + i] * (1 - a) + g[j * w + i + 1] * a) * (1 - b) + (g[(j + 1) * w + i] * (1 - a) + g[(j + 1) * w + i + 1] * a) * b;
	};
}

//뭉친 정도가 다른 옅은 막
const large = noise(5), small = noise(23), fine = noise(140);

for (let y = 0; y < N; ++y)
{
	for (let x = 0; x < N; ++x)
	{
		px[y * N + x] = 0.16 + 0.22 * large(x, y) * small(x, y) + 0.14 * fine(x, y);
	}
}

const dot = (cx, cy, r, a) =>
{
	for (let y = Math.max(0, Math.floor(cy - r - 1)); y <= Math.min(N - 1, cy + r + 1); ++y)
	{
		for (let x = Math.max(0, Math.floor(cx - r - 1)); x <= Math.min(N - 1, cx + r + 1); ++x)
		{
			const c = Math.min(1, Math.max(0, r + 0.5 - Math.hypot(x - cx, y - cy)));
			px[y * N + x] = Math.max(px[y * N + x], c * a);
		}
	}
};

//먼지 알갱이
for (let i = 0; i < 3800; ++i)
{
	dot(rnd() * N, rnd() * N, 0.4 + rnd() ** 4 * 1.8, 0.4 + rnd() * 0.5);
}

//휘어진 보푸라기
for (let i = 0; i < 42; ++i)
{
	let x = rnd() * N, y = rnd() * N, d = rnd() * 6.283;
	const bend = (rnd() - 0.5) * 0.12, a = 0.45 + rnd() * 0.4;

	for (let k = 0, len = 12 + rnd() * 34; k < len; ++k)
	{
		dot(x, y, 0.45, a);
		x += Math.cos(d);
		y += Math.sin(d);
		d += bend + (rnd() - 0.5) * 0.15;
	}
}

const raw = Buffer.alloc(N * (N * 3 + 1));

for (let y = 0; y < N; ++y)
{
	for (let x = 0; x < N; ++x)
	{
		raw.fill(Math.round(Math.min(1, px[y * N + x]) * 255), y * (N * 3 + 1) + 1 + x * 3, y * (N * 3 + 1) + 4 + x * 3);
	}
}

const table = Array.from({ length: 256 }, (_, n) => { for (let k = 0; k < 8; ++k) { n = n & 1 ? 0xEDB88320 ^ (n >>> 1) : n >>> 1; } return n >>> 0; });
const crc = b => { let c = ~0; for (const v of b) { c = table[(c ^ v) & 255] ^ (c >>> 8); } return ~c >>> 0; };
const chunk = (type, data) => { const b = Buffer.concat([Buffer.from(type), data]), l = Buffer.alloc(4), c = Buffer.alloc(4); l.writeUInt32BE(data.length); c.writeUInt32BE(crc(b)); return Buffer.concat([l, b, c]); };
const head = Buffer.alloc(13);
head.writeUInt32BE(N, 0);
head.writeUInt32BE(N, 4);
head[8] = 8;
head[9] = 2;
const out = path.join(__dirname, '../../Export/RecordDust/T_RecordDust_Mask.png');
fs.writeFileSync(out, Buffer.concat([Buffer.from([137, 80, 78, 71, 13, 10, 26, 10]), chunk('IHDR', head), chunk('IDAT', zlib.deflateSync(raw)), chunk('IEND', Buffer.alloc(0))]));
console.log(out);
