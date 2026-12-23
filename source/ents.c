/* ents.c - survivors, zombies, bullets, waves, revives, pickups. */
#include "game.h"

Survivor surv[N_SURV];
Zombie zb[MAX_Z];
Bullet bl[MAX_B];
Pickup pk[MAX_PICK];
Fx fx[MAX_FX];

int gameState = GS_TITLE, selChar = 0, selMap = 0, playerIdx = 0;
int frameCount, stageFrames, wave, waveCleared, waveState = WS_BREAK, breakTimer;
int quota, spawned, spawnTimer, spawnInterval, hpMul = 256, spdMul = 256, supplyTimer;
int score, kills, shake, overDelay, resultDelay, bannerTimer, bannerTimer2;
char bannerLine[40], bannerSub[40];
int viewX, viewY, gHeld, gDown;
int cdHit, cdGun, cdHurt, cdZdie, cdGroan, cdStep, entSeed = 20261222;
int goArrowT;

/* --------------------------------------------------------- count helpers --- */
int count_standing(void)
{
	int i, n = 0;
	for (i = 0; i < N_SURV; i++) if (surv[i].state == S_UP) n++;
	return n;
}

int count_active_zombies(void)
{
	int i, n = 0;
	for (i = 0; i < MAX_Z; i++) if (zb[i].active) n++;
	return n;
}

int brute_alive(void)
{
	int i, n = 0;
	for (i = 0; i < MAX_Z; i++) if (zb[i].active && zb[i].type == Z_BRUTE) n++;
	return n;
}

static int count_pickups(void)
{
	int i, n = 0;
	for (i = 0; i < MAX_PICK; i++) if (pk[i].active) n++;
	return n;
}

static int nearest_zombie(int x, int y, int rangePx)
{
	int i, best = -1, bd = rangePx * rangePx * FP * FP;
	for (i = 0; i < MAX_Z; i++) {
		int d;
		if (!zb[i].active) continue;
		d = dist2_fp(x, y, zb[i].x, zb[i].y);
		if (d < bd) { bd = d; best = i; }
	}
	return best;
}

/* True if the path from (x,y) along the unit direction (ax,ay) is free of
 * obstacles for the next few pixels. Used by AI steering. */
static int clear_ahead(int x, int y, int ax, int ay, int rpx)
{
	int d;
	for (d = rpx + 6; d <= rpx + 12; d += 6) {
		int px = (x + ((ax * d * FP) >> 8)) / FP;
		int py = (y + ((ay * d * FP) >> 8)) / FP;
		if (pos_blocked(px, py, rpx)) return 0;
	}
	return 1;
}

/* Pick a travel direction close to (ax,ay) that is not blocked. Turns of
 * 22.5, 45 ... 180 degrees to the side in "*side" are tried first, then the
 * other side; the side that worked is kept so units walk around an obstacle
 * the same way every frame instead of jittering in front of it. */
static int steer_dir(int x, int y, int ax, int ay, int rpx, int *sdx, int *sdy, int *side)
{
	int pass, k, s0 = *side;
	for (pass = 0; pass < 2; pass++) {
		int sd = pass == 0 ? s0 : -s0;
		for (k = 0; k < 8; k++) {
			int a = (k + 1) * 16 * sd, rx, ry;
			if (a == 128 || a == -128) { rx = -ax; ry = -ay; }
			else rot_vec(ax, ay, a, &rx, &ry);
			if (clear_ahead(x, y, rx, ry, rpx)) {
				*side = sd; *sdx = rx; *sdy = ry;
				return 1;
			}
		}
	}
	*sdx = 0; *sdy = 0;
	return 0;
}

/* Move an AI survivor, steering around obstacles. */
static void move_ai(Survivor *s, int ax, int ay, int speed)
{
	int sdx, sdy, sd = s->wallDir ? s->wallDir : ((s->ord & 1) ? -1 : 1);
	if (!steer_dir(s->x, s->y, ax, ay, 6, &sdx, &sdy, &sd)) return;
	s->wallDir = sd;
	s->x += (sdx * speed) >> 8;
	s->y += (sdy * speed) >> 8;
	push_out_obstacles(&s->x, &s->y, 6 * FP);
}

/* Line of sight between two world points, in 1/16 pixel. */
static int has_los(int x0, int y0, int x1, int y1)
{
	int dx = x1 - x0, dy = y1 - y0;
	int steps = isqrt(dx * dx + dy * dy) / (10 * FP) + 1;
	int k;
	for (k = 1; k < steps; k++) {
		int px = (x0 + dx * k / steps) / FP, py = (y0 + dy * k / steps) / FP;
		if (is_obstacle_px(px, py)) return 0;
	}
	return 1;
}

