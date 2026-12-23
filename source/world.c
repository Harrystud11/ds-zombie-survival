/* world.c - helpers, map data, background painter, collision, sound, pickups. */
#include "game.h"
#include <string.h>

u16 bgWorld[WORLD_W * WORLD_H];

/* ------------------------------------------------------------- utilities --- */
int clamp(int v, int lo, int hi) { return v < lo ? lo : (v > hi ? hi : v); }
int iabs(int v) { return v < 0 ? -v : v; }

int isqrt(int v)
{
	int r = 0, b = 1 << 30;
	while (b > v) b >>= 2;
	while (b) {
		if (v >= r + b) { v -= r + b; r = (r >> 1) + b; }
		else r >>= 1;
		b >>= 2;
	}
	return r;
}

int rnd(int n)
{
	entSeed = entSeed * 1103515245 + 12345;
	return n > 0 ? (int)((unsigned)(entSeed >> 8) % (unsigned)n) : 0;
}

static const short sin64[65] = {
	0, 6, 13, 19, 25, 31, 38, 44, 50, 56, 62, 68, 74, 80, 86, 92, 98, 104, 109, 115,
	121, 126, 132, 137, 142, 147, 152, 157, 162, 167, 172, 177, 181, 185, 190, 194,
	198, 202, 206, 209, 213, 216, 220, 223, 226, 229, 231, 234, 237, 239, 241, 243,
	245, 247, 248, 250, 251, 252, 253, 254, 255, 255, 256, 256, 256
};

int sin_q(int i)
{
	i &= 255;
	if (i <= 64) return sin64[i];
	if (i <= 128) return sin64[128 - i];
	if (i <= 192) return -sin64[i - 128];
	return -sin64[256 - i];
}

int cos_q(int i) { return sin_q(i + 64); }

void norm256(int *x, int *y)
{
	int ax = *x, ay = *y, d;
	if (ax == 0 && ay == 0) { *x = 256; *y = 0; return; }
	if (ax < 0) ax = -ax;
	if (ay < 0) ay = -ay;
	d = isqrt(ax * ax + ay * ay);
	if (d == 0) d = 1;
	*x = (*x) * 256 / d;
	*y = (*y) * 256 / d;
}

void rot_q(int x, int y, int ang, int *ox, int *oy)
{
	*ox = (x * cos_q(ang) - y * sin_q(ang)) >> 8;
	*oy = (x * sin_q(ang) + y * cos_q(ang)) >> 8;
}

/* Rotate a unit vector (256 scale) by an arbitrary angle in 0..255 steps. */
void rot_vec(int x, int y, int ang, int *ox, int *oy)
{
	int px = -y, py = x;
	*ox = (x * cos_q(ang) + px * sin_q(ang)) >> 8;
	*oy = (y * cos_q(ang) + py * sin_q(ang)) >> 8;
}

char *put_str2(char **d, const char *t)
{
	while (*t) *(*d)++ = *t++;
	return *d;
}

void put_num2(char **d, int v, int digits)
{
	char t[12];
	int n = 0, i;
	if (v < 0) { *(*d)++ = '-'; v = -v; }
	do { t[n++] = (char)('0' + v % 10); v /= 10; } while (v > 0 && n < 10);
	while (n < digits) t[n++] = '0';
	for (i = n - 1; i >= 0; i--) *(*d)++ = t[i];
}

void fmt_time(char *dst, int frames)
{
	char *d = dst;
	int s = frames / 60;
	put_num2(&d, s / 60, 2);
	*d++ = ':';
	put_num2(&d, s % 60, 2);
	*d = 0;
}

void set_banner(const char *line, const char *sub, int frames)
{
	int i;
	for (i = 0; line[i] && i < 39; i++) bannerLine[i] = line[i];
	bannerLine[i] = 0;
	for (i = 0; sub && sub[i] && i < 39; i++) bannerSub[i] = sub[i];
	bannerSub[i] = 0;
	bannerTimer = frames;
	bannerTimer2 = frames;
}

int dist2_fp(int ax, int ay, int bx, int by)
{
	int dx = ax - bx, dy = ay - by;
	return dx * dx + dy * dy;
}

