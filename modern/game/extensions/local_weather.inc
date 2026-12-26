// SPDX-License-Identifier: GPL-3.0-or-later
// Pure local weather: numerical cloud/particle core adapted from Phobos-Mix Misc/Weather.cpp.
// Only bounded display pools are traversed; no simulation objects or scenario RNG are accessed.
#pragma once
namespace Weather {
using WthKind=YR_WeatherKindV1;
static YR_WeatherConfigV1 g_Cfg{};
static YR_WeatherKindV1 g_Kind[3]{};
enum {WTH_K_RAIN=0,WTH_K_SNOW=1,WTH_K_FIRE=2,WTH_K_N=3,WEATHER_DRAW_PARTICLE=1,WEATHER_CLOUD_FOG=2};
static constexpr int WTH_FX=4,WTH_PX_MAX=4096,WTH_SMOKE_MAX=192,WTH_DROP_MAX=1024,WTH_RIP_MAX=256,WTH_RIP_RMAX=12,WTH_SM_RMAX=8,WTH_DROP_GRAV=7,WTH_FLAKE_N=4;
static int g_On[3]{},g_Mode=1,g_CloudMode{};
static int Wth_ClampI(int x,int lo,int hi) {return (std::clamp)(x,lo,hi);}
struct WthCldStyle {
	const char* name;
	unsigned perm;
	int bPer, bOct, bAmp, dPer, dOct, dAmp;
	int warp, clump, squash;
	int cover, edge, blur;
};

static const WthCldStyle kCldStyle[] = {

	{ "cumulus",  0x01234567u,   6, 3, 50,  14, 3, 52,  90,  0, 50, 46, 30, 1 },

	{ "big",      0x2F8A31C5u,   3, 3, 55,   9, 3, 45,  85, 22, 54, 32, 26, 1 },

	{ "small",    0x51D0B473u,  11, 3, 62,  26, 3, 62,  80,  0, 48, 42, 30, 1 },

	{ "sheet",    0x7C31F09Bu,   5, 2, 40,   9, 2, 38,   0, 20, 40, 70, 55, 2 },

	{ "overcast", 0x9E5A2D03u,   6, 3, 42,  10, 3, 28,  60, 35, 58, 88, 58, 3 },

	{ "patchy",   0xB4C7E119u,   4, 3, 52,  16, 3, 55, 100, 55, 47, 42, 18, 1 },

	{ "streak",   0xC3E5D7A2u,   5, 3, 50,  14, 3, 50,  60, 25, 30, 40, 34, 1 },

	{ "cirrus",   0xD4F19B37u,   8, 3, 45,  18, 3, 40, 130,  0, 22, 34, 32, 1 }
};

#define CLD_STYLE_N ((int)(sizeof(kCldStyle) / sizeof(kCldStyle[0])))

struct WthPx {
	int x, y;
	int vx, vy;
	int sx;
	unsigned char len;
	unsigned char a0;
	unsigned char sz;
	unsigned char wide;
	unsigned char shape;
	unsigned char st;
	unsigned char kind;
};


struct WthSmoke {
	int x, y;
	int vx, vy;
	unsigned char age, life;
	unsigned char r0, grow;
	unsigned char a0;
};


struct WthDrop {
	int x, y;
	int px, py;
	int vx, vy;
	unsigned char age, life, a0, grav, drag, kind;
};


struct WthRip {
	int x, y;
	unsigned char age, life, r0, rmax, a0, kind;
};

static WthPx g_Px[WTH_PX_MAX];
static int g_PxN;
static int g_PxCnt[WTH_K_N];
static WthSmoke g_Smoke[WTH_SMOKE_MAX];
static WthDrop g_Drop[WTH_DROP_MAX];
static WthRip g_Rip[WTH_RIP_MAX];
static unsigned g_SmokePut, g_DropPut, g_RipPut;

static unsigned char g_SmHalf[WTH_RIP_RMAX + 1][WTH_RIP_RMAX + 1];
static int g_SmKernel;
static int g_PxW, g_PxH;
static int g_PxOk = 0;
static unsigned g_Rnd = 0x9E3779B9u;
static int g_Tick;

static unsigned Wth_Rand(void)
{
	g_Rnd ^= g_Rnd << 13;
	g_Rnd ^= g_Rnd >> 17;
	g_Rnd ^= g_Rnd << 5;
	return g_Rnd;
}

static int Wth_Range(int lo, int hi)
{
	return lo + (int)(Wth_Rand() % (unsigned)(hi - lo + 1));
}


static void Wth_SmokeAt(int x, int y)
{
	WthSmoke* s = &g_Smoke[g_SmokePut % WTH_SMOKE_MAX];

	g_SmokePut++;
	s->x = x;
	s->y = y;
	s->vx = Wth_Range(-10, 10);
	s->vy = -Wth_Range(3, 12);
	s->r0 = (unsigned char)Wth_Range(2, 7);
	s->grow = (unsigned char)Wth_Range(g_Cfg.smokeGrowLo, g_Cfg.smokeGrowHi);
	s->life = (unsigned char)Wth_Range(g_Cfg.smokeLifeLo, g_Cfg.smokeLifeHi);
	s->age = 0;
	s->a0 = (unsigned char)Wth_Range(g_Cfg.smokeALo, g_Cfg.smokeAHi);
}


static int Wth_V(int pxPerSec)
{
	return Wth_ClampI(pxPerSec * 4 * g_Cfg.speedScale / 1500, 1, 8000);
}


static void Wth_Spawn(WthPx* p, int kind, int w, int h)
{
	const WthKind* k = &g_Kind[kind];

	p->kind = (unsigned char)kind;
	p->sz = 0;
	p->shape = (unsigned char)(Wth_Rand() % WTH_FLAKE_N);
	p->st = 0;
	p->vy = Wth_Range(Wth_V(k->vLo), Wth_V(k->vHi));

	p->vx = (k->windLo || k->windHi)
	        ? p->vy * Wth_Range(k->windLo, k->windHi) / 100
	        : p->vy * Wth_Range(-k->spread, k->spread) / 100;
	p->len = (unsigned char)(k->lenHi > 0 ? Wth_Range(k->lenLo, k->lenHi) : 0);
	p->a0 = (unsigned char)Wth_Range(k->aLo, k->aHi);
	p->wide = (unsigned char)Wth_Range(k->sizeLo, k->sizeHi);
	if (k->bigRate > 0 && (int)(Wth_Rand() % 100) < k->bigRate)
		p->sz = 1;
	if (k->smokeHi > 0)
		p->st = (unsigned char)Wth_Range(1, k->smokeHi);
	p->sx = (p->vy != 0) ? (p->vx * 256) / p->vy : 0;
	p->x = Wth_Range(0, w - 1) << WTH_FX;
	p->y = Wth_Range(0, h + (int)p->len - 1) << WTH_FX;
}


static void Wth_BuildKernel(void)
{
	int r, dy, hw;

	if (g_SmKernel) return;
	g_SmKernel = 1;
	for (r = 0; r <= WTH_RIP_RMAX; r++)
		for (dy = 0; dy <= WTH_RIP_RMAX; dy++)
		{
			hw = 0;
			if (dy <= r)
				while (hw < r && (hw + 1) * (hw + 1) + dy * dy <= r * r) hw++;
			g_SmHalf[r][dy] = (unsigned char)hw;
		}
}


static inline int Wth_KindOn(int i)
{
	return g_On[i] && (g_Kind[i].alwaysParticle || g_Mode == WEATHER_DRAW_PARTICLE);
}


static void Wth_PxInit(int w, int h)
{
	int area, i, j, at = 0, total = 0;
	int need[WTH_K_N];

	if (g_PxOk && w == g_PxW && h == g_PxH) return;
	g_PxW = w;
	g_PxH = h;
	g_PxOk = 1;
	Wth_BuildKernel();
	area = w * h;


	for (i = 0; i < WTH_K_N; i++)
	{
		int on = Wth_KindOn(i);

		need[i] = 0;
		if (on)
		{
			need[i] = area / g_Kind[i].density;
			if (need[i] < 4) need[i] = 4;
			total += need[i];
		}
	}

	for (i = 0; i < WTH_K_N; i++)
	{
		int n = need[i];

		if (total > WTH_PX_MAX) n = n * WTH_PX_MAX / total;
		g_PxCnt[i] = n;
		for (j = 0; j < n; j++) Wth_Spawn(&g_Px[at + j], i, w, h);
		at += n;
	}
	g_PxN = at;

	for (i = 0; i < WTH_SMOKE_MAX; i++) g_Smoke[i].life = 0;
	for (i = 0; i < WTH_DROP_MAX; i++) g_Drop[i].life = 0;
	for (i = 0; i < WTH_RIP_MAX; i++) g_Rip[i].life = 0;
	g_SmokePut = 0;
	g_DropPut = 0;
	g_RipPut = 0;


}


static void Wth_Splash(int x, int y, int kind)
{
	const WthKind* k = &g_Kind[kind];
	int fire = (kind == WTH_K_FIRE);
	int n = Wth_Range(k->splashLo, k->splashHi);
	int i;


	if (kind != WTH_K_SNOW)
	{
		WthRip* r = &g_Rip[g_RipPut % WTH_RIP_MAX];

		g_RipPut++;
		r->x = x;
		r->y = y;
		r->age = 0;
		r->life = (unsigned char)Wth_Range(12, 18);
		r->r0 = 2 << WTH_FX;
		r->rmax = (unsigned char)(Wth_Range(g_Cfg.rippleLo, g_Cfg.rippleHi) << WTH_FX);
		r->a0 = (unsigned char)(fire ? Wth_Range(170, 230) : Wth_Range(165, 225));
		r->kind = (unsigned char)kind;
	}

	for (i = 0; i < n; i++)
	{
		WthDrop* d = &g_Drop[g_DropPut % WTH_DROP_MAX];
		int life, side, up, spread = (kind == WTH_K_SNOW) ? 3 : 8;

		g_DropPut++;
		d->x = x + (i ? Wth_Range(-spread, spread) : 0);
		d->y = y;
		d->px = d->x;
		d->py = d->y;
		d->age = 0;
		d->kind = (unsigned char)kind;
		d->grav = (unsigned char)WTH_DROP_GRAV;
		d->drag = 0;

		if (kind == WTH_K_SNOW)
		{

			int move = (int)(Wth_Rand() & 1);

			side = move ? Wth_Range(8, 28) : 0;
			up = move ? Wth_Range(4, 16) : 0;
			life = (i == 0)
			       ? Wth_Range((g_Cfg.powderLifeLo + g_Cfg.powderLifeHi) / 2,
			                   g_Cfg.powderLifeHi)
			       : Wth_Range(g_Cfg.powderLifeLo, g_Cfg.powderLifeHi);
			d->a0 = (unsigned char)((i == 0) ? 190 : Wth_Range(110, 180));
			d->grav = 0;
			d->drag = 60;
		}
		else if (i == 0)
		{

			side = Wth_Range(2, 12);
			up = fire ? Wth_Range(140, 210) : Wth_Range(96, 156);
			life = fire ? Wth_Range(6, 10) : Wth_Range(3, 4);
			d->a0 = 255;
		}
		else
		{
			int lateral = (i & 1) != 0;

			side = lateral ? Wth_Range(22, 74) : Wth_Range(4, fire ? 24 : 16);
			up = lateral ? Wth_Range(12, 48) : Wth_Range(48, fire ? 150 : 96);
			life = fire ? Wth_Range(8, 16) : Wth_Range(7, 13);
			d->a0 = (unsigned char)(fire ? Wth_Range(190, 255)
			                             : (lateral ? Wth_Range(170, 240)
			                                        : Wth_Range(150, 230)));
		}

		d->vx = (Wth_Rand() & 1) ? -side : side;
		d->vy = -up;
		if (life < 3) life = 3;
		d->life = (unsigned char)life;
	}
	if (fire)
		Wth_SmokeAt(x, y - (2 << WTH_FX));
}


static int g_LandAcc[WTH_K_N];

static void Wth_LandTick(int kind, int d, int w, int h)
{
	const WthKind* k = &g_Kind[kind];
	int rate = k->splashRate > 0 ? k->splashRate : g_PxCnt[kind] / 24;
	int x, y;

	if (rate <= 0 || d <= 0 || w < 32 || h < 32) return;
	g_LandAcc[kind] += rate * 256 * d / 60;

	if (g_LandAcc[kind] > 256 * 16) g_LandAcc[kind] = 256 * 16;
	while (g_LandAcc[kind] >= 256)
	{
		g_LandAcc[kind] -= 256;
		x = Wth_Range(8, w - 8);
		y = Wth_Range(8, h - 8);
		Wth_Splash(x << WTH_FX, y << WTH_FX, kind);
	}
}


static void Wth_PxStep(int d, int w, int h, int sdx, int sdy, unsigned mask)
{
	int i, wx = w << WTH_FX;

	if (d <= 0 && !sdx && !sdy) return;
	for (i = 0; i < g_PxN; i++)
	{
		WthPx* p = &g_Px[i];
		const WthKind* k = &g_Kind[p->kind];
		int band;

		if (!(mask & (1u << p->kind))) continue;
		band = (h + (int)p->len) << WTH_FX;
		p->x += p->vx * d - (sdx * 16);
		p->y += p->vy * d - (sdy * 16);
		if (k->sway)
		{

			int s = (g_Tick + (int)p->a0 * 5) & 127;
			if (s > 64) s = 128 - s;
			p->x += (s - 32) * k->sway * d / 5;
		}
		if (k->smokeHi > 0)
		{

			int st = (int)p->st - d;

			if (st <= 0)
			{
				Wth_SmokeAt(p->x, p->y - (((int)p->len + 8) << WTH_FX));
				st = Wth_Range(k->smokeLo, k->smokeHi);
			}
			p->st = (unsigned char)st;
		}
		p->x %= wx;
		if (p->x < 0) p->x += wx;
		p->y %= band;
		if (p->y < 0) p->y += band;
	}
}


static void Wth_SmokeStep(int d, int sdx, int sdy)
{
	int i;

	if (d <= 0 && !sdx && !sdy) return;
	for (i = 0; i < WTH_SMOKE_MAX; i++)
	{
		WthSmoke* s = &g_Smoke[i];

		if (!s->life) continue;
		if (int(s->age)+d>=s->life) {s->life=0;continue;}
		s->age = (unsigned char)(s->age + d);
		if (s->age >= s->life) { s->life = 0; continue; }
		s->x += s->vx * d - (sdx * 16);
		s->y += s->vy * d - (sdy * 16);
	}
}


static void Wth_LandStep(int d, int sdx, int sdy, int h)
{
	int i, gy;

	if (d <= 0 && !sdx && !sdy) return;
	gy = h << WTH_FX;
	for (i = 0; i < WTH_DROP_MAX; i++)
	{
		WthDrop* p = &g_Drop[i];

		if (!p->life) continue;
		if (int(p->age)+d>=p->life) {p->life=0;continue;}
		p->age = (unsigned char)(p->age + d);
		if (p->age >= p->life || p->y >= gy + (6 << WTH_FX))
		{
			p->life = 0;
			continue;
		}
		p->vy += p->grav * d;
		if (p->drag)
		{

			int f = 256 - p->drag * d;

			if (f < 0) f = 0;
			p->vx = p->vx * f / 256;
			p->vy = p->vy * f / 256;
		}
		p->px = p->x;
		p->py = p->y;
		p->x += p->vx * d - (sdx * 16);
		p->y += p->vy * d - (sdy * 16);
	}
	for (i = 0; i < WTH_RIP_MAX; i++)
	{
		WthRip* p = &g_Rip[i];

		if (!p->life) continue;
		if (int(p->age)+d>=p->life) {p->life=0;continue;}
		p->age = (unsigned char)(p->age + d);
		if (p->age >= p->life) { p->life = 0; continue; }
		p->x -= sdx * 16;
		p->y -= sdy * 16;
	}
}

#define CLD_TEX        256
#define CLD_MASK       (CLD_TEX - 1)

#define CLD_YMAX       (CLD_TEX / 8)
#define CLD_TILE_MUL   6
#define CLD_FOG_DET    40

static unsigned char g_CldTex[CLD_TEX * CLD_TEX];
static unsigned char g_CldBase[CLD_TEX * CLD_TEX];
static unsigned char g_CldDet[CLD_TEX * CLD_TEX];
static unsigned char g_CldPerm[512];

static int g_CldBaked = -1;


static void Wth_PermInit(unsigned seed)
{
	unsigned s = seed;
	int i;

	for (i = 0; i < 256; i++) g_CldPerm[i] = (unsigned char)i;
	for (i = 255; i > 0; i--)
	{
		unsigned char t;
		int j;

		s = s * 1103515245u + 12345u;
		j = (int)((s >> 8) % (unsigned)(i + 1));
		t = g_CldPerm[i];
		g_CldPerm[i] = g_CldPerm[j];
		g_CldPerm[j] = t;
	}
	for (i = 0; i < 256; i++) g_CldPerm[i + 256] = g_CldPerm[i];
}


static float Wth_Grad(int h, float x, float y)
{
	switch (h & 7)
	{
	case 0:  return  x + y;
	case 1:  return  x - y;
	case 2:  return -x + y;
	case 3:  return -x - y;
	case 4:  return  x;
	case 5:  return -x;
	case 6:  return  y;
	default: return -y;
	}
}


static float Wth_Fade(float t)
{
	return t * t * t * (t * (t * 6.0f - 15.0f) + 10.0f);
}


static unsigned Wth_Perm2(unsigned x, unsigned y, unsigned seed)
{
	return g_CldPerm[(g_CldPerm[(x + (seed & 255u)) & 255u] + y) & 255u];
}


static float Wth_Perlin(float x, float y, int perX, int perY, unsigned seed)
{
	int ix = (int)x, iy = (int)y;
	float fx = x - (float)ix, fy = y - (float)iy;
	unsigned x0 = (unsigned)(ix % perX), y0 = (unsigned)(iy % perY);
	unsigned x1 = (x0 + 1u) % (unsigned)perX, y1 = (y0 + 1u) % (unsigned)perY;
	float u = Wth_Fade(fx), v = Wth_Fade(fy);
	unsigned h00 = Wth_Perm2(x0, y0, seed), h10 = Wth_Perm2(x1, y0, seed);
	unsigned h01 = Wth_Perm2(x0, y1, seed), h11 = Wth_Perm2(x1, y1, seed);
	float g00 = Wth_Grad((int)h00, fx, fy);
	float g10 = Wth_Grad((int)h10, fx - 1.0f, fy);
	float g01 = Wth_Grad((int)h01, fx, fy - 1.0f);
	float g11 = Wth_Grad((int)h11, fx - 1.0f, fy - 1.0f);
	float a = g00 + (g10 - g00) * u;
	float b = g01 + (g11 - g01) * u;

	return a + (b - a) * v;
}


static int Wth_ISqrt(unsigned n)
{
	unsigned r = 0, bit = 16384u;

	while (bit > n) bit >>= 2;
	while (bit)
	{
		if (n >= r + bit) { n -= r + bit; r = (r >> 1) + bit; }
		else r >>= 1;
		bit >>= 2;
	}
	return (int)r;
}


static int Wth_PeryOf(int per, int sq)
{
	int perY;

	if (sq < 10) sq = 10; else if (sq > 100) sq = 100;
	perY = (per * 100 + sq / 2) / sq;
	return (perY < 1) ? 1 : perY;
}


static int Wth_CldFbm(float u, float v, int per0, int octs, int sq, unsigned seed,
                      float warp, int ampPct, int clumpPct)
{
	float tot = 0.0f, amp = 1.0f, norm = 0.0f;
	int perX = per0, perY = Wth_PeryOf(per0, sq), o, iv;

	if (warp > 0.0f)
	{

		float wy = warp * (float)((sq < 10) ? 10 : ((sq > 100) ? 100 : sq)) * 0.01f;

		u += Wth_Perlin(u * 2.0f, v * 2.0f, 2, 2, seed + 11) * warp;
		v += Wth_Perlin(u * 2.0f + 0.37f, v * 2.0f + 0.11f, 2, 2, seed + 47) * wy;
	}
	for (o = 0; o < octs; o++)
	{
		tot += amp * Wth_Perlin(u * (float)perX, v * (float)perY, perX, perY,
		                        seed + 101 + o * 13);
		norm += amp;
		amp *= (float)ampPct * 0.01f;
		perX *= 2;
		perY *= 2;
		if (perY > CLD_YMAX) perY = CLD_YMAX;
	}
	tot /= norm;
	if (clumpPct > 0)
	{

		int cy = Wth_PeryOf(2, sq);

		if (cy > CLD_YMAX) cy = CLD_YMAX;
		tot += Wth_Perlin(u * 2.0f + 5.0f, v * 2.0f + 3.0f, 2, cy, seed + 191)
		       * (float)clumpPct * 0.01f;
	}
	iv = (int)(128.0f + 127.5f * tot + 0.5f);
	if (iv < 0) iv = 0; else if (iv > 255) iv = 255;
	return iv;
}


static int Wth_CldFill(int thr, int edge255, unsigned char* out)
{
	const int n = CLD_TEX * CLD_TEX;
	int i, hits = 0;
	float inverse[256];
	unsigned char root[256];


	for (i = 0; i < 256; i++)
	{
		float cv = (float)(i - thr) / (float)edge255;
		if (cv <= 0.0f) inverse[i] = 0.0f;
		else
		{
			if (cv > 1.0f) cv = 1.0f;
			cv = cv * cv * (3.0f - 2.0f * cv);
			inverse[i] = 1.0f / cv;
		}
		if (out) root[i] = (unsigned char)Wth_ISqrt((unsigned)(i * 255));
	}
	for (i = 0; i < n; i++)
	{
		float inv = inverse[g_CldBase[i]];
		float d;

		if (inv == 0.0f) { if (out) out[i] = 0; continue; }
		d = 1.0f - (1.0f - (float)g_CldDet[i] * (1.0f / 255.0f)) * inv;
		if (d < 0.0f) d = 0.0f; else if (d > 1.0f) d = 1.0f;
		if (d > 0.03f) hits++;
		if (out)
		{

			out[i] = root[(int)(d * 255.0f + 0.5f)];
		}
	}
	return hits;
}


static void Wth_CldBlur(int passes)
{
	int p, x, y;

	for (p = 0; p < passes; p++)
	{
		for (y = 0; y < CLD_TEX; y++)
		{
			int row = y * CLD_TEX;

			for (x = 0; x < CLD_TEX; x++)
				g_CldDet[row + x] = (unsigned char)
				    ((g_CldTex[row + ((x + CLD_MASK) & CLD_MASK)] +
				      2 * g_CldTex[row + x] +
				      g_CldTex[row + ((x + 1) & CLD_MASK)]) >> 2);
		}

		for (y = 0; y < CLD_TEX; y++)
		{
			const unsigned char* prev = g_CldDet + ((y + CLD_MASK) & CLD_MASK) * CLD_TEX;
			const unsigned char* cur = g_CldDet + y * CLD_TEX;
			const unsigned char* next = g_CldDet + ((y + 1) & CLD_MASK) * CLD_TEX;
			unsigned char* dst = g_CldTex + y * CLD_TEX;

			for (x = 0; x < CLD_TEX; x++)
				dst[x] = (unsigned char)((prev[x] + 2 * cur[x] + next[x]) >> 2);
		}
	}
}


static void Wth_CldFogFill(int floor255)
{
	const int n = CLD_TEX * CLD_TEX;
	const int cutLo = n / 50;
	const int cutHi = n - cutLo;
	int hist[256];
	int i, lo = 0, hi = 255, cum;
	unsigned char remap[256];

	for (i = 0; i < 256; i++) hist[i] = 0;
	for (i = 0; i < n; i++) hist[g_CldBase[i]]++;
	for (cum = 0, i = 0; i < 256; i++)
	{
		cum += hist[i];
		if (cum > cutLo) { lo = i; break; }
	}
	for (cum = 0, i = 0; i < 256; i++)
	{
		cum += hist[i];
		if (cum >= cutHi) { hi = i; break; }
	}
	if (hi <= lo) hi = lo + 1;

	for (i = 0; i < 256; i++)
	{
		float t = (float)(i - lo) / (float)(hi - lo);

		if (t < 0.0f) t = 0.0f; else if (t > 1.0f) t = 1.0f;
		t = t * t * (3.0f - 2.0f * t);
		t = t * t;
		remap[i] = (unsigned char)((float)floor255 +
		                          (float)(255 - floor255) * t + 0.5f);
	}
	for (i = 0; i < n; i++) g_CldTex[i] = remap[g_CldBase[i]];
}


static void Wth_CloudBake(void)
{
	const WthCldStyle* st;
	const int n = CLD_TEX * CLD_TEX;
	const float inv = 1.0f / (float)CLD_TEX;

	int tx, ty, lo, hi, thr = 0, hits = 0, target, edge255, fog, key;
	int bOct, bAmp;

	fog = (g_CloudMode == WEATHER_CLOUD_FOG);
	key = g_Cfg.cloudStyle * 2 + fog;
	if (g_CldBaked == key) return;
	g_CldBaked = key;
	st = &kCldStyle[g_Cfg.cloudStyle];
	edge255 = st->edge * 255 / 100;
	if (edge255 < 4) edge255 = 4;

	bOct = (fog && st->bOct > 2) ? 2 : st->bOct;
	bAmp = (fog && st->bAmp > 34) ? 34 : st->bAmp;
	Wth_PermInit(st->perm);

	for (ty = 0; ty < CLD_TEX; ty++)
	{
		unsigned char* rb = g_CldBase + ty * CLD_TEX;
		unsigned char* rd = g_CldDet + ty * CLD_TEX;

		for (tx = 0; tx < CLD_TEX; tx++)
		{

			float u = (float)tx * inv + 8.0f;
			float v = (float)ty * inv + 8.0f;

			rb[tx] = (unsigned char)Wth_CldFbm(u, v, st->bPer, bOct, st->squash,
			                                   st->perm,
			                                   (float)st->warp * 0.001f, bAmp, st->clump);
			rd[tx] = (unsigned char)Wth_CldFbm(u, v, st->dPer, st->dOct, st->squash,
			                                   st->perm ^ 0xA5A5u, 0.0f, st->dAmp, 0);
		}
	}

	if (fog)
	{

		int i;

		for (i = 0; i < n; i++)
		{
			int b = (int)g_CldBase[i] + (((int)g_CldDet[i] - 128) * CLD_FOG_DET) / 100;

			if (b < 0) b = 0; else if (b > 255) b = 255;
			g_CldBase[i] = (unsigned char)b;
		}
		Wth_CldFogFill(g_Cfg.cloudFogFloor * 255 / 100);
		Wth_CldBlur(st->blur + 1);
	}
	else
	{

		target = n * st->cover / 100;
		lo = 0;
		hi = 255;
		while (hi - lo > 1)
		{
			thr = (lo + hi) >> 1;
			if (Wth_CldFill(thr, edge255, nullptr) < target) hi = thr;
			else lo = thr;
		}
		thr = lo;
		hits = Wth_CldFill(thr, edge255, g_CldTex);
		Wth_CldBlur(st->blur);
	}

}

// RGB555/RGB565 use the active surface channel shifts rather than a fixed pixel layout.
struct Pixels {
    unsigned char* data{};int stride{},w{},h{};
    void Dot(int x,int y,const int* rgb,int alpha,bool add=false) const {
        if(unsigned(x)>=unsigned(w)||unsigned(y)>=unsigned(h)||alpha<=0)return;
        auto& pixel=*reinterpret_cast<uint16_t*>(data+y*stride+x*2);
        const int shifts[]={DSurface::RedRight,DSurface::GreenRight,DSurface::BlueRight};
        const int drops[]={DSurface::RedLeft,DSurface::GreenLeft,DSurface::BlueLeft};
        unsigned result=0;
        for(int k=0;k<3;++k){const int mask=255>>drops[k],old=(pixel>>shifts[k])&mask,fg=rgb[k]>>drops[k];
            const int value=add ? (std::min)(mask,old+fg*alpha/255):(old*(255-alpha)+fg*alpha+127)/255;
            result|=unsigned(value)<<shifts[k];}pixel=uint16_t(result);
    }
    void Line(int x,int y,int tx,int ty,const int* rgb,int a,bool add=false) const {
        const int dx=abs(tx-x),dy=-abs(ty-y),sx=x<tx?1:-1,sy=y<ty?1:-1;int error=dx+dy;
        for(int budget=0;budget<512;++budget){Dot(x,y,rgb,a,add);if(x==tx&&y==ty)break;
            const int twice=2*error;if(twice>=dy){error+=dy;x+=sx;}if(twice<=dx){error+=dx;y+=sy;}}
    }
};
static std::vector<unsigned char> cloudAlpha;
static int cloudPeriod{},cloudKey=-1,cloudOpacity=-1,cloudFloor=-1;
static void CloudEnsure() {
    const int period=Wth_ClampI(g_Cfg.cloudScale*6,256,4096);
    const int key=g_Cfg.cloudStyle*2+(g_CloudMode==2);
    if(period==cloudPeriod&&key==cloudKey&&cloudOpacity==g_Cfg.cloudOpacity&&cloudFloor==g_Cfg.cloudFogFloor)return;
    if(cloudFloor!=g_Cfg.cloudFogFloor)g_CldBaked=-1;
    Wth_CloudBake();cloudPeriod=period;cloudKey=key;cloudOpacity=g_Cfg.cloudOpacity;cloudFloor=g_Cfg.cloudFogFloor;
    cloudAlpha.resize(size_t(period)*period);
    // Bilinear expansion occurs only when display configuration changes (maximum 16 MiB).
    for(int y=0;y<period;++y){const int yy=y*256*256/period,iy=yy>>8,fy=yy&255;
        for(int x=0;x<period;++x){const int xx=x*256*256/period,ix=xx>>8,fx=xx&255;
            const int a=g_CldTex[iy*256+ix]*(256-fx)+g_CldTex[iy*256+((ix+1)&255)]*fx;
            const int b=g_CldTex[((iy+1)&255)*256+ix]*(256-fx)+g_CldTex[((iy+1)&255)*256+((ix+1)&255)]*fx;
            cloudAlpha[size_t(y)*period+x]=uint8_t(((int64_t(a)*(256-fy)+int64_t(b)*fy)>>16)*cloudOpacity/255);}}
}
static void DrawCloud(const Pixels& pixels,int tick,int cameraX,int cameraY) {
    if(!g_CloudMode||!g_Cfg.cloudOpacity)return;
    CloudEnsure();int fog[3]{};const int shadow[]={0,0,0};
    const int tint[]={Scen->NormalLighting.RedTint,Scen->NormalLighting.GreenTint,Scen->NormalLighting.BlueTint};
    for(int channel=0;channel<3;++channel){const int m=Wth_ClampI(Scen->CurrentAmbientLight+tint[channel]*Scen->NormalLighting.LevelLight/1000,0,100);
        fog[channel]=(255*(100-g_Cfg.lightMix)+255*m/100*g_Cfg.lightMix)/100;}
    const auto wrap=[](int64_t n,int period){n%=period;return int(n<0?n+period:n);};
    const int ox=wrap(int64_t(cameraX)+int64_t(tick)*g_Cfg.cloudSpeedX/60,cloudPeriod);
    const int oy=wrap(int64_t(cameraY)+int64_t(tick)*g_Cfg.cloudSpeedY/60,cloudPeriod);
    // Every covered destination pixel must be blended; cached alpha avoids per-pixel noise work.
    for(int y=0;y<pixels.h;++y){int sx=ox;const auto* row=cloudAlpha.data()+size_t((oy+y)%cloudPeriod)*cloudPeriod;
        for(int x=0;x<pixels.w;++x){pixels.Dot(x,y,g_CloudMode==2?fog:shadow,row[sx]);if(++sx==cloudPeriod)sx=0;}}
}
struct ImageLayer {const ShapeSet* shape{};ConvertClass* palette{};int first{},count{},step{1};};
static ImageLayer images[2]{};
static void Prepare(const YR_SceneRulesDataV1*) noexcept try {
    images[0]={};images[1]={};
    const char* names[]={"RAIN","SNOW"};
    // Resolve and demand-load these two explicitly named assets once per rule binding.
    for(int i=0;i<2;++i){const int id=int(AnimTypeClass::From_Name(names[i]));
        if(unsigned(id)>=unsigned(AnimTypes.Count())||!AnimTypes[id])continue;
        const auto* type=AnimTypes[id];const auto* shape=static_cast<const ShapeSet*>(type->Get_Image_Data());
        if(!shape||shape->Get_Width()<=0||shape->Get_Height()<=0||shape->Get_Count()<=0)continue;
        auto& image=images[i];image.shape=shape;image.palette=AresUI::Palette(type->CustomPalette,AnimDrawer);
        image.first=Wth_ClampI(type->LoopStart,0,shape->Get_Count()-1);
        const int last=type->LoopEnd>=image.first?Wth_ClampI(type->LoopEnd,image.first,shape->Get_Count()-1):shape->Get_Count()-1;
        image.count=last-image.first+1;image.step=(std::max)(1,type->Rate);
    }
} catch(...) {images[0]={};images[1]={};}
static void DrawImages(int tick,int cameraX,int cameraY,int w,int h) {
    if(g_Mode==WEATHER_DRAW_PARTICLE)return;
    for(int i=0;i<2;++i){const auto& image=images[i];if(!g_On[i]||!image.shape||!image.palette)continue;
        const int iw=image.shape->Get_Width(),ih=image.shape->Get_Height();
        const int ox=(cameraX%iw+iw)%iw,oy=(cameraY%ih+ih)%ih;
        const int frame=image.first+int(int64_t(tick)*g_Cfg.imageSpeed/(int64_t(image.step)*100)%image.count);
        // Tile only the visible rectangle; image dimensions are validated during binding.
        for(int y=-oy;y<h;y+=ih)for(int x=-ox;x<w;x+=iw)
            Draw_Shape(*LogicalSurface,*image.palette,image.shape,frame,Point2D(TacticalRect.X+x,TacticalRect.Y+y),TacticalRect,SHAPE_WIN_REL);
    }
}
static int previous=-1,previousX{},previousY{};
static YR_WeatherDetailV1 saved{};static unsigned savedMask=~0u;
static void Reset() noexcept {previous=-1;g_PxOk=0;savedMask=~0u;images[0]={};images[1]={};cloudAlpha.clear();cloudPeriod=0;cloudKey=-1;}
static void Draw(const YR_SceneRulesDataV1& scene,int tick,int w,int h,bool rain,bool snow,bool fire) {
    if(!(scene.present&YR_SCENE_WEATHER_DETAIL)||w<=0||h<=0)return;
    const auto& detail=scene.weather;const unsigned mask=(rain?1u:0)|(snow?2u:0)|(fire?4u:0);
    if(!mask && !scene.cloud_mode)return;
    if(savedMask!=mask||memcmp(&saved,&detail,sizeof saved)||tick<previous){
        saved=detail;savedMask=mask;g_Cfg=detail.cfg;memcpy(g_Kind,detail.kind,sizeof g_Kind);
        g_Cfg.cloudStyle=0;for(int i=0;i<8;++i)if(detail.cloud_styles&(1u<<i)){g_Cfg.cloudStyle=i;break;}
        g_PxOk=0;previous=-1;
    }
    // Image assets are optional; particles are the safe local fallback when no SHP is available.
    g_Mode=detail.draw_mode;g_Kind[0].alwaysParticle=!images[0].shape;g_Kind[1].alwaysParticle=!images[1].shape;g_On[0]=rain;g_On[1]=snow;g_On[2]=fire;g_CloudMode=scene.cloud_mode;
    memcpy(g_Kind,detail.kind,sizeof g_Kind);
    g_Kind[0].alwaysParticle=!images[0].shape;g_Kind[1].alwaysParticle=!images[1].shape;
    const int tint[]={Scen->NormalLighting.RedTint,Scen->NormalLighting.GreenTint,Scen->NormalLighting.BlueTint};
    for(int kind=0;kind<3;++kind)if(g_Kind[kind].lit)for(int channel=0;channel<3;++channel){
        const int multiplier=Wth_ClampI(Scen->CurrentAmbientLight+tint[channel]*Scen->NormalLighting.LevelLight/1000,0,200);
        const int original=g_Kind[kind].colA[channel];
        g_Kind[kind].colA[channel]=g_Kind[kind].colB[channel]=Wth_ClampI((original*(100-g_Cfg.lightMix)+original*multiplier/100*g_Cfg.lightMix)/100,0,255);
    }
    const int cameraX=TacticalMap->TacPixelX,cameraY=TacticalMap->TacPixelY;
    const int d=previous<0?0:Wth_ClampI(tick-previous,0,8);
    const int dx=previous<0?0:cameraX-previousX,dy=previous<0?0:cameraY-previousY;
    g_Tick=tick;Wth_PxInit(w,h);Wth_PxStep(d,w,h,dx,dy,mask);Wth_SmokeStep(d,dx,dy);Wth_LandStep(d,dx,dy,h);
    for(int i=0;i<3;++i)if(g_On[i])Wth_LandTick(i,d,w,h);
    previous=tick;previousX=cameraX;previousY=cameraY;
    DrawImages(tick,cameraX,cameraY,w,h);
    if(LogicalSurface->Bytes_Per_Pixel()!=2)return;
    auto* data=static_cast<unsigned char*>(LogicalSurface->Lock(Point2D(TacticalRect.X,TacticalRect.Y)));
    if(!data)return;
    const Pixels pixels{data,LogicalSurface->Stride(),w,h};DrawCloud(pixels,tick,cameraX,cameraY);
    for(int i=0;i<WTH_SMOKE_MAX;++i){const auto& p=g_Smoke[i];if(!p.life)continue;
        const int radius=Wth_ClampI((p.r0+p.age*p.grow)/16,1,g_Cfg.smokeR),alpha=p.a0*(p.life-p.age)/p.life;
        for(int y=-radius;y<=radius;++y)for(int x=-g_SmHalf[radius][abs(y)];x<=g_SmHalf[radius][abs(y)];++x)
            {int rgb[3];for(int c=0;c<3;++c)rgb[c]=g_Cfg.smokeLight[c]+(g_Cfg.smokeDark[c]-g_Cfg.smokeLight[c])*p.age/p.life;
                pixels.Dot(p.x/16+x,p.y/16+y,rgb,alpha);}}
    for(int i=0;i<g_PxN;++i){const auto& p=g_Px[i];const auto& kind=g_Kind[p.kind];const int x=p.x/16,y=p.y/16;
        if(p.kind==1){const int r=p.wide+p.sz;pixels.Line(x-r,y,x+r,y,kind.colA,p.a0);pixels.Line(x,y-r,x,y+r,kind.colA,p.a0);
            if(p.shape&1){pixels.Line(x-r,y-r,x+r,y+r,kind.colA,p.a0);pixels.Line(x-r,y+r,x+r,y-r,kind.colA,p.a0);}}
        else {for(int tail=0;tail<=p.len;++tail){int rgb[3];for(int c=0;c<3;++c)rgb[c]=p.len?kind.colA[c]+(kind.colB[c]-kind.colA[c])*tail/p.len:kind.colA[c];
            if(p.kind==2 && p.len)for(int c=0;c<3;++c){const int mix=kind.tailSmoke*tail/p.len;rgb[c]=(rgb[c]*(255-mix)+g_Cfg.smokeDark[c]*mix)/255;}
            const int alpha=p.a0*(100-(100-kind.fade)*tail/(p.len+1))/100;
            for(int wide=0;wide<p.wide;++wide)pixels.Dot(x-tail*p.sx/256+wide,y-tail,rgb,alpha,p.kind==2);}
            if(p.kind==2){pixels.Dot(x,y,kind.colC,p.a0,true);if(kind.plume)pixels.Line(x-p.len*p.sx/256,y-p.len,x-p.len*p.sx/256,y-p.len-kind.plume,g_Cfg.smokeDark,p.a0/3);}}
    }
    for(int i=0;i<WTH_DROP_MAX;++i){const auto& p=g_Drop[i];if(!p.life)continue;
        pixels.Line(p.px/16,p.py/16,p.x/16,p.y/16,g_Kind[p.kind].colA,p.a0*(p.life-p.age)/p.life,p.kind==2);}
    for(int i=0;i<WTH_RIP_MAX;++i){const auto& p=g_Rip[i];if(!p.life)continue;
        const int r=(p.r0+(p.rmax-p.r0)*p.age/p.life)/16,a=p.a0*(p.life-p.age)/p.life;
        for(int x=-r;x<=r;++x){const int y=g_SmHalf[r][abs(x)]/2;pixels.Dot(p.x/16+x,p.y/16+y,g_Kind[p.kind].colA,a);pixels.Dot(p.x/16+x,p.y/16-y,g_Kind[p.kind].colA,a);}}
    LogicalSurface->Unlock();
}
}