/* ------------------------------------------------------------- zombies ----- */
static void kill_zombie(int i)
{
	Zombie *z = &zb[i];
	int zx = z->x / FP, zy = z->y / FP, k, n;
	score += z->type == Z_BRUTE ? 500 : (z->type == Z_RUNNER ? 150 : 100);
	kills++;
	bg_ellipse(zx, zy, 5 + rnd(4), 4 + rnd(3), RGB(84, 14, 18));
	n = z->type == Z_BRUTE ? 10 : 5;
	for (k = 0; k < n; k++)
		spawn_fx(z->x, z->y, rnd(400) - 200, rnd(400) - 200, 12 + rnd(14), RGB(190, 30, 30), 2);
	sfx_lim(sfx_zdie, sfx_zdie_len, 75, &cdZdie, 6);
	if (z->type == Z_BRUTE) {
		shake = 7;
		if (rnd(100) < 70 && !pos_blocked(zx, zy, 8))
			spawn_pickup(rnd(100) < 55 ? P_MEDKIT : P_AMMO, zx, zy);
	}
	z->active = 0;
}

static void damage_zombie(int zi, int dmg, int ax, int ay, int knock, int melee)
{
	Zombie *z = &zb[zi];
	int k;
	z->hp -= dmg;
	z->hurt = 4;
	for (k = 0; k < (melee ? 5 : 2); k++)
		spawn_fx(z->x, z->y, rnd(300) - 150 + (ax * 80 >> 8), rnd(300) - 150 + (ay * 80 >> 8),
		         10 + rnd(10), RGB(200, 32, 32), 2);
	sfx_lim(sfx_hit, sfx_hit_len, 70, &cdHit, 3);
	if (z->hp <= 0) { kill_zombie(zi); return; }
	z->kx += (ax * knock * FP) >> 8;
	z->ky += (ay * knock * FP) >> 8;
}

static int pick_zombie_type(void)
{
	if (wave >= 4 && brute_alive() < 1 + wave / 5 && rnd(100) < 5 + wave) return Z_BRUTE;
	if (wave >= 2 && rnd(100) < 8 + wave * 3) return Z_RUNNER;
	return Z_WALKER;
}

static int spawn_zombie(int type)
{
	int tries, x, y, k;
	for (tries = 0; tries < 30; tries++) {
		int j, ok = 1;
		k = rnd(4);
		if (k == 0) { x = 28 + rnd(WORLD_W - 56); y = 28; }
		else if (k == 1) { x = 28 + rnd(WORLD_W - 56); y = WORLD_H - 28; }
		else if (k == 2) { x = 28; y = 28 + rnd(WORLD_H - 56); }
		else { x = WORLD_W - 28; y = 28 + rnd(WORLD_H - 56); }
		if (pos_blocked(x, y, 9)) continue;
		for (j = 0; j < N_SURV; j++) {
			int dx, dy;
			if (surv[j].state != S_UP) continue;
			dx = surv[j].x / FP - x; dy = surv[j].y / FP - y;
			if (dx * dx + dy * dy < 95 * 95) { ok = 0; break; }
		}
		if (!ok) continue;
		for (k = 0; k < MAX_Z; k++) {
			if (zb[k].active) continue;
			{
				Zombie *z = &zb[k];
				int hpb, spb, dmgb;
				if (type == Z_RUNNER) { hpb = 24; spb = 74; dmgb = 6; }
				else if (type == Z_BRUTE) { hpb = 240; spb = 27; dmgb = 22; }
				else { hpb = 40; spb = 34; dmgb = 8; }
				z->active = 1; z->type = type;
				z->hp = z->maxhp = (hpb * hpMul) >> 8;
				z->speed = (spb * spdMul) >> 8;
				z->dmg = dmgb;
				z->x = x * FP; z->y = y * FP;
				z->atkCd = 20; z->hurt = 0; z->anim = rnd(16);
				z->facex = 0; z->facey = 256; z->kx = 0; z->ky = 0; z->spawnT = 14;
				return 1;
			}
		}
		return 0;
	}
	return 0;
}

/* ------------------------------------------------------------- survivors --- */
static void down_survivor(int i)
{
	Survivor *s = &surv[i];
	if (s->state != S_UP) return;
	s->hp = 0; s->state = S_DOWN; s->downTimer = DOWN_FRAMES; s->revProg = 0;
	s->healTimer = 0; s->reload = 0; s->swingAnim = 0; s->invuln = 0; s->flash = 0;
	shake = 9;
	play_sfx(sfx_down, sfx_down_len, 95);
	spawn_fx(s->x, s->y, 0, -100, 20, RGB(220, 40, 40), 3);
}

static void revive_survivor(int i)
{
	Survivor *s = &surv[i];
	int k;
	s->state = S_UP; s->hp = 45; if (s->hp > s->maxhp) s->hp = s->maxhp;
	s->invuln = 120; s->revProg = 0; s->flash = 0; s->fireCd = 20; s->healCd = 30;
	score += 100;
	play_sfx(sfx_revive, sfx_revive_len, 95);
	for (k = 0; k < 8; k++)
		spawn_fx(s->x + rnd(40) - 20, s->y + rnd(40) - 20, 0, -90 - rnd(60), 18 + rnd(14), RGB(120, 235, 140), 3);
}

