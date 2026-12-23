/* render.c - game view, characters, pickups, top overlays and the bottom HUD. */
#include "game.h"
#include <string.h>

u16 fbMain[SCREEN_W * SCREEN_H];
u16 fbSub[SCREEN_W * SCREEN_H];

/* ------------------------------------------------------------- primitives --- */
static void draw_bar(u16 *fb, int x, int y, int w, int h, int frac, u16 fill)
{
	gfx_rect(fb, x - 1, y - 1, w + 2, h + 2, RGB(10, 10, 16));
	if (frac < 0) frac = 0;
	if (frac > 256) frac = 256;
	if (frac > 0) gfx_rect(fb, x, y, (w * frac + 127) / 256, h, fill);
}

static void draw_plus(u16 *fb, int cx, int cy, int size, u16 col)
{
	int arm = size / 2, t = 2;
	gfx_rect(fb, cx - arm, cy - t, size, t * 2 + 1, col);
	gfx_rect(fb, cx - t, cy - arm, t * 2 + 1, size, col);
}

static void draw_touch_btn(u16 *fb, int cx, int cy, int r, const char *label, int lit, u16 base)
{
	gfx_circle(fb, cx, cy + 1, r, RGB(8, 8, 14));
	gfx_circle(fb, cx, cy, r, lit ? COL_WHITE : RGB(40, 42, 60));
	gfx_circle(fb, cx, cy, r - 2, lit ? label[0] == 'A' ? RGB(220, 90, 80) : RGB(110, 170, 110) : base);
	gfx_ring(fb, cx, cy, r, lit ? COL_WHITE : RGB(96, 100, 126));
	if (r >= 15) gfx_text(fb, cx - 5, cy - 7, label, COL_WHITE, 2);
	else gfx_text(fb, cx - 2, cy - 3, label, COL_WHITE, 1);
}

