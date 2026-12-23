/* screens.c - title, survivor select, map select, result and their bottom screens. */
#include "game.h"

static char rank_of(int sc)
{
	if (sc >= 30000) return 'S';
	if (sc >= 15000) return 'A';
	if (sc >= 6000) return 'B';
	if (sc >= 2000) return 'C';
	return 'D';
}

static void put_map_preview(u16 *fb, int mx, int my, int mw, int mh, int m)
{
	const MapDef *md = &maps[m];
	const Obst *o;
	u16 top[13];
	int i, x, y;
	for (i = 0; i < 13; i++) top[i] = 0;
	top[O_CAR] = RGB(190, 70, 60); top[O_BARRIER] = RGB(200, 120, 40); top[O_CRATE] = RGB(150, 104, 60);
	top[O_FENCE] = RGB(120, 90, 56); top[O_HAY] = RGB(220, 190, 84); top[O_BARN] = RGB(160, 50, 44);
	top[O_TRUCK] = RGB(96, 130, 160); top[O_TROUGH] = RGB(80, 140, 180); top[O_KIOSK] = RGB(70, 120, 134);
	top[O_PLANTER] = RGB(66, 140, 70); top[O_BENCH] = RGB(160, 116, 66); top[O_FOUNTAIN] = RGB(90, 160, 210);

	for (y = 0; y < mh; y++) {
		for (x = 0; x < mw; x++) {
			int wx = x * WORLD_W / mw, wy = y * WORLD_H / mh;
			u16 c = md->bg;
			if (m == 0) {
				if (wy < 48 || wy > WORLD_H - 48) c = RGB(98, 98, 106);
				else if (((wx + 9) % 34) < 18 && (wx < 190 || wx > 260) && wy > 163 && wy < 172) c = RGB(214, 178, 58);
				else if (wx >= 196 && wx <= 246 && ((wy % 20) < 10) && wy > 52 && wy < WORLD_H - 52) c = RGB(206, 206, 206);
			} else if (m == 1) {
				if ((wx >= 200 && wx < 258) || (wy >= 214 && wy < 254)) c = RGB(108, 88, 58);
			} else {
				if (((wx / 16 + wy / 16) & 1)) c = md->fg;
				if (wy < 24 || wy > WORLD_H - 24) c = RGB(56, 112, 132);
			}
			if (wx < 14 || wy < 14 || wx >= WORLD_W - 14 || wy >= WORLD_H - 14) c = RGB(16, 16, 24);
			gfx_pixel(fb, mx + x, my + y, c);
		}
	}
	o = md->obst;
	while (o->w) {
		int x0 = mx + o->x * mw / WORLD_W, y0 = my + o->y * mh / WORLD_H;
		int w = o->w * mw / WORLD_W, h = o->h * mh / WORLD_H;
		if (w < 2) w = 2;
		if (h < 2) h = 2;
		gfx_rect(fb, x0, y0, w, h, top[o->kind] ? top[o->kind] : COL_WHITE);
		o++;
	}
	/* pips for the squad spawn and a few zombie entry points */
	gfx_rect(fb, mx + md->px * mw / WORLD_W - 1, my + md->py * mh / WORLD_H - 1, 3, 3, RGB(90, 215, 250));
	gfx_rect(fb, mx + 2, my + 1, 2, 2, RGB(240, 70, 60));
	gfx_rect(fb, mx + mw - 4, my + 1, 2, 2, RGB(240, 70, 60));
	gfx_rect(fb, mx + 2, my + mh - 3, 2, 2, RGB(240, 70, 60));
	gfx_rect(fb, mx + mw - 4, my + mh - 3, 2, 2, RGB(240, 70, 60));
	(void)i;
}