static void hurt_survivor(int i, int dmg)
{
	Survivor *s = &surv[i];
	int k;
	if (s->state != S_UP || s->invuln > 0) return;
	s->hp -= dmg;
	s->flash = 6; s->invuln = 10;
	if (s->healTimer > 0) s->healTimer = 0;
	for (k = 0; k < 3; k++)
		spawn_fx(s->x, s->y, rnd(260) - 130, rnd(260) - 130, 10 + rnd(8), RGB(210, 40, 40), 2);
	sfx_lim(sfx_hurt, sfx_hurt_len, 80, &cdHurt, 10);
	if (i == playerIdx) shake = 5;
	if (s->hp <= 0) down_survivor(i);
}

static void fire_bullet(int x, int y, int ax, int ay, int speed, int dmg, int owner, int knock)
{
	int i;
	for (i = 0; i < MAX_B; i++) {
		Bullet *b = &bl[i];
		if (b->active) continue;
		b->active = 1;
		b->x = x; b->y = y;
		b->vx = (ax * speed * FP) >> 8;
		b->vy = (ay * speed * FP) >> 8;
		b->life = 44; b->dmg = dmg; b->owner = owner; b->knock = knock;
		return;
	}
}

static void finish_reload(Survivor *p)
{
	int wp = p->weapon;
	const WeaponDef *w = &wdef[wp];
	int need;
	if (w->melee) return;
	need = w->mag - p->ammo[wp];
	if (wp == W_PISTOL) p->ammo[wp] = w->mag;
	else {
		int take = need < p->spare[wp] ? need : p->spare[wp];
		p->ammo[wp] += take;
		p->spare[wp] -= take;
	}
	sfx_lim(sfx_reload, sfx_reload_len, 70, &cdStep, 4);
}

static void start_reload(Survivor *p)
{
	int wp = p->weapon;
	const WeaponDef *w = &wdef[wp];
	if (w->melee || p->reload > 0) return;
	if (p->ammo[wp] >= w->mag) return;
	if (wp != W_PISTOL && p->spare[wp] <= 0) return;
	p->reload = char_rate(playerIdx, w->reload);
	if (p->reload < 1) p->reload = 1;
	sfx_lim(sfx_reload, sfx_reload_len, 80, &cdStep, 8);
}

static void cycle_weapon(Survivor *p)
{
	int k;
	for (k = 1; k <= W_COUNT; k++) {
		int w = (p->weapon + k) % W_COUNT;
		if (p->owned & (1u << w)) {
			if (w != p->weapon) {
				p->weapon = w; p->reload = 0; p->swingAnim = 0;
				play_sfx(sfx_click, sfx_click_len, 70);
			}
			return;
		}
	}
}

static int apply_pickup(Survivor *s, int kind)
{
	switch (kind) {
	case P_MEDKIT:
		if (s->medkits >= 3) return 0;
		s->medkits++;
		return 1;
	case P_AMMO:
		if (!(s->owned & ((1u << W_SHOTGUN) | (1u << W_SMG) | (1u << W_RIFLE)))) {
			s->owned |= 1u << W_SMG;
			s->ammo[W_SMG] = wdef[W_SMG].mag;
			s->spare[W_SMG] = 60;
			s->weapon = W_SMG; s->reload = 0; s->swingAnim = 0;
		} else {
			s->spare[W_SHOTGUN] += 12; if (s->spare[W_SHOTGUN] > 30) s->spare[W_SHOTGUN] = 30;
			s->spare[W_SMG] += 60; if (s->spare[W_SMG] > 150) s->spare[W_SMG] = 150;
			s->spare[W_RIFLE] += 36; if (s->spare[W_RIFLE] > 120) s->spare[W_RIFLE] = 120;
		}
		return 1;
	case P_SHOTGUN:
		s->owned |= 1u << W_SHOTGUN;
		s->ammo[W_SHOTGUN] = wdef[W_SHOTGUN].mag;
		s->spare[W_SHOTGUN] += 18; if (s->spare[W_SHOTGUN] > 30) s->spare[W_SHOTGUN] = 30;
		s->weapon = W_SHOTGUN; s->reload = 0; s->swingAnim = 0;
		return 1;
	case P_SMG:
		s->owned |= 1u << W_SMG;
		s->ammo[W_SMG] = wdef[W_SMG].mag;
		s->spare[W_SMG] += 60; if (s->spare[W_SMG] > 150) s->spare[W_SMG] = 150;
		s->weapon = W_SMG; s->reload = 0; s->swingAnim = 0;
		return 1;
	case P_RIFLE:
		s->owned |= 1u << W_RIFLE;
		s->ammo[W_RIFLE] = wdef[W_RIFLE].mag;
		s->spare[W_RIFLE] += 48; if (s->spare[W_RIFLE] > 120) s->spare[W_RIFLE] = 120;
		s->weapon = W_RIFLE; s->reload = 0; s->swingAnim = 0;
		return 1;
	case P_AXE:
		s->owned |= 1u << W_AXE;
		s->weapon = W_AXE; s->reload = 0; s->swingAnim = 0;
		return 1;
	}
	return 0;
}