/* ------------------------------------------------------------- survivors --- */
void draw_survivor_sprite(u16 *fb, int sx, int sy, int ch, int ax, int ay, int anim,
                          int sc, int flash, int weapon, int ring)
{
	u16 skin = RGB(232, 190, 150), pants = RGB(38, 40, 56);
	u16 body = flash ? COL_WHITE : char_body[ch];
	u16 trim = flash ? COL_WHITE : char_trim[ch];
	u16 hair = flash ? COL_WHITE : char_hair[ch];
	int px = -ay, py = ax;
	int step = (anim & 8) ? 3 * sc : -3 * sc;
	int fx0 = (ax * sc) >> 8, fy0 = (ay * sc) >> 8;
	int hxs, hys, gx, gy, i;

	if (sx < -44 || sx > SCREEN_W + 44 || sy < -44 || sy > SCREEN_H + 44) return;

	gfx_ellipse(fb, sx + sc, sy + 4 * sc, 8 * sc, 4 * sc, RGB(14, 14, 22));
	if (ring) gfx_ring(fb, sx, sy + 2, 11, RGB(70, 220, 255));

	/* legs step forward and back */
	for (i = -1; i <= 1; i += 2) {
		int ox = ((px * i * 4 * sc) >> 8) + ((ax * i * step) >> 8);
		int oy = ((py * i * 4 * sc) >> 8) + ((ay * i * step) >> 8);
		gfx_ellipse(fb, sx + ox, sy + 2 * sc + oy, 3 * sc, 3 * sc, pants);
	}
	/* torso */
	gfx_ellipse(fb, sx, sy, 6 * sc, 5 * sc, body);
	gfx_ellipse(fb, sx - fx0, sy - fy0, 4 * sc, 3 * sc, trim);
	gfx_ellipse(fb, sx - fx0, sy - fy0, 4 * sc, 3 * sc, trim);
	/* arms and hands */
	for (i = -1; i <= 1; i += 2) {
		int ox = (px * i * 6 * sc + ax * 4 * sc) >> 8;
		int oy = (py * i * 6 * sc + ay * 4 * sc) >> 8;
		int hx2 = (px * i * 6 * sc + ax * 7 * sc) >> 8;
		int hy2 = (py * i * 6 * sc + ay * 7 * sc) >> 8;
		gfx_ellipse(fb, sx + ox, sy + oy, 2 * sc + 1, 2 * sc + 1, body);
		gfx_circle(fb, sx + hx2, sy + hy2, 2 * sc, skin);
	}
	/* head: hair behind, face towards the aim direction */
	hxs = sx + ((ax * sc) >> 8);
	hys = sy + ((ay * sc) >> 8) - 2 * sc;
	if (sc > 1) hys -= sc;
	gfx_circle(fb, hxs - fx0, hys - fy0, 4 * sc, hair);
	gfx_circle(fb, hxs, hys, 3 * sc, flash ? COL_WHITE : skin);
	if (ay > 30 && !flash) {
		u16 eye = RGB(30, 24, 30);
		int ex = (px * 2 * sc) >> 8, ey = (py * 2 * sc) >> 8;
		gfx_rect(fb, hxs + ex - sc / 2, hys + ey, sc, sc, eye);
		gfx_rect(fb, hxs - ex - sc / 2, hys - ey, sc, sc, eye);
	}

	if (weapon < 0) return;   /* portrait pose without a weapon */
	/* weapon in the right hand */
	gx = sx + ((px * 6 * sc + ax * 7 * sc) >> 8);
	gy = sy + ((py * 6 * sc + ay * 7 * sc) >> 8);
	if (weapon == W_AXE) {
		int tx, ty;
		for (i = 0; i < 13 * sc; i += 2)
			gfx_rect(fb, gx + ((ax * i) >> 8) - sc, gy + ((ay * i) >> 8) - sc, 2 * sc, 2 * sc, RGB(124, 80, 38));
		tx = gx + ((ax * 13 * sc) >> 8);
		ty = gy + ((ay * 13 * sc) >> 8);
		for (i = -4 * sc; i <= 5 * sc; i += 2 * sc)
			gfx_rect(fb, tx + ((px * i) >> 8) - sc, ty + ((py * i) >> 8) - sc, 2 * sc, 2 * sc, RGB(198, 204, 214));
	} else {
		int len = (weapon == W_SHOTGUN ? 14 : weapon == W_RIFLE ? 13 : weapon == W_SMG ? 10 : 7) * sc;
		for (i = 0; i < len; i += 2 * sc)
			gfx_rect(fb, gx + ((ax * i) >> 8) - sc, gy + ((ay * i) >> 8) - sc, 2 * sc, 2 * sc, RGB(46, 48, 58));
		if (weapon == W_SHOTGUN)
			gfx_rect(fb, gx + ((ax * 2 * sc) >> 8) - sc, gy + ((ay * 2 * sc) >> 8) - sc, 3 * sc, 3 * sc, RGB(126, 82, 44));
		if (weapon == W_RIFLE) {
			/* small magazine and green receiver stripe */
			gfx_rect(fb, gx + ((ax * 5 * sc) >> 8) - sc, gy + ((ay * 5 * sc) >> 8) - sc, 2 * sc, 3 * sc, RGB(70, 150, 84));
			gfx_rect(fb, gx + ((ax * 4 * sc + px * 3 * sc) >> 8) - sc, gy + ((ay * 4 * sc + py * 3 * sc) >> 8) - sc, 2 * sc, 3 * sc, RGB(28, 30, 38));
		}
	}
}