/* ------------------------------------------------------------------ title --- */
void render_title(u16 *fb)
{
	static const short sky[][4] = {
		{ 0, 112, 30, 52 }, { 26, 98, 24, 66 }, { 48, 118, 34, 46 }, { 80, 92, 22, 72 },
		{ 100, 110, 30, 54 }, { 128, 100, 20, 64 }, { 146, 120, 36, 44 }, { 180, 96, 24, 68 },
		{ 202, 112, 28, 52 }, { 228, 102, 30, 62 }
	};
	int i, k, x;
	gfx_clear(fb, RGB(8, 8, 18));
	/* sky bands */
	gfx_rect(fb, 0, 0, 256, 40, RGB(10, 10, 24));
	gfx_rect(fb, 0, 40, 256, 40, RGB(16, 12, 30));
	gfx_rect(fb, 0, 80, 256, 40, RGB(26, 16, 34));
	gfx_rect(fb, 0, 120, 256, 46, RGB(40, 20, 36));
	/* blood-red moon */
	gfx_circle(fb, 19, 27, 11, RGB(232, 120, 70));
	gfx_circle(fb, 16, 25, 2, RGB(200, 96, 60));
	gfx_circle(fb, 23, 31, 2, RGB(200, 96, 60));
	gfx_circle(fb, 22, 22, 1, RGB(200, 96, 60));
	/* skyline */
	for (i = 0; i < 10; i++) {
		gfx_rect(fb, sky[i][0], sky[i][1], sky[i][2], sky[i][3], RGB(14, 12, 26));
		for (k = 0; k < 5; k++) {
			int wx = sky[i][0] + 4 + (k % 3) * 7, wy = sky[i][1] + 6 + (k / 3) * 12;
			if (wx < sky[i][0] + sky[i][2] - 4 && wy < sky[i][1] + sky[i][3] - 6 && ((i + k) & 1))
				gfx_rect(fb, wx, wy, 3, 4, RGB(190, 150, 60));
		}
	}
	/* street */
	gfx_rect(fb, 0, 160, 256, 32, RGB(24, 22, 32));
	gfx_hline(fb, 0, 160, 256, RGB(96, 50, 56));
	for (x = 10; x < 250; x += 36) gfx_rect(fb, x, 184, 18, 3, RGB(150, 124, 48));

	/* shambling zombies in the street */
	for (k = 0; k < 5; k++) {
		int zx = 250 - ((frameCount * (1 + (k & 1)) + k * 67) % 330);
		int zt = k == 4 ? Z_BRUTE : (k == 2 ? Z_RUNNER : Z_WALKER);
		draw_zombie_sprite(fb, zx, 172 + (k & 1) * 5, zt, -256, 0, frameCount + k * 11, 0, 0);
	}
	/* the squad lined up */
	for (k = 0; k < 4; k++) {
		draw_survivor_sprite(fb, 44 + k * 30 + ((frameCount >> 5) & 1), 148 + (k & 1) * 2, k, 256, 30,
		                     (frameCount >> 3) + k * 6, 1, 0, k == 1 ? W_SHOTGUN : (k == 2 ? W_RIFLE : W_PISTOL), k == 0);
	}

	/* logo */
	gfx_text_center(fb, 18, "ROT SQUAD", RGB(40, 8, 10), 4);
	gfx_text_center(fb, 16, "ROT SQUAD", RGB(236, 72, 58), 4);
	gfx_hline(fb, 34, 51, 188, RGB(230, 180, 60));
	gfx_text_center(fb, 54, "SURVIVE THE SWARM", RGB(228, 228, 236), 1);
	gfx_text_center(fb, 66, "FOUR SURVIVORS. ONE NIGHT. NO MERCY.", RGB(150, 160, 180), 1);
	if ((frameCount >> 5) & 1) {
		gfx_rect(fb, 56, 118, 144, 13, RGB(12, 10, 20));
		gfx_frame(fb, 56, 118, 144, 13, RGB(230, 180, 60));
		gfx_text_center(fb, 121, "PRESS START OR TAP", RGB(255, 214, 80), 1);
	}
}