/* Axe swing: hits every zombie in a wide arc in front. Returns the hit count. */
static int melee_swing(Survivor *p)
{
	int i, hits = 0;
	p->swingAnim = SWING_ANIM;
	p->swingx = p->aimx; p->swingy = p->aimy;
	play_sfx(sfx_swing, sfx_swing_len, 85);
	for (i = 0; i < MAX_Z; i++) {
		Zombie *z = &zb[i];
		int dx, dy, d, dot, r;
		if (!z->active || z->spawnT > 0) continue;
		dx = z->x - p->x; dy = z->y - p->y;
		d = isqrt(dx * dx + dy * dy);
		r = (z->type == Z_BRUTE ? 12 : 6) * FP + 22 * FP;
		if (d > r || d == 0) continue;
		dot = (dx * p->swingx + dy * p->swingy) / d;
		if (dot < 110) continue;
		damage_zombie(i, wdef[W_AXE].dmg, p->swingx, p->swingy, 10, 1);
		hits++;
	}
	if (hits) sfx_lim(sfx_axe, sfx_axe_len, 95, &cdHit, 4);
	return hits;
}

int player_revive_target(void)
{
	Survivor *p = &surv[playerIdx];
	int i, best = -1, bd = 26 * 26 * FP * FP;
	if (p->state != S_UP) return -1;
	for (i = 0; i < N_SURV; i++) {
		int d;
		if (i == playerIdx || surv[i].state != S_DOWN) continue;
		d = dist2_fp(p->x, p->y, surv[i].x, surv[i].y);
		if (d < bd) { bd = d; best = i; }
	}
	return best;
}