void draw_zombie_sprite(u16 *fb, int sx, int sy, int zt, int ax, int ay, int anim,
                        int white, int hurt)
{
	int sc = zt == Z_BRUTE ? 2 : 1;
	u16 skin = zt == Z_RUNNER ? RGB(150, 170, 96) : zt == Z_BRUTE ? RGB(108, 128, 96) : RGB(122, 146, 104);
	u16 skin2 = zt == Z_RUNNER ? RGB(110, 130, 70) : zt == Z_BRUTE ? RGB(80, 98, 72) : RGB(92, 114, 80);
	u16 shirt = zt == Z_RUNNER ? RGB(138, 44, 40) : zt == Z_BRUTE ? RGB(74, 52, 48) : RGB(58, 66, 84);
	u16 pant = RGB(40, 40, 48);
	int px = -ay, py = ax, step = (anim & 8) ? 2 * sc : -2 * sc, i, hx, hy;

	if (white || hurt) { skin = skin2 = shirt = pant = COL_WHITE; }
	if (sx < -48 || sx > SCREEN_W + 48 || sy < -48 || sy > SCREEN_H + 48) return;

	gfx_ellipse(fb, sx + sc, sy + 4 * sc, 8 * sc, 4 * sc, RGB(14, 14, 22));
	for (i = -1; i <= 1; i += 2) {
		int ox = ((px * i * 4 * sc) >> 8) + ((ax * i * step) >> 8);
		int oy = ((py * i * 4 * sc) >> 8) + ((ay * i * step) >> 8);
		gfx_ellipse(fb, sx + ox, sy + 2 * sc + oy, 3 * sc, 3 * sc, pant);
	}
	gfx_ellipse(fb, sx, sy, 6 * sc, 5 * sc, shirt);
	if (!white) gfx_ellipse(fb, sx - sc, sy + sc, 2 * sc, 2 * sc, RGB(120, 24, 26));
	/* arms reaching forward */
	for (i = -1; i <= 1; i += 2) {
		int ox = (px * i * 5 * sc + ax * 8 * sc) >> 8;
		int oy = (py * i * 5 * sc + ay * 8 * sc) >> 8;
		int hx2 = (px * i * 5 * sc + ax * 11 * sc) >> 8;
		int hy2 = (py * i * 5 * sc + ay * 11 * sc) >> 8;
		gfx_ellipse(fb, sx + ox, sy + oy, 2 * sc + 1, 2 * sc + 1, shirt);
		gfx_circle(fb, sx + hx2, sy + hy2, 2 * sc, skin);
	}
	hx = sx + ((ax * 2 * sc) >> 8);
	hy = sy + ((ay * 2 * sc) >> 8) - sc;
	gfx_circle(fb, hx, hy, 4 * sc, skin2);
	gfx_circle(fb, hx + ((ax * sc) >> 8), hy + ((ay * sc) >> 8), 3 * sc, skin);
	if (!white) {
		u16 eye = zt == Z_RUNNER ? RGB(255, 120, 40) : RGB(235, 50, 40);
		int ex = (px * 2 * sc) >> 8, ey = (py * 2 * sc) >> 8;
		gfx_rect(fb, hx + ex - sc / 2, hy + ey - sc / 2, sc + 1, sc, eye);
		gfx_rect(fb, hx - ex - sc / 2, hy - ey - sc / 2, sc + 1, sc, eye);
	}
}

static void draw_downed(u16 *fb, int sx, int sy, int ch, int dir, int dead)
{
	u16 skin = RGB(232, 190, 150);
	if (sx < -30 || sx > SCREEN_W + 30 || sy < -30 || sy > SCREEN_H + 30) return;
	gfx_ellipse(fb, sx, sy + 2, 13, 7, dead ? RGB(50, 14, 18) : RGB(100, 16, 20));
	gfx_ellipse(fb, sx, sy, 9, 5, dead ? RGB(60, 60, 70) : char_trim[ch]);
	gfx_ellipse(fb, sx - 2 * dir, sy, 5, 4, dead ? RGB(80, 80, 90) : char_body[ch]);
	gfx_circle(fb, sx + 7 * dir, sy - 1, 4, char_hair[ch]);
	gfx_circle(fb, sx + 8 * dir, sy, 2, skin);
	gfx_circle(fb, sx + 4 * dir, sy + 4, 2, skin);
}