void draw_sub_title(u16 *fb)
{
	int y = 8;
	gfx_clear(fb, RGB(12, 12, 20));
	gfx_rect(fb, 0, 0, 256, 20, RGB(24, 22, 36));
	gfx_text_center(fb, 6, "ROT SQUAD - HOW TO PLAY", RGB(255, 214, 80), 1);
	gfx_text(fb, 8, y += 16, "D-PAD: MOVE (AUTO-AIM AT NEAREST ZOMBIE)", RGB(214, 220, 232), 1);
	gfx_text(fb, 8, y += 11, "A: SHOOT / AXE SWING", RGB(214, 220, 232), 1);
	gfx_text(fb, 8, y += 11, "B: PICK UP / HOLD NEAR FRIEND TO REVIVE", RGB(214, 220, 232), 1);
	gfx_text(fb, 8, y += 11, "X: SWAP WEAPON (PISTOL SHOTGUN SMG RIFLE AXE)", RGB(214, 220, 232), 1);
	gfx_text(fb, 8, y += 11, "Y: USE MED KIT", RGB(214, 220, 232), 1);
	gfx_text(fb, 8, y += 11, "START: PAUSE", RGB(214, 220, 232), 1);
	gfx_hline(fb, 8, y += 10, 240, RGB(60, 64, 88));
	gfx_text(fb, 8, y += 6, "FRIENDS GO DOWN, NOT OUT. HELP THEM UP.", RGB(255, 170, 90), 1);
	gfx_text(fb, 8, y += 11, "WAVES GROW BIGGER AND FASTER EACH TIME.", RGB(170, 190, 210), 1);
	gfx_text(fb, 8, y += 11, "HOW LONG CAN YOU LAST?", RGB(170, 190, 210), 1);
	gfx_text(fb, 8, y += 11, "TOUCH: TAP BUTTONS ON THIS SCREEN IN GAME", RGB(150, 160, 180), 1);
	gfx_text_center(fb, 180, "A: START    SELECT A SURVIVOR NEXT", RGB(120, 200, 240), 1);
}

/* ---------------------------------------------------------- survivor select --- */
void render_charsel(u16 *fb)
{
	int i;
	gfx_clear(fb, RGB(14, 14, 24));
	gfx_text_center(fb, 6, "CHOOSE SURVIVOR", RGB(255, 214, 80), 2);
	gfx_text_center(fb, 24, "THE OTHER THREE WATCH YOUR BACK", RGB(150, 160, 180), 1);
	for (i = 0; i < N_SURV; i++) {
		int x = 8 + i * 62, y = 36, w = 56, h = 124;
		int sel = i == selChar;
		int bob = sel ? ((frameCount >> 4) & 1) : 0;
		gfx_rect(fb, x, y, w, h, sel ? RGB(40, 40, 66) : RGB(24, 24, 38));
		gfx_frame(fb, x, y, w, h, sel ? ((frameCount & 16) ? RGB(255, 214, 80) : RGB(255, 236, 140)) : RGB(60, 62, 86));
		if (sel) gfx_frame(fb, x + 1, y + 1, w - 2, h - 2, RGB(255, 214, 80));
		gfx_text(fb, x + (w - gfx_text_width(char_name[i], 1)) / 2, y + 5, char_name[i], sel ? COL_WHITE : RGB(200, 205, 220), 1);
		draw_survivor_sprite(fb, x + w / 2, y + 46 - bob, i, 150, 200, 0, 2, 0, -1, sel);
		gfx_text(fb, x + (w - gfx_text_width(char_role[i], 1)) / 2, y + 74, char_role[i], sel ? RGB(255, 214, 80) : RGB(150, 160, 180), 1);
		gfx_text(fb, x + (w - gfx_text_width(char_perk1[i], 1)) / 2, y + 88, char_perk1[i], RGB(214, 220, 232), 1);
		gfx_text(fb, x + (w - gfx_text_width(char_perk2[i], 1)) / 2, y + 97, char_perk2[i], RGB(170, 180, 200), 1);
		if (sel) gfx_text(fb, x + (w - gfx_text_width("YOU", 1)) / 2, y + 110, "YOU", RGB(90, 215, 250), 1);
	}
	gfx_text_center(fb, 172, "LEFT / RIGHT: CHOOSE   A: NEXT   B: BACK", RGB(190, 200, 215), 1);
}