int dist_fp(int ax, int ay, int bx, int by)
{
	return isqrt(dist2_fp(ax, ay, bx, by));
}

/* --------------------------------------------------------------- sound ----- */
void play_sfx(const s8 *data, int len, int vol)
{
	soundPlaySample(data, SoundFormat_8Bit, len, 11025, vol, 64, false, 0);
}

void sfx_lim(const s8 *d, int len, int vol, int *cd, int wait)
{
	if (*cd <= 0) { play_sfx(d, len, vol); *cd = wait; }
}

/* Music runs on channel 0 as a looping sample. Effects use free channels. */
#define MUS_CH  0
#define MUS_VOL 70

static int musicTrack = -1;

void music_stop(void)
{
	soundStop(1u << MUS_CH);
	musicTrack = -1;
}

void music_play(int track)
{
	static const s8 *const data[3] = { mus_title, mus_survive, mus_horde };
	static const unsigned lens[3] = { sizeof(mus_title), sizeof(mus_survive), sizeof(mus_horde) };
	if (track == musicTrack) return;
	music_stop();
	if (track < 0) return;
	soundPreparePcm(MUS_CH | SOUND_START, MUS_VOL << 4, 64, soundTimerFromHz(11025),
	                SoundMode_Repeat, SoundFmt_Pcm8, data[track], 0, (unsigned)lens[track] >> 2);
	musicTrack = track;
}

void music_mute(int mute)
{
	if (musicTrack < 0) return;
	soundChSetVolume(MUS_CH, (unsigned)((mute ? 0 : MUS_VOL) << 4));
}

/* ----------------------------------------------------------- characters --- */
const char *const char_name[N_SURV] = { "MARA", "DEX", "IVY", "TATE" };
const char *const char_role[N_SURV] = { "MEDIC", "MECHANIC", "BIKER", "EX-COP" };
const char *const char_perk1[N_SURV] = { "HEAL +20", "FIRE +15%", "MOVE +15%", "HP 125" };
const char *const char_perk2[N_SURV] = { "MEDKIT x2", "FAST LOAD", "SPRINTER", "TOUGH" };
const u16 char_body[N_SURV] = { RGB(198, 58, 52), RGB(52, 108, 200), RGB(40, 156, 140), RGB(220, 156, 48) };
const u16 char_trim[N_SURV] = { RGB(120, 30, 30), RGB(28, 58, 120), RGB(20, 90, 84), RGB(130, 86, 22) };
const u16 char_hair[N_SURV] = { RGB(58, 36, 24), RGB(30, 30, 36), RGB(150, 44, 120), RGB(64, 46, 30) };

int char_speed(int ch) { return ch == 2 ? 69 : 60; }        /* 3x speed; IVY moves 15% faster */
int char_maxhp(int ch) { return ch == 3 ? 125 : 100; }      /* TATE has more health */
int char_heal(int ch) { return ch == 0 ? 75 : 55; }         /* MARA heals more */
int char_rate(int ch, int rate) { return ch == 1 ? (rate * 85) / 100 : rate; } /* DEX fires faster */

const WeaponDef wdef[W_COUNT] = {
	/* name     mag  dmg pel spr rate reload speed knk melee range */
	{ "PISTOL",  12, 20, 1,  3, 10, 42, 9, 3, 0, 260 },
	{ "SHOTGUN",  6, 14, 6, 26, 30, 70, 8, 7, 0, 120 },
	{ "SMG",     30, 11, 1,  7,  4, 55, 9, 2, 0, 250 },
	{ "RIFLE",   24, 19, 1,  4,  6, 80, 11, 4, 0, 300 },
	{ "AXE",      0, 65, 0,  0, 22,  0, 0, 8, 1, 36 },
};