void draw_pickup_icon(u16 *fb, int sx, int sy, int kind, int pulse)
{
	static const u16 glow[6] = { RGB(240, 240, 240), RGB(240, 200, 70), RGB(240, 140, 60), RGB(100, 180, 255), RGB(230, 230, 240), RGB(120, 235, 150) };
	gfx_ellipse(fb, sx + 1, sy + 5, 7, 3, RGB(14, 14, 22));
	if ((pulse & 16) == 0) gfx_ring(fb, sx, sy, 11, glow[kind]);
	switch (kind) {
	case P_MEDKIT:
		gfx_rect(fb, sx - 7, sy - 5, 14, 11, RGB(236, 236, 236));
		gfx_frame(fb, sx - 7, sy - 5, 14, 11, RGB(120, 120, 130));
		gfx_rect(fb, sx - 1, sy - 3, 3, 7, RGB(214, 40, 40));
		gfx_rect(fb, sx - 3, sy - 1, 7, 3, RGB(214, 40, 40));
		break;
	case P_AMMO:
		gfx_rect(fb, sx - 7, sy - 5, 14, 10, RGB(84, 96, 54));
		gfx_frame(fb, sx - 7, sy - 5, 14, 10, RGB(40, 46, 26));
		gfx_rect(fb, sx - 5, sy - 3, 3, 6, RGB(240, 200, 70));
		gfx_rect(fb, sx - 1, sy - 3, 3, 6, RGB(240, 200, 70));
		gfx_rect(fb, sx + 3, sy - 3, 3, 6, RGB(240, 200, 70));
		break;
	default: {
		u16 top = kind == P_SHOTGUN ? RGB(200, 110, 50) : kind == P_SMG ? RGB(70, 130, 210) : kind == P_RIFLE ? RGB(80, 180, 100) : RGB(210, 210, 220);
		gfx_rect(fb, sx - 8, sy - 6, 16, 12, RGB(96, 66, 38));
		gfx_frame(fb, sx - 8, sy - 6, 16, 12, RGB(52, 34, 18));
		gfx_rect(fb, sx - 6, sy - 4, 12, 3, top);
		if (kind == P_AXE) {
			gfx_rect(fb, sx - 5, sy + 1, 10, 2, RGB(140, 96, 50));
			gfx_rect(fb, sx + 4, sy - 1, 2, 6, RGB(214, 220, 230));
		} else if (kind == P_SHOTGUN) {
			gfx_rect(fb, sx - 5, sy + 1, 11, 2, RGB(200, 200, 210));
		} else if (kind == P_RIFLE) {
			gfx_rect(fb, sx - 6, sy + 1, 12, 2, RGB(200, 200, 210));
			gfx_rect(fb, sx - 2, sy + 3, 2, 3, RGB(30, 30, 36));
			gfx_rect(fb, sx + 4, sy, 2, 2, RGB(30, 30, 36));
		} else {
			gfx_rect(fb, sx - 5, sy + 1, 8, 2, RGB(200, 200, 210));
			gfx_rect(fb, sx + 2, sy + 2, 2, 3, RGB(30, 30, 36));
		}
		break; }
	}
}

static void blit_world(int cx, int cy)
{
	int y;
	for (y = 0; y < SCREEN_H; y++)
		memcpy(fbMain + y * SCREEN_W, bgWorld + (cy + y) * WORLD_W + cx, SCREEN_W * 2);
}