void update_player(void)
{
	Survivor *p = &surv[playerIdx];
	int wp, t, mx = 0, my = 0, rv;
	if (p->state == S_DEAD) return;
	if (p->invuln > 0) p->invuln--;
	if (p->flash > 0) p->flash--;
	if (p->healCd > 0) p->healCd--;
	if (p->fireCd > 0) p->fireCd--;

	if (gHeld & KEY_LEFT) mx = -1;
	if (gHeld & KEY_RIGHT) mx = 1;
	if (gHeld & KEY_UP) my = -1;
	if (gHeld & KEY_DOWN) my = 1;

	if (p->state == S_DOWN) {
		/* crawl slowly while waiting for a revive */
		if (mx || my) {
			int ax = mx * 256, ay = my * 256;
			norm256(&ax, &ay);
			p->facex = ax; p->facey = ay;
			p->x += (ax * 7) >> 8; p->y += (ay * 7) >> 8;
			push_out_obstacles(&p->x, &p->y, 6 * FP);
			p->anim++;
		}
		return;
	}

	if (mx || my) {
		int ax = mx * 256, ay = my * 256;
		norm256(&ax, &ay);
		p->facex = ax; p->facey = ay;
		p->x += (ax * char_speed(playerIdx)) >> 8;
		p->y += (ay * char_speed(playerIdx)) >> 8;
		push_out_obstacles(&p->x, &p->y, 6 * FP);
		p->anim++;
	} else p->anim = 0;

	/* med kit channel */
	if (p->healTimer > 0) {
		p->healTimer--;
		if (p->healTimer == 0) {
			int k;
			p->hp = clamp(p->hp + char_heal(playerIdx), 0, p->maxhp);
			p->medkits--;
			play_sfx(sfx_heal, sfx_heal_len, 95);
			for (k = 0; k < 8; k++)
				spawn_fx(p->x + rnd(40) - 20, p->y + rnd(30) - 15, 0, -90 - rnd(50), 16 + rnd(12), RGB(120, 235, 140), 3);
		}
		return;
	}
	if ((gDown & KEY_Y) && p->healCd == 0 && p->medkits > 0 && p->hp < p->maxhp) {
		p->healTimer = 70; p->reload = 0; p->swingAnim = 0; p->healCd = 30;
		play_sfx(sfx_click, sfx_click_len, 80);
		return;
	}

	rv = player_revive_target();
	if (rv >= 0 && (gHeld & KEY_B)) { p->anim = 0; return; }   /* hold B to revive */

	if (gDown & KEY_B) {
		int pi = nearest_pickup(p->x, p->y, 24);
		if (pi >= 0 && apply_pickup(p, pk[pi].kind)) {
			spawn_fx(pk[pi].x, pk[pi].y, 0, -90, 16, COL_WHITE, 3);
			pk[pi].active = 0;
			score += 25;
			play_sfx(sfx_pickup, sfx_pickup_len, 90);
		}
	}
	if (gDown & KEY_X) cycle_weapon(p);

	wp = p->weapon;
	if (p->swingAnim > 0) p->swingAnim--;
	if (p->reload > 0) { p->reload--; if (p->reload == 0) finish_reload(p); }

	/* auto-aim at the nearest zombie; otherwise aim where we walk */
	t = nearest_zombie(p->x, p->y, 170);
	if (t >= 0) {
		p->aimx = zb[t].x - p->x; p->aimy = zb[t].y - p->y;
		norm256(&p->aimx, &p->aimy);
	} else {
		p->aimx = p->facex; p->aimy = p->facey;
	}

	if (wdef[wp].melee) {
		if ((gHeld & KEY_A) && p->fireCd == 0) {
			melee_swing(p);
			p->fireCd = char_rate(playerIdx, wdef[wp].rate);
		}
		return;
	}

	if ((gHeld & KEY_A) && p->fireCd == 0 && p->reload == 0) {
		if (p->ammo[wp] > 0) {
			const WeaponDef *w = &wdef[wp];
			int k;
			for (k = 0; k < w->pellets; k++) {
				int spr = w->spread ? (rnd(w->spread * 2 + 1) - w->spread) : 0;
				int ang = (spr * 182) >> 8;   /* degrees to 0..255 turn units */
				int ax, ay;
				rot_vec(p->aimx, p->aimy, ang, &ax, &ay);
				fire_bullet(p->x + ((ax * 8 * FP) >> 8), p->y + ((ay * 8 * FP) >> 8),
				            ax, ay, w->speed, w->dmg, playerIdx, w->knock);
			}
			p->ammo[wp]--;
			p->fireCd = char_rate(playerIdx, w->rate);
			if (wp == W_SHOTGUN) shake = 4; else if (wp == W_RIFLE) shake = 2; else if (wp == W_PISTOL) shake = 1;
			for (k = 0; k < 3; k++)
				spawn_fx(p->x + ((p->aimx * 11 * FP) >> 8), p->y + ((p->aimy * 11 * FP) >> 8),
				         p->aimx * (1 + rnd(2)) + rnd(160) - 80, p->aimy * (1 + rnd(2)) + rnd(160) - 80,
				         5, RGB(255, 224, 110), 2);
			if (wp == W_PISTOL) sfx_lim(sfx_pistol, sfx_pistol_len, 90, &cdGun, 2);
			else if (wp == W_SHOTGUN) sfx_lim(sfx_shotgun, sfx_shotgun_len, 95, &cdGun, 4);
			else if (wp == W_RIFLE) sfx_lim(sfx_rifle, sfx_rifle_len, 92, &cdGun, 3);
			else sfx_lim(sfx_smg, sfx_smg_len, 80, &cdGun, 2);
		} else {
			start_reload(p);
		}
	}
	if (p->ammo[wp] == 0 && p->reload == 0 && p->fireCd == 0) start_reload(p);
}

void update_ai(int i)
{
	Survivor *s = &surv[i];
	int t, d;
	if (s->state != S_UP) return;
	if (s->invuln > 0) s->invuln--;
	if (s->flash > 0) s->flash--;
	if (s->fireCd > 0) s->fireCd--;
	if (s->healCd > 0) s->healCd--;

	/* rescue a downed teammate first */
	if (s->resc >= 0) {
		Survivor *v = &surv[s->resc];
		if (v->state != S_DOWN) {
			s->resc = -1;
		} else {
			s->aimx = v->x - s->x; s->aimy = v->y - s->y; norm256(&s->aimx, &s->aimy);
			d = dist_fp(s->x, s->y, v->x, v->y);
			if (d > 14 * FP) {
				s->facex = s->aimx; s->facey = s->aimy;
				move_ai(s, s->aimx, s->aimy, 17);
				s->anim++;
			} else s->anim = 0;
			return;
		}
	}

	/* med kit channel */
	if (s->healTimer > 0) {
		s->healTimer--; s->anim = 0;
		if (s->healTimer == 0) {
			s->hp = clamp(s->hp + char_heal(i), 0, s->maxhp);
			s->medkits--;
			spawn_fx(s->x, s->y, 0, -90, 18, RGB(120, 235, 140), 3);
		}
		return;
	}
	if (s->hp <= s->maxhp * 42 / 100 && s->medkits > 0 && s->healCd == 0) {
		s->healTimer = 84; s->healCd = 180; s->anim = 0;
		return;
	}

	t = nearest_zombie(s->x, s->y, 150);
	if (t >= 0) {
		Zombie *z = &zb[t];
		int ax, ay;
		s->aimx = z->x - s->x; s->aimy = z->y - s->y; norm256(&s->aimx, &s->aimy);
		s->facex = s->aimx; s->facey = s->aimy;
		d = dist_fp(s->x, s->y, z->x, z->y);
		if (d > 58 * FP) {
			move_ai(s, s->aimx, s->aimy, 17);
			s->anim++;
		} else s->anim = 0;
		if (s->fireCd <= 0 && has_los(s->x, s->y, z->x, z->y)) {
			rot_vec(s->aimx, s->aimy, rnd(9) - 4, &ax, &ay);
			fire_bullet(s->x, s->y, ax, ay, 8, 13, i, 2);
			s->fireCd = char_rate(i, 15);
			sfx_lim(sfx_smg, sfx_smg_len, 42, &cdGun, 5);
		}
		return;
	}

	/* follow the player in formation */
	{
		static const short form[3][2] = { { -28, -16 }, { 28, -6 }, { -4, 24 } };
		int tx = surv[playerIdx].x + form[s->ord % 3][0] * FP;
		int ty = surv[playerIdx].y + form[s->ord % 3][1] * FP;
		int dx = tx - s->x, dy = ty - s->y;
		d = isqrt(dx * dx + dy * dy);
		if (d > 10 * FP) {
			int ax = dx, ay = dy;
			norm256(&ax, &ay);
			s->facex = ax; s->facey = ay;
			move_ai(s, ax, ay, 17);
			s->anim++;
		} else s->anim = 0;
	}
}