/* ------------------------------------------------------------- map data --- */
static const Obst obst_street[] = {
	{ 64, 92, 60, 30, O_CAR }, { 312, 214, 60, 30, O_CAR }, { 150, 64, 56, 28, O_CAR },
	{ 104, 246, 56, 28, O_CAR }, { 330, 76, 56, 28, O_CAR }, { 190, 112, 44, 12, O_BARRIER },
	{ 252, 216, 44, 12, O_BARRIER }, { 40, 160, 12, 44, O_BARRIER }, { 396, 160, 12, 44, O_BARRIER },
	{ 210, 36, 30, 30, O_CRATE }, { 228, 286, 30, 30, O_CRATE }, { 0, 0, 0, 0, 0 }
};
static const Obst obst_farm[] = {
	{ 40, 36, 100, 68, O_BARN }, { 176, 56, 110, 10, O_FENCE }, { 300, 96, 10, 84, O_FENCE },
	{ 120, 200, 104, 10, O_FENCE }, { 60, 128, 36, 28, O_HAY }, { 352, 250, 36, 28, O_HAY },
	{ 204, 284, 36, 28, O_HAY }, { 366, 44, 36, 28, O_HAY }, { 110, 146, 60, 22, O_TROUGH },
	{ 292, 264, 72, 34, O_TRUCK }, { 160, 250, 28, 28, O_CRATE }, { 56, 262, 28, 28, O_CRATE },
	{ 0, 0, 0, 0, 0 }
};
static const Obst obst_mall[] = {
	{ 86, 84, 62, 36, O_KIOSK }, { 300, 168, 62, 36, O_KIOSK }, { 150, 254, 58, 32, O_KIOSK },
	{ 44, 148, 42, 42, O_PLANTER }, { 370, 148, 42, 42, O_PLANTER }, { 44, 250, 42, 32, O_PLANTER },
	{ 374, 44, 42, 32, O_PLANTER }, { 190, 112, 68, 48, O_FOUNTAIN }, { 118, 66, 46, 12, O_BENCH },
	{ 292, 272, 46, 12, O_BENCH }, { 280, 64, 46, 12, O_BENCH }, { 36, 36, 28, 28, O_CRATE },
	{ 394, 288, 28, 28, O_CRATE }, { 0, 0, 0, 0, 0 }
};

const char *const map_name[3] = { "CROSSROADS", "HOLLOW FARM", "MERIDIAN MALL" };
const char *const map_desc[3] = { "WRECKED CITY STREET", "QUIET FARM, LOUD DEAD", "CLOSED MALL, OPEN SEASON" };
const MapDef maps[3] = {
	{ RGB(48, 50, 58), RGB(104, 104, 112), obst_street, 224, 176 },
	{ RGB(38, 64, 42), RGB(106, 86, 58),   obst_farm,   250, 172 },
	{ RGB(196, 186, 168), RGB(150, 140, 126), obst_mall, 224, 204 },
};

/* --------------------------------------------------- background painting --- */
static void bg_px(int x, int y, u16 c)
{
	if ((unsigned)x < WORLD_W && (unsigned)y < WORLD_H) bgWorld[y * WORLD_W + x] = c;
}

static void bg_rect(int x, int y, int w, int h, u16 c)
{
	int x0 = clamp(x, 0, WORLD_W), x1 = clamp(x + w, 0, WORLD_W);
	int y0 = clamp(y, 0, WORLD_H), y1 = clamp(y + h, 0, WORLD_H);
	int py, px;
	for (py = y0; py < y1; py++) {
		u16 *row = bgWorld + py * WORLD_W;
		for (px = x0; px < x1; px++) row[px] = c;
	}
}

static void bg_hline(int x, int y, int w, u16 c) { bg_rect(x, y, w, 1, c); }

void bg_ellipse(int cx, int cy, int rx, int ry, u16 c)
{
	int y, x;
	s32 rx2 = (s32)rx * rx, ry2 = (s32)ry * ry, lim = rx2 * ry2;
	if (rx <= 0 || ry <= 0) return;
	for (y = -ry; y <= ry; y++)
		for (x = -rx; x <= rx; x++)
			if ((s32)x * x * ry2 + (s32)y * y * rx2 <= lim) bg_px(cx + x, cy + y, c);
}

static void bg_frame(int x, int y, int w, int h, u16 c)
{
	bg_hline(x, y, w, c);
	bg_hline(x, y + h - 1, w, c);
	bg_rect(x, y, 1, h, c);
	bg_rect(x + w - 1, y, 1, h, c);
}