/* ----------------------------------------------------------- game screen --- */
void render_play(u16 *fb)
{
	Survivor *p = &surv[playerIdx];
	int camX, camY, ox = 0, oy = 0, i;
	int sx = 0, sy = 0;
	char buf[48], *d, tb[8];

	camX = clamp(p->x / FP - VIEW_W / 2, 0, WORLD_W - VIEW_W);
	camY = clamp(p->y / FP - VIEW_H / 2, 0, WORLD_H - VIEW_H);
	if (shake > 0) { ox = rnd(5) - 2; oy = rnd(5) - 2; }
	viewX = clamp(camX + ox, 0, WORLD_W - VIEW_W);
	viewY = clamp(camY + oy, 0, WORLD_H - VIEW_H);
	blit_world(viewX, viewY);

	/* pickups */
	for (i = 0; i < MAX_PICK; i++) {
		Pickup *k = &pk[i];
		int boby;
		if (!k->active) continue;
		if (k->life < 5 * 60 && (frameCount & 8)) continue;
		boby = sin_q((frameCount * 3 + i * 40) & 255) >> 7;
		draw_pickup_icon(fb, k->x / FP - viewX, k->y / FP - viewY + boby, k->kind, frameCount + i * 8);
	}

	/* downed and dead survivors */
	for (i = 0; i < N_SURV; i++) {
		Survivor *s = &surv[i];
		if (s->state == S_UP) continue;
		sx = s->x / FP - viewX; sy = s->y / FP - viewY;
		draw_downed(fb, sx, sy, i, s->facex >= 0 ? 1 : -1, s->state == S_DEAD);
	}
	/* zombies */
	for (i = 0; i < MAX_Z; i++) {
		Zombie *z = &zb[i];
		if (!z->active) continue;
		sx = z->x / FP - viewX; sy = z->y / FP - viewY;
		draw_zombie_sprite(fb, sx, sy, z->type, z->facex, z->facey, z->anim, 0, z->hurt > 1);
		if (z->hurt > 0 && z->hp < z->maxhp) {
			int w = z->type == Z_BRUTE ? 22 : 12;
			draw_bar(fb, sx - w / 2, sy - (z->type == Z_BRUTE ? 26 : 17), w, 3, z->hp * 256 / z->maxhp, RGB(230, 70, 60));
		}
	}
	/* AI survivors */
	for (i = 0; i < N_SURV; i++) {
		Survivor *s = &surv[i];
		if (i == playerIdx || s->state != S_UP) continue;
		sx = s->x / FP - viewX; sy = s->y / FP - viewY;
		draw_survivor_sprite(fb, sx, sy, i, s->aimx, s->aimy, s->anim, 1, s->flash > 2, W_PISTOL, 0);
		draw_bar(fb, sx - 10, sy - 15, 20, 3, s->hp * 256 / s->maxhp,
		         s->hp * 256 / s->maxhp > 100 ? RGB(80, 210, 90) : RGB(235, 80, 60));
	}
	/* the player */
	sx = p->x / FP - viewX; sy = p->y / FP - viewY;
	if (p->state == S_UP) {
		draw_survivor_sprite(fb, sx, sy, playerIdx, p->aimx, p->aimy, p->anim, 1, p->flash > 2, p->weapon, 1);
		if (p->reload > 0) {
			int mxr = wdef[p->weapon].reload;
			draw_bar(fb, sx - 11, sy + 15, 22, 3, (mxr - p->reload) * 256 / (mxr ? mxr : 1), RGB(90, 200, 255));
		}
		if (p->healTimer > 0) {
			draw_bar(fb, sx - 11, sy + 15, 22, 3, (70 - p->healTimer) * 256 / 70, RGB(110, 235, 130));
			draw_plus(fb, sx, sy - 18, 8, RGB(250, 250, 250));
		}
		/* axe swing arc */
		if (p->swingAnim > 0) {
			int k, t = p->swingAnim;
			int rad = 14 + (SWING_ANIM - t) * 2;
			if (rad > 30) rad = 30;
			for (k = -70; k <= 70; k += 10) {
				int ax, ay;
				rot_vec(p->swingx, p->swingy, (k * 182) >> 8, &ax, &ay);
				gfx_circle(fb, sx + ((ax * rad) >> 8), sy + ((ay * rad) >> 8), t > 9 ? 2 : 1,
				           t > 5 ? RGB(235, 240, 250) : RGB(160, 170, 190));
			}
		}
	}

	/* bleed-out and revive markers for downed survivors (clamped to screen edges) */
	for (i = 0; i < N_SURV; i++) {
		Survivor *s = &surv[i];
		int mx2, my2, on;
		if (s->state != S_DOWN) continue;
		sx = s->x / FP - viewX; sy = s->y / FP - viewY;
		on = sx >= 12 && sx <= SCREEN_W - 12 && sy >= 16 && sy <= SCREEN_H - 12;
		mx2 = clamp(sx, 12, SCREEN_W - 12);
		my2 = clamp(sy - 24, 12, SCREEN_H - 12);
		{
			int pulse = (frameCount >> 3) & 1;
			draw_plus(fb, mx2, my2 - pulse * 2, 8 + pulse * 2, (frameCount & 16) ? RGB(255, 80, 70) : RGB(255, 170, 160));
		}
		if (on) {
			draw_bar(fb, sx - 11, sy - 13, 22, 3, s->downTimer * 256 / DOWN_FRAMES, RGB(255, 150, 40));
			if (s->revProg > 0) draw_bar(fb, sx - 11, sy - 17, 22, 3, s->revProg * 256 / REVIVE_NEED, RGB(110, 235, 130));
		}
	}

	/* bullets */
	for (i = 0; i < MAX_B; i++) {
		Bullet *b = &bl[i];
		int bx, by, tx, ty;
		if (!b->active) continue;
		bx = b->x / FP - viewX; by = b->y / FP - viewY;
		tx = bx - (b->vx * 2) / FP; ty = by - (b->vy * 2) / FP;
		gfx_line(fb, bx, by, tx, ty, b->owner == playerIdx ? RGB(255, 236, 140) : RGB(150, 230, 255));
	}
	/* particles */
	for (i = 0; i < MAX_FX; i++) {
		Fx *f = &fx[i];
		if (!f->active) continue;
		gfx_rect(fb, f->x / FP - viewX, f->y / FP - viewY, f->size, f->size, f->col);
	}

	/* top status strip */
	d = buf; put_str2(&d, "WAVE "); put_num2(&d, wave < 1 ? 1 : wave, 1); *d = 0;
	gfx_text_shadow(fb, 4, 3, buf, RGB(255, 214, 80), RGB(16, 12, 12), 1);
	d = buf; put_str2(&d, "TIME "); fmt_time(tb, stageFrames); put_str2(&d, tb); *d = 0;
	gfx_text_shadow(fb, (SCREEN_W - gfx_text_width(buf, 1)) / 2, 3, buf, COL_WHITE, RGB(16, 12, 12), 1);
	d = buf; put_str2(&d, "SCORE "); put_num2(&d, score, 1); *d = 0;
	gfx_text_shadow(fb, SCREEN_W - 4 - gfx_text_width(buf, 1), 3, buf, RGB(170, 220, 255), RGB(16, 12, 12), 1);

	/* action prompt */
	{
		const char *msg = 0;
		int rv = player_revive_target();
		if (p->state == S_UP) {
			if (rv >= 0) msg = "HOLD B TO REVIVE";
			else {
				int pi = nearest_pickup(p->x, p->y, 24);
				if (pi >= 0) {
					switch (pk[pi].kind) {
					case P_MEDKIT: msg = "B: TAKE MED KIT"; break;
					case P_AMMO: msg = "B: TAKE AMMO"; break;
					case P_SHOTGUN: msg = "B: TAKE SHOTGUN"; break;
					case P_SMG: msg = "B: TAKE SMG"; break;
					case P_RIFLE: msg = "B: TAKE RIFLE"; break;
					default: msg = "B: TAKE AXE"; break;
					}
				}
			}
		}
		if (msg) {
			int w = gfx_text_width(msg, 1);
			gfx_rect(fb, (SCREEN_W - w) / 2 - 6, 173, w + 12, 14, RGB(12, 12, 20));
			gfx_frame(fb, (SCREEN_W - w) / 2 - 6, 173, w + 12, 14, RGB(90, 200, 240));
			gfx_text(fb, (SCREEN_W - w) / 2, 177, msg, COL_WHITE, 1);
		}
	}

	/* wave banner */
	if (bannerTimer > 0) {
		gfx_rect(fb, 18, 62, 220, 42, RGB(12, 12, 20));
		gfx_frame(fb, 18, 62, 220, 42, RGB(230, 180, 60));
		gfx_text_center(fb, 70, bannerLine, RGB(255, 214, 80), 2);
		gfx_text_center(fb, 90, bannerSub, RGB(190, 200, 220), 1);
	}
}

