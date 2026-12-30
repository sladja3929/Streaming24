//UE 재질 M_GoodSky_StarField의 Custom 노드 S24_StarField에 넣는 코드. 고치면 노드에 다시 넣고 재질을 저장
//입력(재질을 다시 만들 때의 연결. 바탕은 M_GoodSky_Sun_Stars_Moon의 복제본)
//  D: 천구에 고정된 방향(S24_SkyFixedDir 노드) / Up: 시선의 위쪽 성분(-CameraVector.z) / T: Time(주기 60초)
//  StarGain: Star Field Gain(1.0) / MilkyGain: Star Field Milky Way(0.7) / Tex: T_Sky_MilkyWay_BC / Vis: UseStar x Star Visibility
//출력(float3)은 Multiply_5의 A로. 가시도는 이 노드 뒤에서 곱하므로 Vis는 계산을 건너뛸지 정하는 데만 씀
//S24: 별을 점으로 직접 그림. 천구 고정 방향 D를 정육면체 6면의 칸으로 나누고, 일부 칸에만 별을 칸 안 아무 자리에나 둠
//별이 칸 경계를 넘을 수 있어 이웃 칸까지 계산함. 칸을 많이 채우거나 별을 경계에서 떼어 놓으면 간격이 고르게 되어 격자처럼 보임(실제 하늘은 무작위에 가까움)
struct FS24
{
    uint3 pcg(uint3 v)
    {
        v = v * 1664525u + 1013904223u;
        v.x += v.y * v.z; v.y += v.z * v.x; v.z += v.x * v.y;
        v ^= v >> 16u;
        v.x += v.y * v.z; v.y += v.z * v.x; v.z += v.x * v.y;
        return v;
    }
    float3 h3(uint3 v) { return float3(pcg(v) >> 8u) / 16777216.0; }
    float3 tint(float t)
    {
        float3 c = lerp(float3(1.0, 0.66, 0.42), float3(1.0, 0.90, 0.78), smoothstep(0.0, 0.25, t));
        c = lerp(c, float3(0.95, 0.97, 1.0), smoothstep(0.25, 0.55, t));
        return lerp(c, float3(0.66, 0.79, 1.0), smoothstep(0.55, 1.0, t));
    }
    //N: 면 한 변의 칸 수, Occ: 별이 있는 칸 비율(0.4에서 자름. 더 채우면 간격이 고르게 됨), FMin~FMax: 이 층의 밝기 범위. 층끼리 이어져 전체가 별 수 = 상수 x 밝기^-1.2를 따름
    float3 layer(float3 D, float N, uint Id, float Occ, float FMin, float FMax, float Px, float PxMid, float Low, float T)
    {
        //칸이 몇 픽셀밖에 안 되는 작은 화면에서는 뭉개진 잡음이 되므로 뺌. 화면 안 위치에 따라 달라지지 않게 화면 중앙의 픽셀 크기로 정함
        float cellRad = 1.5707963 / N;
        float fade = saturate(cellRad / (PxMid * 2.0) - 1.0);
        if (fade <= 0.0) { return 0.0; }
        Occ = min(Occ, 0.4);
        float3 a = abs(D);
        uint face; float2 p; float3 ax, ux, vx;
        if (a.x >= a.y && a.x >= a.z) { ax = float3(sign(D.x), 0, 0); ux = float3(0, 1, 0); vx = float3(0, 0, 1); p = D.yz / a.x; face = D.x > 0 ? 0u : 1u; }
        else if (a.y >= a.z) { ax = float3(0, sign(D.y), 0); ux = float3(1, 0, 0); vx = float3(0, 0, 1); p = D.xz / a.y; face = D.y > 0 ? 2u : 3u; }
        else { ax = float3(0, 0, sign(D.z)); ux = float3(1, 0, 0); vx = float3(0, 1, 0); p = D.xy / a.z; face = D.z > 0 ? 4u : 5u; }
        //면 안에서 칸의 각 크기를 고르게 함
        float2 g = (atan(p) * 1.2732395 * 0.5 + 0.5) * N;
        //별이 닿는 거리(칸 단위). 1.5는 면 모서리에서 칸이 좁아지는 몫. 칸 반 개를 넘으면 잘리므로 거기서 0이 되게 함
        float base = max(0.00032, Px * 0.55);
        bool big = FMax > 5.0;
        float reach = min((big ? 0.0072 : base * 3.3) * 1.5 / cellRad, 0.5);
        float2 c0 = floor(g - 0.5);
        float3 sum = 0.0;
        [loop] for (uint i = 0u; i < 4u; i++)
        {
            float2 cell = c0 + float2(i & 1u, i >> 1u);
            float2 off = max(cell - g, g - cell - 1.0);
            if (max(off.x, off.y) > reach || min(cell.x, cell.y) < 0.0 || max(cell.x, cell.y) > N - 1.0) { continue; }
            uint3 key = uint3(uint(cell.x), uint(cell.y), face + Id * 8u);
            float3 q = h3(key + uint3(911u, 353u, 64u));
            //Occ가 은하수 밝기에 따라 픽셀마다 달라서, 딱 자르면 경계에 걸린 별이 반쪽만 남음
            float exist = saturate((Occ - q.x) * 25.0);
            if (exist <= 0.0) { continue; }
            float3 r = h3(key);
            //다른 면의 별은 계산하지 않으므로 면 가장자리 칸에서만 경계에서 떨어뜨림
            float2 lo = cell < 0.5 ? 0.35 : 0.0;
            float2 hi = cell > N - 1.5 ? 0.65 : 1.0;
            float2 s = tan(((cell + lerp(lo, hi, r.xy)) / N * 2.0 - 1.0) * 0.7853982);
            float3 S = normalize(ax + ux * s.x + vx * s.y);
            float d2 = dot(D - S, D - S);
            float flux = pow(lerp(pow(FMin, -1.2), pow(FMax, -1.2), r.z), -0.8333333);
            //화면 픽셀보다 작은 별은 픽셀 크기로 넓히고 그만큼 어둡게 해 총 밝기를 지킴. 밝은 별은 화면에서도 더 크게 보이게 함
            float k = 0.00065 / base;
            float sig = base * (1.0 + 0.11 * max(log2(flux / 3.7), 0.0));
            float edge = sqrt(d2) / (reach * cellRad / 1.5);
            float core = exp(-d2 / (2.0 * sig * sig)) * k * k * saturate((1.0 - edge) * 4.0);
            float glow = big ? 0.0008 * flux / (1.0 + d2 / (0.0025 * 0.0025)) * saturate(1.0 - edge) : 0.0;
            //반짝임: 주기 60초로 되감기는 시간에 정수 진동수만 곱해 이음매가 없음
            float w = 6.2831853 / 60.0;
            float tw = sin(T * w * floor(35.0 + 50.0 * q.y) + q.z * 40.0) * sin(T * w * floor(95.0 + 60.0 * q.z) + q.y * 40.0);
            sum += tint(q.y) * (core * flux + glow) * (1.0 + tw * lerp(0.18, 0.6, Low)) * exist;
        }
        return sum * fade;
    }
};
FS24 s;
float px = max(length(ddx(D)), length(ddy(D)));
float pxMid = 2.0 * View.ViewSizeAndInvSize.w / abs(View.ViewToClip[1][1]);
//낮에는 별을 계산하지 않음
[branch] if (Vis <= 0.0) { return 0.0; }
//은하면의 법선과 중심. 게임 첫날 한밤에 중심이 모닥불 카메라 쪽(yaw 208, 고도 30도)에 오게 정함. 천구가 항성일로 돌아 하루에 약 1도씩 옮겨 감
float3 G = float3(-0.5748, 0.2701, -0.7724);
float3 C = float3(-0.7619, 0.1677, 0.6256);
float low = saturate(1.0 - Up * 2.2);
//은하수: 은하 경도·위도로 띠 텍스처를 읽음. 경도가 되감기는 곳의 이음매를 막으려 밉은 픽셀 크기로 직접 정함
float lat = asin(clamp(dot(D, G), -1.0, 1.0));
float3 mw = 0.0;
[branch] if (abs(lat) < 0.785)
{
    float lon = atan2(dot(D, cross(G, C)), dot(D, C));
    float2 uv = float2(lon * 0.15915494 + 0.5, 0.5 - lat * 0.63661977);
    mw = Tex.SampleLevel(TexSampler, uv, max(log2(px / 0.00153398), 0.0)).rgb;
}
float dust = saturate(dot(mw, 0.8));
//맨눈에 가까운 은은한 밝기. 어두운 바깥쪽을 더 눌러 띠가 드러나게 함
mw = pow(mw, 1.35);
//별이 많은 곳과 적은 곳이 10~25도 크기로 은근히 갈리게 함. 없으면 어디나 같은 밀도라 벽지처럼 보임
float clump = 1.0 + 0.42 * (sin(dot(D, float3(13.0, -9.0, 11.0)) + 1.3) + sin(dot(D, float3(-17.0, 21.0, 8.0)) + 4.1) + sin(dot(D, float3(9.0, 25.0, -28.0)) + 2.2));
clump = clamp(clump, 0.25, 2.0);
//층마다 칸의 방향을 돌려 칸 줄이 겹치지 않게 함
float3 st = s.layer(mul(float3x3(0.884374, -0.057978, 0.463165, 0.166803, 0.965992, -0.197575, -0.435959, 0.251987, 0.863969), D), 40.0, 0u, 0.10, 3.7, 50.0, px, pxMid, low, T);
st += s.layer(mul(float3x3(0.442340, -0.845082, 0.300286, 0.673053, 0.534089, 0.511614, -0.592735, -0.024199, 0.805034), D), 113.0, 1u, (0.12 + 0.05 * dust) * clump, 0.50, 3.7, px, pxMid, low, T);
st += s.layer(mul(float3x3(0.622552, -0.747511, 0.231638, 0.038213, -0.266604, -0.963048, 0.781645, 0.608399, -0.137410), D), 230.0, 2u, (0.08 + 0.17 * dust) * clump, 0.17, 0.50, px, pxMid, low, T);
return st * StarGain + mw * MilkyGain * lerp(1.0, 0.45, low);