static void paint_obstacle(const Obst *o)
{
	int x = o->x, y = o->y, w = o->w, h = o->h, i;
	u16 shadow = RGB(14, 14, 20);
	/* drop shadow */
	bg_rect(x + 3, y + h, w, 4, shadow);
	switch (o->kind) {
	case O_CAR: {
		static const u16 cols[5] = { RGB(150, 36, 36), RGB(40, 80, 150), RGB(130, 130, 138), RGB(206, 160, 44), RGB(40, 120, 88) };
		u16 body = cols[((x * 7 + y * 3) >> 4) % 5];
		u16 dark = RGB(24, 24, 32);
		bg_rect(x, y, w, h, dark);
		bg_rect(x + 2, y + 2, w - 4, h - 4, body);
		bg_rect(x + 4, y + 6, 12, h - 12, RGB(30, 40, 58));       /* rear window */
		bg_rect(x + w - 20, y + 6, 12, h - 12, RGB(30, 40, 58));  /* front window */
		bg_rect(x + w / 2 - 6, y + 5, 12, h - 10, body);          /* roof */
		bg_rect(x + w - 5, y + 5, 3, 5, RGB(250, 240, 150));      /* headlights */
		bg_rect(x + w - 5, y + h - 10, 3, 5, RGB(250, 240, 150));
		bg_rect(x + 2, y + 3, 3, 4, RGB(190, 40, 40));
		bg_rect(x + 2, y + h - 7, 3, 4, RGB(190, 40, 40));
		break; }
	case O_BARRIER:
		bg_rect(x, y, w, h, RGB(150, 150, 156));
		bg_frame(x, y, w, h, RGB(70, 70, 80));
		for (i = 4; i < w - 4; i += 12) {
			bg_rect(x + i, y + 2, 6, h - 4, RGB(226, 120, 30));
		}
		break;
	case O_CRATE:
		bg_rect(x, y, w, h, RGB(128, 88, 48));
		bg_frame(x, y, w, h, RGB(74, 48, 24));
		bg_rect(x + 3, y + h / 2 - 1, w - 6, 2, RGB(86, 56, 28));
		bg_rect(x + w / 2 - 1, y + 3, 2, h - 6, RGB(86, 56, 28));
		bg_frame(x + 2, y + 2, w - 4, h - 4, RGB(158, 114, 68));
		break;
	case O_FENCE:
		bg_rect(x, y, w, h, RGB(122, 90, 54));
		if (w > h) { bg_rect(x, y + 1, w, 2, RGB(90, 64, 38)); bg_rect(x, y + h - 3, w, 2, RGB(90, 64, 38)); for (i = 0; i < w; i += 22) bg_rect(x + i, y - 2, 4, h + 4, RGB(84, 58, 34)); }
		else { bg_rect(x + 1, y, 2, h, RGB(90, 64, 38)); bg_rect(x + w - 3, y, 2, h, RGB(90, 64, 38)); for (i = 0; i < h; i += 22) bg_rect(x - 2, y + i, w + 4, 4, RGB(84, 58, 34)); }
		break;
	case O_HAY:
		bg_rect(x, y, w, h, RGB(196, 164, 64));
		bg_ellipse(x + w / 2, y + h / 2, w / 2 - 1, h / 2 - 1, RGB(214, 184, 82));
		for (i = 0; i < 3; i++) bg_rect(x + 6, y + 6 + i * 6, w - 12, 2, RGB(160, 128, 44));
		bg_frame(x, y, w, h, RGB(128, 100, 36));
		break;
	case O_BARN:
		bg_rect(x, y, w, h, RGB(142, 42, 38));
		bg_rect(x, y, w, 8, RGB(86, 34, 34));
		bg_rect(x + 6, y + 8, 4, h - 8, RGB(106, 30, 28));
		bg_rect(x + w - 10, y + 8, 4, h - 8, RGB(106, 30, 28));
		bg_rect(x + w / 2 - 18, y + h - 36, 36, 36, RGB(106, 30, 28));
		bg_frame(x + w / 2 - 18, y + h - 36, 36, 36, RGB(228, 220, 200));
		bg_rect(x + w / 2 - 1, y + h - 36, 2, 36, RGB(228, 220, 200));
		bg_rect(x + w / 2 - 14, y + 20, 12, 12, RGB(250, 224, 130));
		bg_rect(x + w / 2 + 2, y + 20, 12, 12, RGB(250, 224, 130));
		bg_frame(x, y, w, h, RGB(70, 22, 22));
		break;
	case O_TRUCK: {
		u16 cab = RGB(56, 92, 130), box = RGB(150, 146, 136);
		bg_rect(x, y, w, h, RGB(24, 24, 32));
		bg_rect(x + 2, y + 2, w - 26, h - 4, box);
		bg_rect(x + w - 24, y + 2, 22, h - 4, cab);
		bg_rect(x + w - 20, y + 6, 10, h - 12, RGB(30, 40, 58));
		bg_rect(x + 6, y + 6, w - 36, h - 12, RGB(132, 128, 120));
		bg_rect(x + w - 5, y + 5, 3, 5, RGB(250, 240, 150));
		bg_rect(x + w - 5, y + h - 10, 3, 5, RGB(250, 240, 150));
		break; }
	case O_TROUGH:
		bg_rect(x, y, w, h, RGB(120, 120, 128));
		bg_rect(x + 3, y + 3, w - 6, h - 6, RGB(54, 110, 150));
		bg_rect(x + 6, y + 5, w - 18, 3, RGB(110, 170, 210));
		bg_frame(x, y, w, h, RGB(70, 70, 80));
		break;
	case O_KIOSK:
		bg_rect(x, y, w, h, RGB(52, 96, 110));
		bg_rect(x, y, w, 9, RGB(220, 96, 80));
		for (i = 8; i < w - 6; i += 14) bg_rect(x + i, y, 7, 9, RGB(240, 232, 222));
		bg_rect(x + 4, y + 15, w - 8, h - 19, RGB(30, 44, 54));
		bg_rect(x + 6, y + 17, w - 12, 8, RGB(140, 190, 200));
		bg_frame(x, y, w, h, RGB(24, 34, 42));
		break;
	case O_PLANTER:
		bg_rect(x, y, w, h, RGB(104, 74, 46));
		bg_ellipse(x + w / 2, y + h / 2, w / 2 - 3, h / 2 - 3, RGB(44, 110, 56));
		bg_ellipse(x + w / 2 - 5, y + h / 2 - 4, w / 4, h / 4, RGB(66, 140, 70));
		bg_ellipse(x + w / 2 + 6, y + h / 2 + 3, 4, 4, RGB(224, 96, 120));
		bg_ellipse(x + w / 2 - 7, y + h / 2 + 4, 3, 3, RGB(240, 210, 90));
		bg_frame(x, y, w, h, RGB(66, 44, 26));
		break;
	case O_BENCH:
		bg_rect(x, y, w, h, RGB(150, 108, 62));
		bg_rect(x, y + h / 2 - 1, w, 2, RGB(100, 70, 40));
		bg_rect(x + 3, y, 3, h, RGB(70, 70, 78));
		bg_rect(x + w - 6, y, 3, h, RGB(70, 70, 78));
		break;
	case O_FOUNTAIN:
		bg_ellipse(x + w / 2, y + h / 2, w / 2 - 2, h / 2 - 2, RGB(150, 150, 160));
		bg_ellipse(x + w / 2, y + h / 2, w / 2 - 8, h / 2 - 8, RGB(56, 116, 164));
		bg_ellipse(x + w / 2 - 6, y + h / 2 - 6, w / 6, h / 6, RGB(110, 176, 220));
		bg_ellipse(x + w / 2, y + h / 2, 8, 6, RGB(170, 170, 180));
		bg_ellipse(x + w / 2, y + h / 2 - 3, 5, 4, RGB(210, 226, 240));
		break;
	}
}