void render_pause(u16 *fb)
{
	render_play(fb);
	gfx_rect(fb, 40, 60, 176, 72, RGB(16, 16, 28));
	gfx_frame(fb, 40, 60, 176, 72, RGB(90, 200, 240));
	gfx_text_center(fb, 70, "PAUSED", RGB(255, 214, 80), 2);
	gfx_text_center(fb, 96, "START: RESUME", COL_WHITE, 1);
	gfx_text_center(fb, 108, "B: QUIT TO TITLE", RGB(190, 195, 210), 1);
	gfx_text_center(fb, 120, "A: SHOOT   X: SWAP   Y: MED", RGB(150, 160, 180), 1);
}

/* ------------------------------------------------------------ bottom HUD --- */
void draw_sub_play(u16 *fb)
{
	int i, y0;
	char buf[52], *d, tb[8];
	Survivor *p = &surv[playerIdx];
	u16 dpad = RGB(56, 62, 84);

	gfx_clear(fb, RGB(12, 12, 20));
	gfx_rect(fb, 0, 0, 256, 23, RGB(22, 22, 34));
	gfx_hline(fb, 0, 23, 256, RGB(60, 64, 88));

	d = buf; put_str2(&d, "WAVE "); put_num2(&d, wave < 1 ? 1 : wave, 1); *d = 0;
	gfx_text(fb, 5, 3, buf, RGB(255, 214, 80), 1);
	d = buf; put_str2(&d, "TIME "); fmt_time(tb, stageFrames); put_str2(&d, tb); *d = 0;
	gfx_text(fb, 84, 3, buf, COL_WHITE, 1);
	d = buf; put_str2(&d, "KILLS "); put_num2(&d, kills, 1); *d = 0;
	gfx_text(fb, 251 - gfx_text_width(buf, 1), 3, buf, RGB(170, 220, 255), 1);

	d = buf; put_str2(&d, "SCORE "); put_num2(&d, score, 1); *d = 0;
	gfx_text(fb, 5, 13, buf, RGB(196, 196, 210), 1);
	gfx_text(fb, (256 - gfx_text_width(map_name[selMap], 1)) / 2, 13, map_name[selMap], RGB(150, 160, 180), 1);
	if (waveState == WS_BREAK) {
		int secs = breakTimer / 60 + 1;
		if (secs > 99) secs = 99;
		d = buf; put_str2(&d, "NEXT IN "); put_num2(&d, secs, 1); *d = 0;
		gfx_text(fb, 251 - gfx_text_width(buf, 1), 13, buf, RGB(255, 170, 90), 1);
	} else {
		d = buf; put_str2(&d, "ALIVE "); put_num2(&d, count_standing(), 1); put_str2(&d, "/4"); *d = 0;
		gfx_text(fb, 251 - gfx_text_width(buf, 1), 13, buf, RGB(255, 170, 90), 1);
	}

	/* survivor cards */
	for (i = 0; i < N_SURV; i++) {
		Survivor *s = &surv[i];
		y0 = 26 + i * 23;
		gfx_rect(fb, 3, y0, 250, 21, RGB(26, 26, 40));
		gfx_rect(fb, 3, y0, 4, 21, s->state == S_UP ? char_body[i] : char_trim[i]);
		if (i == playerIdx) gfx_frame(fb, 2, y0 - 1, 252, 23, RGB(70, 200, 250));
		if (s->state == S_DOWN && (frameCount & 16)) gfx_frame(fb, 3, y0, 250, 21, RGB(240, 70, 60));

		gfx_text(fb, 11, y0 + 2, char_name[i], COL_WHITE, 1);
		if (i == playerIdx) gfx_text(fb, 40, y0 + 2, "YOU", RGB(90, 215, 250), 1);
		else gfx_text(fb, 40, y0 + 2, "AI", RGB(150, 150, 170), 1);
		if (s->state == S_UP) {
			const char *wn = i == playerIdx ? wdef[p->weapon].name : "PISTOL";
			gfx_text(fb, 64, y0 + 2, wn, RGB(210, 200, 150), 1);
		}
		d = buf; put_str2(&d, "MED "); put_num2(&d, s->medkits, 1); *d = 0;
		gfx_text(fb, 116, y0 + 2, buf, RGB(255, 170, 170), 1);

		if (s->state == S_DOWN) {
			d = buf; put_str2(&d, "DOWN "); put_num2(&d, s->downTimer / 60 + 1, 1); put_str2(&d, "S"); *d = 0;
			gfx_text(fb, 250 - gfx_text_width(buf, 1), y0 + 2, buf,
			         (frameCount & 16) ? RGB(255, 90, 80) : RGB(255, 170, 90), 1);
		} else if (s->state == S_DEAD) {
			gfx_text(fb, 250 - gfx_text_width("DEAD", 1), y0 + 2, "DEAD", RGB(150, 150, 160), 1);
		} else if (s->healTimer > 0) {
			gfx_text(fb, 250 - gfx_text_width("HEALING", 1), y0 + 2, "HEALING", RGB(120, 235, 140), 1);
		}

		if (s->state == S_UP) {
			int frac = s->hp * 256 / s->maxhp;
			u16 hpcol = frac > 128 ? RGB(80, 210, 90) : (frac > 64 ? RGB(235, 190, 60) : RGB(235, 70, 60));
			draw_bar(fb, 11, y0 + 12, 100, 6, frac, hpcol);
			d = buf; put_str2(&d, "HP "); put_num2(&d, s->hp, 1); *d = 0;
			gfx_text(fb, 117, y0 + 11, buf, RGB(210, 210, 220), 1);
			if (s->resc >= 0) gfx_text(fb, 250 - gfx_text_width("RESCUING", 1), y0 + 11, "RESCUING", RGB(110, 235, 130), 1);
		} else if (s->state == S_DOWN) {
			draw_bar(fb, 11, y0 + 11, 100, 5, s->revProg * 256 / REVIVE_NEED, RGB(110, 235, 130));
			draw_bar(fb, 11, y0 + 17, 100, 2, s->downTimer * 256 / DOWN_FRAMES, RGB(255, 150, 40));
			if (s->revProg > 0) gfx_text(fb, 117, y0 + 11, "REVIVING", RGB(110, 235, 130), 1);
			else gfx_text(fb, 117, y0 + 11, "NEEDS HELP", RGB(255, 120, 90), 1);
		}
	}

	/* weapon panel */
	gfx_rect(fb, 3, 120, 250, 29, RGB(18, 22, 36));
	gfx_frame(fb, 3, 120, 250, 29, RGB(50, 120, 170));
	{
		int wp = p->weapon;
		const WeaponDef *w = &wdef[wp];
		gfx_text(fb, 8, 123, w->name, RGB(255, 220, 90), 1);
		if (w->melee) {
			gfx_text(fb, 8, 132, "MELEE", COL_WHITE, 2);
			gfx_text(fb, 88, 134, "SWING ARC", RGB(150, 160, 180), 1);
		} else {
			d = buf; put_num2(&d, p->ammo[wp], 2); *d++ = '/';
			if (wp == W_PISTOL) put_str2(&d, "INF"); else put_num2(&d, p->spare[wp], 2);
			*d = 0;
			gfx_text(fb, 8, 132, buf, p->ammo[wp] ? COL_WHITE : RGB(255, 90, 80), 2);
			if (p->reload > 0)
				gfx_text(fb, 88, 134, "RELOADING", (frameCount & 8) ? RGB(90, 200, 255) : RGB(70, 120, 160), 1);
			else if (p->ammo[wp] == 0 && wp != W_PISTOL && p->spare[wp] == 0)
				gfx_text(fb, 88, 134, "NO AMMO", RGB(255, 90, 80), 1);
			else
				gfx_text(fb, 88, 134, "A: FIRE", RGB(130, 150, 170), 1);
		}
		d = buf; put_str2(&d, "MEDKIT "); put_num2(&d, p->medkits, 1); put_str2(&d, "  Y"); *d = 0;
		gfx_text(fb, 152, 123, buf, RGB(255, 180, 180), 1);
		gfx_text(fb, 152, 132, "X: SWAP WEAPON", RGB(170, 190, 210), 1);
		gfx_text(fb, 152, 140, "B: TAKE / REVIVE", RGB(170, 190, 210), 1);
	}

	/* touch controls strip */
	gfx_rect(fb, 0, 152, 256, 40, RGB(16, 16, 26));
	gfx_hline(fb, 0, 152, 256, RGB(50, 54, 74));
	gfx_rect(fb, PAD_CX - 5, PAD_CY - PAD_HALF, 10, PAD_HALF * 2, RGB(36, 40, 56));
	gfx_rect(fb, PAD_CX - PAD_HALF, PAD_CY - 5, PAD_HALF * 2, 10, RGB(36, 40, 56));
	if (uiPad & 1) gfx_rect(fb, PAD_CX - 5, PAD_CY - PAD_HALF, 10, 12, dpad);
	if (uiPad & 2) gfx_rect(fb, PAD_CX + 3, PAD_CY - 5, 12, 10, dpad);
	if (uiPad & 4) gfx_rect(fb, PAD_CX - 5, PAD_CY + 3, 10, 12, dpad);
	if (uiPad & 8) gfx_rect(fb, PAD_CX - PAD_HALF, PAD_CY - 5, 12, 10, dpad);
	draw_touch_btn(fb, BTN_A_X, BTN_A_Y, BTN_A_R, "A", uiA, RGB(150, 50, 46));
	draw_touch_btn(fb, BTN_B_X, BTN_B_Y, BTN_B_R, "B", uiB, RGB(60, 110, 60));
	draw_touch_btn(fb, BTN_X_X, BTN_X_Y, BTN_X_R, "X", uiX, RGB(60, 80, 140));
	draw_touch_btn(fb, BTN_Y_X, BTN_Y_Y, BTN_Y_R, "Y", uiY, RGB(140, 110, 50));
}