void draw_sub_charsel(u16 *fb)
{
	int i = selChar;
	gfx_clear(fb, RGB(12, 12, 20));
	gfx_rect(fb, 0, 0, 256, 22, char_trim[i]);
	gfx_text(fb, 8, 7, char_name[i], COL_WHITE, 1);
	gfx_text(fb, 50, 7, char_role[i], RGB(255, 224, 150), 1);
	{
		char buf[12], *d;
		int w;
		d = buf; put_str2(&d, "SURVIVOR "); put_num2(&d, i + 1, 1); put_str2(&d, " OF 4"); *d = 0;
		w = gfx_text_width(buf, 1);
		gfx_text(fb, 248 - w, 7, buf, RGB(220, 220, 230), 1);
	}
	gfx_rect(fb, 8, 30, 240, 46, RGB(24, 24, 38));
	gfx_frame(fb, 8, 30, 240, 46, RGB(60, 62, 86));
	gfx_text(fb, 16, 36, "PERK:", RGB(255, 214, 80), 1);
	gfx_text(fb, 56, 36, char_perk1[i], COL_WHITE, 1);
	gfx_text(fb, 56, 48, char_perk2[i], RGB(190, 200, 215), 1);
	gfx_text(fb, 16, 62, "STARTS WITH A MED KIT AND PISTOL", RGB(150, 160, 180), 1);
	gfx_text(fb, 12, 90, "YOU LEAD THE SQUAD. YOUR THREE FRIENDS", RGB(214, 220, 232), 1);
	gfx_text(fb, 12, 102, "FIGHT BESIDE YOU AND PULL YOU UP WHEN", RGB(214, 220, 232), 1);
	gfx_text(fb, 12, 114, "YOU GO DOWN. DO THE SAME FOR THEM.", RGB(214, 220, 232), 1);
	gfx_text(fb, 12, 136, "MARA: MEDICAL TRAINING", RGB(198, 110, 100), 1);
	gfx_text(fb, 12, 147, "DEX:  QUICK HANDS", RGB(110, 150, 220), 1);
	gfx_text(fb, 12, 158, "IVY:  FAST LEGS", RGB(90, 200, 184), 1);
	gfx_text(fb, 12, 169, "TATE: TOUGH AS NAILS", RGB(226, 176, 90), 1);
	gfx_text_center(fb, 181, "A: CONFIRM    B: BACK", RGB(120, 200, 240), 1);
}

/* --------------------------------------------------------------- map select --- */
void render_mapsel(u16 *fb)
{
	int i;
	gfx_clear(fb, RGB(14, 14, 24));
	gfx_text_center(fb, 6, "CHOOSE MAP", RGB(255, 214, 80), 2);
	for (i = 0; i < 3; i++) {
		int x = 8 + i * 82, y = 30, w = 76, h = 82;
		int sel = i == selMap;
		gfx_rect(fb, x, y, w, h, RGB(22, 22, 36));
		gfx_frame(fb, x, y, w, h, sel ? ((frameCount & 16) ? RGB(255, 214, 80) : RGB(255, 236, 140)) : RGB(60, 62, 86));
		if (sel) gfx_frame(fb, x + 1, y + 1, w - 2, h - 2, RGB(255, 214, 80));
		put_map_preview(fb, x + 5, y + 5, w - 10, h - 10, i);
		gfx_frame(fb, x + 4, y + 4, w - 8, h - 8, RGB(10, 10, 16));
		gfx_text(fb, x + (w - gfx_text_width(map_name[i], 1)) / 2, y + h + 5, map_name[i],
		         sel ? COL_WHITE : RGB(170, 176, 194), 1);
		if (sel) {
			int cx = x + w / 2;
			gfx_rect(fb, cx - 3, y + h - 14, 7, 2, RGB(255, 214, 80));
			gfx_rect(fb, cx - 1, y + h - 13, 3, 3, RGB(255, 214, 80));
		}
	}
	/* map facts */
	{
		gfx_rect(fb, 8, 134, 240, 30, RGB(22, 22, 36));
		gfx_frame(fb, 8, 134, 240, 30, RGB(60, 64, 88));
		gfx_text_center(fb, 138, map_desc[selMap], RGB(255, 214, 80), 1);
		gfx_text_center(fb, 150, "CITY STREET    FARM    SHOPPING MALL", RGB(150, 160, 180), 1);
	}
	gfx_text_center(fb, 174, "LEFT / RIGHT: CHOOSE  A: START  B: BACK", RGB(190, 200, 215), 1);
}