static void paint_border(void)
{
	u16 c = RGB(16, 16, 24), c2 = RGB(60, 52, 64);
	bg_rect(0, 0, WORLD_W, 14, c);
	bg_rect(0, WORLD_H - 14, WORLD_W, 14, c);
	bg_rect(0, 0, 14, WORLD_H, c);
	bg_rect(WORLD_W - 14, 0, 14, WORLD_H, c);
	bg_hline(14, 14, WORLD_W - 28, c2);
	bg_hline(14, WORLD_H - 15, WORLD_W - 28, c2);
	bg_rect(14, 14, 1, WORLD_H - 29, c2);
	bg_rect(WORLD_W - 15, 14, 1, WORLD_H - 29, c2);
}

void bg_build(int m)
{
	const MapDef *md = &maps[m];
	const Obst *o;
	int i, x, y;
	u16 base = md->bg;

	/* base ground */
	for (y = 0; y < WORLD_H; y++) {
		u16 *row = bgWorld + y * WORLD_W;
		for (x = 0; x < WORLD_W; x++) row[x] = base;
	}

	if (m == 0) {
		/* CROSSROADS: street with sidewalks and lane markings */
		u16 walk = RGB(98, 98, 106), walk2 = RGB(84, 84, 92), curb = RGB(140, 140, 148);
		u16 line = RGB(214, 178, 58), dark = RGB(36, 38, 46), white = RGB(206, 206, 206);
		bg_rect(0, 14, WORLD_W, 34, walk);
		bg_rect(0, WORLD_H - 48, WORLD_W, 34, walk);
		bg_hline(0, 48, WORLD_W, curb);
		bg_hline(0, WORLD_H - 49, WORLD_W, curb);
		bg_rect(0, 16, WORLD_W, 3, walk2);
		bg_rect(0, WORLD_H - 19, WORLD_W, 3, walk2);
		for (x = 20; x < WORLD_W - 20; x += 56) {
			bg_rect(x, 30, 26, 3, walk2);
			bg_rect(x, WORLD_H - 34, 26, 3, walk2);
		}
		for (x = 30; x < WORLD_W - 34; x += 34) {
			if (x < 190 || x > 260) bg_rect(x, 166, 18, 5, line);
		}
		/* crosswalk */
		for (y = 52; y < WORLD_H - 52; y += 20) bg_rect(196, y, 52, 10, white);
		/* road patches and cracks */
		bg_rect(70, 130, 44, 18, dark);
		bg_rect(300, 190, 60, 20, dark);
		bg_rect(150, 290, 40, 14, dark);
		bg_hline(90, 62, 30, dark);
		bg_hline(330, 250, 36, dark);
	} else if (m == 1) {
		/* HOLLOW FARM: grass, dirt track, crop rows */
		u16 grass2 = RGB(46, 76, 48), dirt = RGB(108, 88, 58), dirt2 = RGB(92, 74, 48);
		u16 crop = RGB(64, 92, 46);
		for (y = 20; y < WORLD_H - 20; y += 26) {
			for (x = 20; x < WORLD_W - 20; x += 46) {
				bg_rect(x + (y % 52 ? 0 : 20), y, 26, 12, (x + y) % 3 ? grass2 : crop);
			}
		}
		bg_rect(200, 14, 58, WORLD_H - 28, dirt);
		bg_rect(14, 214, WORLD_W - 28, 40, dirt);
		for (y = 16; y < WORLD_H - 16; y += 14) {
			bg_rect(204, y, 10, 4, dirt2);
			bg_rect(238, y + 6, 12, 4, dirt2);
		}
		for (x = 20; x < WORLD_W - 20; x += 22) bg_rect(x, 232, 10, 4, dirt2);
		bg_rect(64, 110, 40, 14, RGB(30, 52, 36));
		bg_rect(320, 200, 26, 16, RGB(30, 52, 36));
	} else {
		/* MERIDIAN MALL: checkered tiles and store accents */
		u16 a = RGB(198, 188, 170), b = RGB(176, 166, 150), accent = RGB(56, 112, 132), gold = RGB(206, 176, 96);
		for (y = 14; y < WORLD_H - 14; y++)
			for (x = 14; x < WORLD_W - 14; x++)
				bg_px(x, y, (((x - 14) / 16 + (y - 14) / 16) & 1) ? b : a);
		bg_rect(14, 14, WORLD_W - 28, 10, accent);
		bg_rect(14, WORLD_H - 24, WORLD_W - 28, 10, accent);
		bg_rect(14, 24, 10, WORLD_H - 48, accent);
		bg_rect(WORLD_W - 24, 24, 10, WORLD_H - 48, accent);
		bg_rect(24, 28, WORLD_W - 48, 4, gold);
		bg_rect(24, WORLD_H - 32, WORLD_W - 48, 4, gold);
		/* skylight carpet strip through the middle */
		for (y = 178; y < 190; y += 6) {
			bg_rect(24, y, WORLD_W - 48, 2, RGB(120, 60, 70));
		}
		bg_rect(24, 282, WORLD_W - 48, 14, RGB(120, 60, 70));
	}

	o = md->obst;
	while (o->w) { paint_obstacle(o); o++; }
	paint_border();

	/* a few decorative blood stains on the floor */
	for (i = 0; i < 6; i++) {
		int bx = 40 + rnd(WORLD_W - 80), by = 40 + rnd(WORLD_H - 80);
		bg_ellipse(bx, by, 3 + rnd(4), 2 + rnd(3), RGB(66, 16, 20));
	}
}