/* ------------------------------------------------------------- zombies AI --- */
void update_zombies(void)
{
	int i, j;
	for (i = 0; i < MAX_Z; i++) {
		Zombie *z = &zb[i];
		int ti, d, dx, dy, ax, ay, r;
		if (!z->active) continue;
		if (z->hurt > 0) z->hurt--;
		if (z->atkCd > 0) z->atkCd--;
		z->anim++;
		if (z->spawnT > 0) { z->spawnT--; continue; }

		z->x += z->kx; z->y += z->ky;
		z->kx = (z->kx * 13) / 16; z->ky = (z->ky * 13) / 16;
		r = (z->type == Z_BRUTE ? 11 : 6) * FP;

		ti = -1; d = 0x3fffffff;
		for (j = 0; j < N_SURV; j++) {
			int dj;
			if (surv[j].state != S_UP) continue;
			dj = dist2_fp(z->x, z->y, surv[j].x, surv[j].y);
			if (dj < d) { d = dj; ti = j; }
		}
		if (ti < 0) { push_out_obstacles(&z->x, &z->y, r); continue; }
		dx = surv[ti].x - z->x; dy = surv[ti].y - z->y;
		d = isqrt(dx * dx + dy * dy);
		if (d < 1) d = 1;
		ax = dx * 256 / d; ay = dy * 256 / d;
		z->facex = ax; z->facey = ay;
		if (d < r + 9 * FP + (z->type == Z_BRUTE ? 4 * FP : 0)) {
			if (z->atkCd == 0) {
				z->atkCd = z->type == Z_BRUTE ? 58 : (z->type == Z_RUNNER ? 32 : 42);
				hurt_survivor(ti, z->dmg);
			}
		} else {
			int sp = z->speed, sdx, sdy, sd = z->sideDir ? z->sideDir : ((i & 1) ? -1 : 1);
			if (steer_dir(z->x, z->y, ax, ay, r / FP, &sdx, &sdy, &sd)) {
				z->sideDir = sd;
				z->x += (sdx * sp) >> 8;
				z->y += (sdy * sp) >> 8;
				push_out_obstacles(&z->x, &z->y, r);
			}
		}
	}
}

void separate_zombies(void)
{
	int i, j;
	for (i = 0; i < MAX_Z; i++) {
		Zombie *a = &zb[i];
		if (!a->active || a->spawnT > 0) continue;
		for (j = i + 1; j < MAX_Z; j++) {
			Zombie *b = &zb[j];
			int dx, dy, d2, ra, rb, mn, d, push;
			if (!b->active || b->spawnT > 0) continue;
			dx = b->x - a->x; dy = b->y - a->y;
			ra = a->type == Z_BRUTE ? 11 : 6; rb = b->type == Z_BRUTE ? 11 : 6;
			mn = (ra + rb) * FP;
			d2 = dx * dx + dy * dy;
			if (d2 >= mn * mn) continue;
			if (d2 == 0) { dx = (i & 1) ? 1 : -1; dy = 1; d2 = 2; }
			d = isqrt(d2); if (d < 1) d = 1;
			push = (mn - d) / 2;
			a->x -= dx * push / d; a->y -= dy * push / d;
			b->x += dx * push / d; b->y += dy * push / d;
		}
	}
	for (i = 0; i < MAX_Z; i++) {
		Zombie *z = &zb[i];
		if (!z->active || z->spawnT > 0) continue;
		push_out_obstacles(&z->x, &z->y, (z->type == Z_BRUTE ? 11 : 6) * FP);
	}
}