void draw_sub_mapsel(u16 *fb)
{
	int i = selMap;
	gfx_clear(fb, RGB(12, 12, 20));
	gfx_rect(fb, 0, 0, 256, 24, RGB(24, 22, 36));
	gfx_text(fb, 8, 8, map_name[i], RGB(255, 214, 80), 1);
	gfx_text(fb, 248 - gfx_text_width(map_desc[i], 1), 8, map_desc[i], RGB(190, 200, 215), 1);
	gfx_text(fb, 10, 34, "ENDLESS WAVES. EVERY WAVE IS BIGGER,", RGB(214, 220, 232), 1);
	gfx_text(fb, 10, 45, "FASTER AND TOUGHER THAN THE LAST.", RGB(214, 220, 232), 1);
	gfx_text(fb, 10, 62, "ZOMBIES:", RGB(255, 170, 90), 1);
	gfx_text(fb, 10, 73, "WALKERS - MANY, SLOW, STURDY", RGB(190, 200, 215), 1);
	gfx_text(fb, 10, 84, "SPRINTERS - FAST AND WEAK (WAVE 2+)", RGB(190, 200, 215), 1);
	gfx_text(fb, 10, 95, "HULKS - HUGE AND BRUTAL (WAVE 4+)", RGB(190, 200, 215), 1);
	gfx_text(fb, 10, 112, "SUPPLY DROPS:", RGB(255, 170, 90), 1);
	gfx_text(fb, 10, 123, "MED KITS, AMMO, SHOTGUN, SMG, RIFLE, AXE", RGB(190, 200, 215), 1);
	gfx_text(fb, 10, 140, "HOLD B BY A DOWNED FRIEND TO REVIVE THEM.", RGB(214, 220, 232), 1);
	gfx_text(fb, 10, 151, "IF EVERYONE GOES DOWN, THE RUN IS OVER.", RGB(214, 220, 232), 1);
	gfx_text(fb, 10, 163, "AUTO-AIM LOCKS ONTO THE NEAREST ZOMBIE.", RGB(150, 160, 180), 1);
	gfx_text_center(fb, 180, "A: START THE RUN    B: BACK", RGB(120, 200, 240), 1);
}