/* ------------------------------------------------------------- collision --- */
int is_obstacle_px(int px, int py)
{
	const Obst *o = maps[selMap].obst;
	while (o->w) {
		if (px >= o->x && px < o->x + o->w && py >= o->y && py < o->y + o->h) return 1;
		o++;
	}
	return 0;
}

int pos_blocked(int px, int py, int r)
{
	const Obst *o = maps[selMap].obst;
	if (px < 16 + r || py < 16 + r || px > WORLD_W - 16 - r || py > WORLD_H - 16 - r) return 1;
	while (o->w) {
		int qx = clamp(px, o->x, o->x + o->w), qy = clamp(py, o->y, o->y + o->h);
		int dx = px - qx, dy = py - qy;
		if (dx * dx + dy * dy < r * r) return 1;
		o++;
	}
	return 0;
}

/* Push a circle out of every obstacle it overlaps. Returns 1 if any
 * obstacle pushed it (used by AI steering to slide around walls). */
int push_out_obstacles(int *x, int *y, int rfp)
{
	const Obst *o = maps[selMap].obst;
	int hit = 0;
	*x = clamp(*x, (16) * FP + rfp, (WORLD_W - 16) * FP - rfp);
	*y = clamp(*y, (16) * FP + rfp, (WORLD_H - 16) * FP - rfp);
	while (o->w) {
		int rx0 = o->x * FP, ry0 = o->y * FP, rx1 = (o->x + o->w) * FP - 1, ry1 = (o->y + o->h) * FP - 1;
		int qx = clamp(*x, rx0, rx1), qy = clamp(*y, ry0, ry1);
		int dx = *x - qx, dy = *y - qy;
		int d2 = dx * dx + dy * dy;
		if (d2 < rfp * rfp) {
			hit = 1;
			if (d2 > 0) {
				int d = isqrt(d2);
				if (d < 1) d = 1;
				*x = qx + dx * rfp / d;
				*y = qy + dy * rfp / d;
			} else {
				int l = *x - rx0, r = rx1 - *x, t = *y - ry0, b = ry1 - *y;
				int mn = l, dir = 0;
				if (r < mn) { mn = r; dir = 1; }
				if (t < mn) { mn = t; dir = 2; }
				if (b < mn) { dir = 3; }
				if (dir == 0) *x = rx0 - rfp; else if (dir == 1) *x = rx1 + rfp;
				else if (dir == 2) *y = ry0 - rfp; else *y = ry1 + rfp;
			}
		}
		o++;
	}
	return hit;
}