void separate_survivors(void)
{
	int i, j;
	for (i = 0; i < N_SURV; i++) {
		Survivor *a = &surv[i];
		if (a->state != S_UP) continue;
		for (j = i + 1; j < N_SURV; j++) {
			Survivor *b = &surv[j];
			int dx, dy, d2, d, push;
			if (b->state != S_UP) continue;
			dx = b->x - a->x; dy = b->y - a->y;
			d2 = dx * dx + dy * dy;
			if (d2 >= 14 * 14 * FP * FP) continue;
			if (d2 == 0) { dx = 64; dy = 0; d2 = 4096; }
			d = isqrt(d2); if (d < 1) d = 1;
			push = (14 * FP - d) / 2;
			if (i != playerIdx) { a->x -= dx * push / d; a->y -= dy * push / d; }
			if (j != playerIdx) { b->x += dx * push / d; b->y += dy * push / d; }
		}
	}
}

void update_bullets(void)
{
	int i, s;
	for (i = 0; i < MAX_B; i++) {
		Bullet *b = &bl[i];
		if (!b->active) continue;
		for (s = 0; s < 2 && b->active; s++) {
			int k;
			b->x += b->vx / 2; b->y += b->vy / 2;
			if (b->x < 15 * FP || b->y < 15 * FP || b->x > (WORLD_W - 15) * FP ||
			    b->y > (WORLD_H - 15) * FP || is_obstacle_px(b->x / FP, b->y / FP)) {
				spawn_fx(b->x, b->y, 0, 0, 4, RGB(220, 220, 200), 2);
				b->active = 0;
				break;
			}
			for (k = 0; k < MAX_Z; k++) {
				Zombie *z = &zb[k];
				int rr, dx, dy;
				if (!z->active) continue;
				rr = (z->type == Z_BRUTE ? 11 : 6) * FP;
				dx = b->x - z->x; dy = b->y - z->y;
				if (dx * dx + dy * dy <= rr * rr) {
					int ax = b->vx, ay = b->vy;
					norm256(&ax, &ay);
					damage_zombie(k, b->dmg, ax, ay, b->knock, 0);
					b->active = 0;
					break;
				}
			}
		}
		if (b->active && --b->life <= 0) b->active = 0;
	}
}

/* ---------------------------------------------------------------- revives --- */
void update_revive(void)
{
	int i, j, rescuer[N_SURV];
	Survivor *p = &surv[playerIdx];

	for (i = 0; i < N_SURV; i++) rescuer[i] = -1;
	for (i = 0; i < N_SURV; i++) {
		int best = -1, bd = 190 * FP;
		if (surv[i].state != S_DOWN) continue;
		for (j = 0; j < N_SURV; j++) {
			int d;
			if (j == playerIdx || surv[j].state != S_UP) continue;
			d = dist_fp(surv[j].x, surv[j].y, surv[i].x, surv[i].y);
			if (d < bd) { bd = d; best = j; }
		}
		rescuer[i] = best;
	}
	for (j = 0; j < N_SURV; j++) surv[j].resc = -1;
	for (i = 0; i < N_SURV; i++) if (rescuer[i] >= 0) surv[rescuer[i]].resc = i;

	for (i = 0; i < N_SURV; i++) {
		Survivor *v = &surv[i];
		int rev = 0;
		if (v->state != S_DOWN) continue;
		if (p->state == S_UP && (gHeld & KEY_B) && p->healTimer == 0 &&
		    dist2_fp(p->x, p->y, v->x, v->y) <= 26 * 26 * FP * FP) rev = 1;
		for (j = 0; j < N_SURV; j++) {
			Survivor *r = &surv[j];
			if (j == playerIdx || r->state != S_UP || r->resc != i || r->healTimer > 0) continue;
			if (dist2_fp(r->x, r->y, v->x, v->y) <= 20 * 20 * FP * FP) rev = 1;
		}
		if (rev) {
			v->revProg++;
			if (v->revProg >= REVIVE_NEED) revive_survivor(i);
		} else if (v->revProg > 0) {
			v->revProg -= 2;
			if (v->revProg < 0) v->revProg = 0;
		}
	}
}

/* ------------------------------------------------------------------ waves --- */
static void start_wave(void)
{
	char b[40], *d;
	wave++;
	waveState = WS_ACTIVE;
	quota = 10 + wave * 6;
	if (quota > 64) quota = 64;
	spawned = 0;
	spawnTimer = 24;
	spawnInterval = 46 - wave * 2;
	if (spawnInterval < 9) spawnInterval = 9;
	hpMul = 256 + (wave - 1 < 16 ? wave - 1 : 16) * 18;
	spdMul = 256 + (wave - 1 < 12 ? wave - 1 : 12) * 10;
	supplyTimer = 15 * 60;
	d = b; put_str2(&d, "WAVE "); put_num2(&d, wave, 1); put_str2(&d, " INCOMING"); *d = 0;
	set_banner(b, wave >= 4 ? "BRUTES AND RUNNERS AHEAD" : (wave >= 2 ? "RUNNERS IN THE HORDE" : "HERE THEY COME"), 110);
	play_sfx(sfx_wave, sfx_wave_len, 95);
}