/* ----------------------------------------------------------------- result --- */
void render_result(u16 *fb)
{
	char buf[48], *d, tb[8];
	int y;
	gfx_clear(fb, RGB(22, 10, 14));
	gfx_rect(fb, 0, 0, 256, 28, RGB(36, 10, 12));
	gfx_rect(fb, 0, 164, 256, 28, RGB(36, 10, 12));
	gfx_text_center(fb, 14, "OVERRUN", RGB(60, 12, 12), 3);
	gfx_text_center(fb, 12, "OVERRUN", RGB(240, 78, 62), 3);
	gfx_text_center(fb, 38, "THE HORDE TOOK THE BLOCK", RGB(200, 180, 180), 1);

	gfx_rect(fb, 30, 52, 196, 100, RGB(30, 22, 28));
	gfx_frame(fb, 30, 52, 196, 100, RGB(150, 60, 56));
	y = 60;
	gfx_text(fb, 42, y, "TIME SURVIVED", RGB(170, 160, 170), 1);
	fmt_time(tb, stageFrames);
	gfx_text(fb, 214 - gfx_text_width(tb, 1), y, tb, COL_WHITE, 1);
	y += 13;
	gfx_text(fb, 42, y, "WAVES CLEARED", RGB(170, 160, 170), 1);
	d = buf; put_num2(&d, waveCleared, 1); *d = 0;
	gfx_text(fb, 214 - gfx_text_width(buf, 1), y, buf, COL_WHITE, 1);
	y += 13;
	gfx_text(fb, 42, y, "ZOMBIES KILLED", RGB(170, 160, 170), 1);
	d = buf; put_num2(&d, kills, 1); *d = 0;
	gfx_text(fb, 214 - gfx_text_width(buf, 1), y, buf, COL_WHITE, 1);
	y += 13;
	gfx_text(fb, 42, y, "SCORE", RGB(170, 160, 170), 1);
	d = buf; put_num2(&d, score, 1); *d = 0;
	gfx_text(fb, 214 - gfx_text_width(buf, 1), y, buf, RGB(255, 214, 80), 1);
	y += 18;
	d = buf; put_str2(&d, "RANK "); *d++ = rank_of(score); *d = 0;
	gfx_text_center(fb, y, buf, RGB(120, 220, 250), 2);

	if (resultDelay > 20 && ((frameCount >> 5) & 1))
		gfx_text_center(fb, 164, "A: RETRY   B: CHANGE MAP   START: TITLE", COL_WHITE, 1);
	gfx_text_center(fb, 178, "THANKS FOR PLAYING ROT SQUAD", RGB(170, 160, 170), 1);
}

void draw_sub_result(u16 *fb)
{
	char buf[48], *d;
	gfx_clear(fb, RGB(12, 12, 20));
	gfx_rect(fb, 0, 0, 256, 22, RGB(24, 22, 36));
	gfx_text(fb, 8, 6, "RUN REPORT", RGB(255, 214, 80), 1);
	d = buf; put_str2(&d, "MAP: "); put_str2(&d, map_name[selMap]); *d = 0;
	gfx_text(fb, 248 - gfx_text_width(buf, 1), 6, buf, RGB(170, 190, 210), 1);
	gfx_text(fb, 12, 36, "SQUAD", RGB(255, 170, 90), 1);
	{
		int i;
		for (i = 0; i < N_SURV; i++) {
			Survivor *s = &surv[i];
			int y = 48 + i * 12;
			gfx_text(fb, 12, y, char_name[i], COL_WHITE, 1);
			d = buf; put_str2(&d, s->state == S_DEAD ? "DEAD" : (s->state == S_DOWN ? "DOWN" : "ALIVE")); *d = 0;
			gfx_text(fb, 52, y, buf, s->state == S_UP ? RGB(110, 235, 130) : RGB(255, 110, 90), 1);
			d = buf; put_str2(&d, i == playerIdx ? "YOU" : "AI"); *d = 0;
			gfx_text(fb, 96, y, buf, RGB(140, 150, 170), 1);
			d = buf; put_str2(&d, "MED "); put_num2(&d, s->medkits, 1); *d = 0;
			gfx_text(fb, 126, y, buf, RGB(200, 170, 170), 1);
		}
	}
	gfx_hline(fb, 8, 102, 240, RGB(60, 64, 88));
	gfx_text(fb, 12, 110, "TIPS FOR A LONGER RUN", RGB(255, 214, 80), 1);
	gfx_text(fb, 12, 124, "STAY NEAR YOUR TEAM SO THEY REVIVE YOU.", RGB(214, 220, 232), 1);
	gfx_text(fb, 12, 136, "HOLD B NEAR A DOWNED FRIEND TO REVIVE.", RGB(214, 220, 232), 1);
	gfx_text(fb, 12, 148, "KEEP AN AXE OR SHOTGUN FOR HULKS.", RGB(214, 220, 232), 1);
	gfx_text(fb, 12, 160, "GRAB SUPPLY DROPS DURING EVERY BREAK.", RGB(214, 220, 232), 1);
	gfx_text_center(fb, 179, "A: RETRY    B: CHANGE MAP    START: TITLE", RGB(120, 200, 240), 1);
}