/* ------------------------------------------------------------------- fx ---- */
void spawn_fx(int x, int y, int vx, int vy, int life, u16 col, int size)
{
	int i;
	for (i = 0; i < MAX_FX; i++) {
		if (!fx[i].active) {
			fx[i].active = 1; fx[i].x = x; fx[i].y = y; fx[i].vx = vx; fx[i].vy = vy;
			fx[i].life = life; fx[i].col = col; fx[i].size = size;
			return;
		}
	}
}

void update_fx(void)
{
	int i;
	for (i = 0; i < MAX_FX; i++) {
		if (!fx[i].active) continue;
		fx[i].x += fx[i].vx; fx[i].y += fx[i].vy;
		fx[i].vx = (fx[i].vx * 7) / 8; fx[i].vy = (fx[i].vy * 7) / 8;
		if (--fx[i].life <= 0) fx[i].active = 0;
	}
}

/* -------------------------------------------------------------- pickups --- */
int spawn_pickup(int kind, int px, int py)
{
	int i;
	for (i = 0; i < MAX_PICK; i++) {
		if (!pk[i].active) {
			pk[i].active = 1; pk[i].kind = kind;
			pk[i].x = clamp(px, 22, WORLD_W - 22) * FP;
			pk[i].y = clamp(py, 22, WORLD_H - 22) * FP;
			pk[i].life = 45 * 60;
			return 1;
		}
	}
	return 0;
}