static void wave_cleared(void)
{
	char b[40], *d;
	int bonus = 250 * wave;
	score += bonus;
	waveCleared = wave;
	waveState = WS_BREAK;
	breakTimer = 5 * 60;
	d = b; put_str2(&d, "WAVE "); put_num2(&d, wave, 1); put_str2(&d, " CLEAR  +"); put_num2(&d, bonus, 1); *d = 0;
	set_banner(b, "SUPPLIES DROPPED - GRAB THEM", 150);
	play_sfx(sfx_clear, sfx_clear_len, 95);
	drop_supplies();
}

void update_waves(void)
{
	if (waveState == WS_BREAK) {
		if (--breakTimer <= 0) start_wave();
		return;
	}
	if (spawned < quota) {
		if (--spawnTimer <= 0) {
			int n = 1, k;
			if (rnd(100) < 25 + wave * 3) n++;
			if (wave >= 6 && rnd(100) < 20) n++;
			for (k = 0; k < n && spawned < quota; k++) {
				if (count_active_zombies() >= MAX_Z - 3) break;
				if (spawn_zombie(pick_zombie_type())) spawned++;
			}
			spawnTimer = spawnInterval - rnd(8);
			if (spawnTimer < 4) spawnTimer = 4;
		}
	} else if (count_active_zombies() == 0) {
		wave_cleared();
		return;
	}
	if (--supplyTimer <= 0) {
		supplyTimer = 15 * 60;
		if (count_pickups() < 5) spawn_random_pickup();
	}
	if (count_active_zombies() > 0 && rnd(150) == 0)
		sfx_lim(sfx_groan, sfx_groan_len, 45, &cdGroan, 60);
}

void tick_timers(void)
{
	if (bannerTimer > 0) bannerTimer--;
	if (bannerTimer2 > 0) bannerTimer2--;
	if (cdHit > 0) cdHit--;
	if (cdGun > 0) cdGun--;
	if (cdHurt > 0) cdHurt--;
	if (cdZdie > 0) cdZdie--;
	if (cdGroan > 0) cdGroan--;
	if (cdStep > 0) cdStep--;
	if (shake > 0) shake--;
	if (goArrowT > 0) goArrowT--;
}

/* --------------------------------------------------------------- new run --- */
void start_run(void)
{
	static const short off[3][2] = { { -30, -14 }, { 30, -14 }, { 0, 26 } };
	int i, k = 0;
	playerIdx = selChar;
	entSeed = 0x51ED + selMap * 977 + selChar * 131 + frameCount * 17;
	bg_build(selMap);
	for (i = 0; i < MAX_Z; i++) zb[i].active = 0;
	for (i = 0; i < MAX_B; i++) bl[i].active = 0;
	for (i = 0; i < MAX_PICK; i++) pk[i].active = 0;
	for (i = 0; i < MAX_FX; i++) fx[i].active = 0;
	for (i = 0; i < N_SURV; i++) {
		Survivor *s = &surv[i];
		*s = (Survivor){0};
		s->maxhp = char_maxhp(i);
		s->hp = s->maxhp;
		s->state = S_UP;
		s->weapon = W_PISTOL;
		s->owned = 1u << W_PISTOL;
		s->ammo[W_PISTOL] = wdef[W_PISTOL].mag;
		s->spare[W_PISTOL] = 999;
		s->medkits = i == 0 ? 2 : 1;
		s->facex = 256; s->facey = 0; s->aimx = 256; s->aimy = 0;
		s->resc = -1;
		if (i == playerIdx) {
			s->ord = 0;
			s->x = maps[selMap].px * FP;
			s->y = maps[selMap].py * FP;
		} else {
			s->ord = k;
			s->x = (maps[selMap].px + off[k % 3][0]) * FP;
			s->y = (maps[selMap].py + off[k % 3][1]) * FP;
			k++;
		}
		push_out_obstacles(&s->x, &s->y, 6 * FP);
	}
	wave = 0; waveCleared = 0; waveState = WS_BREAK; breakTimer = 3 * 60 + 30;
	quota = 0; spawned = 0; spawnTimer = 0; spawnInterval = 40;
	hpMul = 256; spdMul = 256; supplyTimer = 15 * 60;
	score = 0; kills = 0; stageFrames = 0; shake = 0; overDelay = 0; resultDelay = 0;
	cdHit = cdGun = cdHurt = cdZdie = cdGroan = cdStep = 0;
	viewX = 0; viewY = 0;
	set_banner("GET READY", "HOLD B NEAR A FRIEND TO REVIVE", 150);
	drop_supplies();
	music_stop();
}