/* Find a free floor spot between minD and maxD pixels from the player. */
int find_free_spot(int *px, int *py, int minD, int maxD)
{
	Survivor *p = &surv[playerIdx];
	int tries, ang, d, x, y;
	for (tries = 0; tries < 40; tries++) {
		ang = rnd(256);
		d = minD + rnd(maxD - minD + 1);
		x = p->x / FP + (d * cos_q(ang) >> 8);
		y = p->y / FP + (d * sin_q(ang) >> 8);
		if (!pos_blocked(x, y, 10)) { *px = x; *py = y; return 1; }
	}
	x = WORLD_W / 2 + rnd(160) - 80;
	y = WORLD_H / 2 + rnd(120) - 60;
	if (pos_blocked(x, y, 10)) { x = maps[selMap].px + 26; y = maps[selMap].py + 10; }
	*px = x; *py = y;
	return 1;
}

void spawn_random_pickup(void)
{
	int r = rnd(100), x = 0, y = 0, kind;
	if (!find_free_spot(&x, &y, 40, 110)) return;
	if (r < 40) kind = P_MEDKIT;
	else if (r < 70) kind = P_AMMO;
	else {
		int w = rnd(100);
		if (w < 28) kind = P_SHOTGUN;
		else if (w < 54) kind = P_SMG;
		else if (w < 78) kind = P_RIFLE;
		else kind = P_AXE;
	}
	spawn_pickup(kind, x, y);
}

void drop_supplies(void)
{
	Survivor *p = &surv[playerIdx];
	int x = 0, y = 0, k;
	if (wave <= 1) {
		/* opening drop: axe, med kit and ammo close to the squad */
		if (find_free_spot(&x, &y, 22, 40)) spawn_pickup(P_AXE, x, y);
		if (find_free_spot(&x, &y, 26, 46)) spawn_pickup(P_MEDKIT, x, y);
		if (find_free_spot(&x, &y, 30, 52)) spawn_pickup(p->owned & (1u << W_AXE) ? P_SHOTGUN : P_AMMO, x, y);
		if (find_free_spot(&x, &y, 34, 58)) spawn_pickup(P_RIFLE, x, y);
		return;
	}
	if (find_free_spot(&x, &y, 36, 90)) spawn_pickup(P_MEDKIT, x, y);
	if (find_free_spot(&x, &y, 40, 100)) {
		k = rnd(100);
		if (k < 22) spawn_pickup(P_SHOTGUN, x, y);
		else if (k < 42) spawn_pickup(P_SMG, x, y);
		else if (k < 64) spawn_pickup(P_RIFLE, x, y);
		else if (k < 88) spawn_pickup(P_AMMO, x, y);
		else spawn_pickup(P_AXE, x, y);
	}
	/* extra med kit when the squad is hurt */
	if (count_standing() < N_SURV || p->hp < p->maxhp / 2) {
		if (find_free_spot(&x, &y, 30, 74)) spawn_pickup(P_MEDKIT, x, y);
	}
}

void update_pickups(void)
{
	int i;
	for (i = 0; i < MAX_PICK; i++) {
		if (!pk[i].active) continue;
		if (--pk[i].life <= 0) pk[i].active = 0;
	}
}

int nearest_pickup(int x, int y, int rangePx)
{
	int i, best = -1, bd = rangePx * rangePx * FP * FP;
	for (i = 0; i < MAX_PICK; i++) {
		int d;
		if (!pk[i].active) continue;
		d = dist2_fp(x, y, pk[i].x, pk[i].y);
		if (d < bd) { bd = d; best = i; }
	}
	return best;
}
