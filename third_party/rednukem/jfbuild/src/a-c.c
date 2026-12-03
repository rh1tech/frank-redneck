// A.ASM replacement using C
// Mainly by Ken Silverman, with things melded with my port by
// Jonathon Fowler (jf@jonof.id.au)
//
// "Build Engine & Tools" Copyright (c) 1993-1997 Ken Silverman
// Ken Silverman's official web site: "http://www.advsys.net/ken"
// See the included license file "BUILDLIC.TXT" for license info.

#include "a.h"

#ifdef USING_A_C

#include "compat.h"

int krecip(int num);	// from engine.c
#ifdef FRANK_BOARD
// frank-duke: engine.c's krecipasm inline here: slopevlin called krecip for
// every pixel (1% of a frame in the call alone)
extern int reciptable[2048];
static inline int frank_krecip(int i)
{
	float f = (float)i; i = *(int *)&f;
	return((reciptable[(i>>12)&2047]>>(((i-0x3f800000)>>23)&31))^(i>>31));
}
#define krecip frank_krecip
#endif

#define BITSOFPRECISION 3
#define BITSOFPRECISIONPOW 8

extern int asm1, asm2, asm4, fpuasm, globalx3, globaly3;
extern intptr_t asm3;
#ifndef FRANK_BOARD
extern void *reciptable;
#endif

#if defined(FRANK_BOARD) && defined(FRANK_RSPLIT)
/* frank-redneck: the span functions below run on core 0 as they are only
   until core 1 takes over (frank_rq_*, the end of this file) */
#define hlineasm4 frank_sync_hlineasm4
#define slopevlin frank_sync_slopevlin
#define vlineasm1 frank_sync_vlineasm1
#define mvlineasm1 frank_sync_mvlineasm1
#define tvlineasm1 frank_sync_tvlineasm1
#define mhline frank_sync_mhline
#define thline frank_sync_thline
#define spritevline frank_sync_spritevline
#define mspritevline frank_sync_mspritevline
#define tspritevline frank_sync_tspritevline
#define drawslab frank_sync_drawslab
#define stretchhline frank_sync_stretchhline
#endif
static int bpl, transmode = 0;
static int glogx, glogy, gbxinc, gbyinc, gpinc;
static unsigned char *gbuf, *gpal, *ghlinepal, *gtrans;

	//Global variable functions
void setvlinebpl(int dabpl) { bpl = dabpl; }
void fixtransluscence(void *datransoff) { gtrans = (unsigned char *)datransoff; }
void settransnormal(void) { transmode = 0; }
void settransreverse(void) { transmode = 1; }


	//Ceiling/floor horizontal line functions
#if defined(FRANK_REDNECK) && defined(FRANK_BOARD)
/* frank-redneck: a floor or ceiling texture that is not in memory (a bus
   fault on the board, a stray read elsewhere): logged, drawn from zeros */
#include <stdio.h>
extern short globalpicnum;
static unsigned char frank_hline_dummy[1 << 16];
void sethlinesizes(int logx, int logy, void *bufplc)
{
	const uintptr_t a = (uintptr_t)bufplc;
	const int ok = logx + logy <= 22 && ((a >= 0x10000000u && a < 0x10800000u) ||
		(a >= 0x11000000u && a < 0x11800000u) || (a >= 0x20000000u && a < 0x20082000u));
	glogx = logx; glogy = logy; gbuf = (unsigned char *)bufplc;
	if (!ok) {
		static int last = -1;
		if (globalpicnum != last) {
			last = globalpicnum;
			printf("hline: tile %d at %p, log %d %d\n", globalpicnum, bufplc, logx, logy);
		}
		gbuf = frank_hline_dummy;
		glogx = glogy = 8;
	}
}
#else
void sethlinesizes(int logx, int logy, void *bufplc)
	{ glogx = logx; glogy = logy; gbuf = (unsigned char *)bufplc; }
#endif
void setpalookupaddress(void *paladdr) { ghlinepal = (unsigned char *)paladdr; }
void setuphlineasm4(int bxinc, int byinc) { gbxinc = bxinc; gbyinc = byinc; }
// frank-blood: the inner loops keep their state in locals. A store through a
// char pointer may alias any global, so the compiler otherwise reloads every
// global it reads after each pixel. Same results, pixel for pixel.
void hlineasm4(int cnt, int skiploadincs, int paloffs, unsigned int by, unsigned int bx, void *p)
{
	const unsigned char *palptr = &ghlinepal[paloffs];
	const unsigned char *buf = gbuf;
	unsigned char *pp = (unsigned char *)p;
	const int sx = 32-glogx, ly = glogy, sy = 32-glogy;
	if (!skiploadincs) { gbxinc = asm1; gbyinc = asm2; }
	const unsigned int xinc = gbxinc, yinc = gbyinc;
	for(;cnt>=0;cnt--)
	{
		*pp = palptr[buf[((bx>>sx)<<ly)+(by>>sy)]];
		bx -= xinc;
		by -= yinc;
		pp--;
	}
}


	//Sloped ceiling/floor vertical line functions
void setupslopevlin(int logylogx, void *bufplc, int pinc)
{
	glogx = (logylogx&255); glogy = (logylogx>>8);
	gbuf = (unsigned char *)bufplc; gpinc = pinc;
}
void slopevlin(void *p, int i, void *slopaloffs, int cnt, int bx, int by)
{
	intptr_t *slopalptr;
	int bz, bzinc;
	unsigned int u, v;
	unsigned char *pp;

	bz = (int)asm3; bzinc = (asm1>>3);
	slopalptr = (intptr_t *)slopaloffs;
	pp = (unsigned char *)p;
	for(;cnt>0;cnt--)
	{
		i = krecip(bz>>6); bz += bzinc;
		u = bx+globalx3*i;
		v = by+globaly3*i;
		*pp = *(unsigned char *)(slopalptr[0]+gbuf[((u>>(32-glogx))<<glogy)+(v>>(32-glogy))]);
		slopalptr--;
		pp += gpinc;
	}
}


	//Wall,face sprite/wall sprite vertical line functions
void setupvlineasm(int neglogy) { glogy = neglogy; }
void vlineasm1(int vinc, void *paloffs, int cnt, unsigned int vplc, void *bufplc, void *p)
{
	const unsigned char *buf = (const unsigned char *)bufplc;
	const unsigned char *pal = (const unsigned char *)paloffs;
	unsigned char *pp = (unsigned char *)p;
	const int sh = glogy, stride = bpl;

	gbuf = (unsigned char *)bufplc;
	gpal = (unsigned char *)paloffs;
	for(;cnt>=3;cnt-=4)
	{
		pp[0] = pal[buf[vplc>>sh]]; vplc += vinc;
		pp[stride] = pal[buf[vplc>>sh]]; vplc += vinc;
		pp[2*stride] = pal[buf[vplc>>sh]]; vplc += vinc;
		pp[3*stride] = pal[buf[vplc>>sh]]; vplc += vinc;
		pp += 4*stride;
	}
	for(;cnt>=0;cnt--)
	{
		*pp = pal[buf[vplc>>sh]];
		pp += stride;
		vplc += vinc;
	}
}

void setupmvlineasm(int neglogy) { glogy = neglogy; }
void mvlineasm1(int vinc, void *paloffs, int cnt, unsigned int vplc, void *bufplc, void *p)
{
	const unsigned char *buf = (const unsigned char *)bufplc;
	const unsigned char *pal = (const unsigned char *)paloffs;
	unsigned char ch, *pp = (unsigned char *)p;
	const int sh = glogy, stride = bpl;

	gbuf = (unsigned char *)bufplc;
	gpal = (unsigned char *)paloffs;
	for(;cnt>=0;cnt--)
	{
		ch = buf[vplc>>sh]; if (ch != 255) *pp = pal[ch];
		pp += stride;
		vplc += vinc;
	}
}

void setuptvlineasm(int neglogy) { glogy = neglogy; }
void tvlineasm1(int vinc, void *paloffs, int cnt, unsigned int vplc, void *bufplc, void *p)
{
	unsigned char ch, *pp;

	gbuf = (unsigned char *)bufplc;
	gpal = (unsigned char *)paloffs;
	pp = (unsigned char *)p;
	if (transmode)
	{
		for(;cnt>=0;cnt--)
		{
			ch = gbuf[vplc>>glogy];
			if (ch != 255) *pp = gtrans[(*pp)+(gpal[ch]<<8)];
			pp += bpl;
			vplc += vinc;
		}
	}
	else
	{
		for(;cnt>=0;cnt--)
		{
			ch = gbuf[vplc>>glogy];
			if (ch != 255) *pp = gtrans[((*pp)<<8)+gpal[ch]];
			pp += bpl;
			vplc += vinc;
		}
	}
}

	//Floor sprite horizontal line functions
void msethlineshift(int logx, int logy) { glogx = logx; glogy = logy; }
void mhline(void *bufplc, unsigned int bx, int cntup16, int junk, unsigned int by, void *p)
{
	unsigned char ch, *pp;
	(void)junk;

	gbuf = (unsigned char *)bufplc;
	gpal = (unsigned char *)asm3;
	pp = (unsigned char *)p;
	for(cntup16>>=16;cntup16>0;cntup16--)
	{
		ch = gbuf[((bx>>(32-glogx))<<glogy)+(by>>(32-glogy))];
		if (ch != 255) *pp = gpal[ch];
		bx += asm1;
		by += asm2;
		pp++;
	}
}

void tsethlineshift(int logx, int logy) { glogx = logx; glogy = logy; }
void thline(void *bufplc, unsigned int bx, int cntup16, int junk, unsigned int by, void *p)
{
	unsigned char ch, *pp;
	(void)junk;

	gbuf = (unsigned char *)bufplc;
	gpal = (unsigned char *)asm3;
	pp = (unsigned char *)p;
	if (transmode)
	{
		for(cntup16>>=16;cntup16>0;cntup16--)
		{
			ch = gbuf[((bx>>(32-glogx))<<glogy)+(by>>(32-glogy))];
			if (ch != 255) *pp = gtrans[(*pp)+(gpal[ch]<<8)];
			bx += asm1;
			by += asm2;
			pp++;
		}
	}
	else
	{
		for(cntup16>>=16;cntup16>0;cntup16--)
		{
			ch = gbuf[((bx>>(32-glogx))<<glogy)+(by>>(32-glogy))];
			if (ch != 255) *pp = gtrans[((*pp)<<8)+gpal[ch]];
			bx += asm1;
			by += asm2;
			pp++;
		}
	}
}


	//Rotatesprite vertical line functions
void setupspritevline(void *paloffs, int bxinc, int byinc, int ysiz)
{
	gpal = (unsigned char *)paloffs;
	gbxinc = bxinc;
	gbyinc = byinc;
	glogy = ysiz;
}
void spritevline(int bx, int by, int cnt, void *bufplc, void *p)
{
	const unsigned char *buf = (const unsigned char *)bufplc, *pal = gpal;
	unsigned char *pp = (unsigned char *)p;
	const int ysiz = glogy, xinc = gbxinc, yinc = gbyinc, stride = bpl;

	gbuf = (unsigned char *)bufplc;
	for(;cnt>1;cnt--)
	{
		*pp = pal[buf[(bx>>16)*ysiz+(by>>16)]];
		bx += xinc;
		by += yinc;
		pp += stride;
	}
}

	//Rotatesprite vertical line functions
void msetupspritevline(void *paloffs, int bxinc, int byinc, int ysiz)
{
	gpal = (unsigned char *)paloffs;
	gbxinc = bxinc;
	gbyinc = byinc;
	glogy = ysiz;
}
void mspritevline(int bx, int by, int cnt, void *bufplc, void *p)
{
	const unsigned char *buf = (const unsigned char *)bufplc, *pal = gpal;
	unsigned char ch, *pp = (unsigned char *)p;
	const int ysiz = glogy, xinc = gbxinc, yinc = gbyinc, stride = bpl;

	gbuf = (unsigned char *)bufplc;
	for(;cnt>1;cnt--)
	{
		ch = buf[(bx>>16)*ysiz+(by>>16)];
		if (ch != 255) *pp = pal[ch];
		bx += xinc;
		by += yinc;
		pp += stride;
	}
}

void tsetupspritevline(void *paloffs, int bxinc, int byinc, int ysiz)
{
	gpal = (unsigned char *)paloffs;
	gbxinc = bxinc;
	gbyinc = byinc;
	glogy = ysiz;
}
void tspritevline(int bx, int by, int cnt, void *bufplc, void *p)
{
	unsigned char ch, *pp;

	gbuf = (unsigned char *)bufplc;
	pp = (unsigned char *)p;
	if (transmode)
	{
		for(;cnt>1;cnt--)
		{
			ch = gbuf[(bx>>16)*glogy+(by>>16)];
			if (ch != 255) *pp = gtrans[(*pp)+(gpal[ch]<<8)];
			bx += gbxinc;
			by += gbyinc;
			pp += bpl;
		}
	}
	else
	{
		for(;cnt>1;cnt--)
		{
			ch = gbuf[(bx>>16)*glogy+(by>>16)];
			if (ch != 255) *pp = gtrans[((*pp)<<8)+gpal[ch]];
			bx += gbxinc;
			by += gbyinc;
			pp += bpl;
		}
	}
}

void setupdrawslab (int dabpl, void *pal)
	{ bpl = dabpl; gpal = (unsigned char *)pal; }

void drawslab (int dx, int v, int dy, int vi, void *vptr, void *p)
{
	int x;
	unsigned char *pp, *vpptr;
	
	pp = (unsigned char *)p;
	vpptr = (unsigned char *)vptr;
	while (dy > 0)
	{
		for(x=0;x<dx;x++) *(pp+x) = gpal[(int)(*(vpptr+(v>>16)))];
		pp += bpl; v += vi; dy--;
	}
}

void stretchhline (void *p0, int u, int cnt, int uinc, void *rptr, void *p)
{
	unsigned char *pp, *rpptr, *np;
	(void)p0;

	rpptr = (unsigned char *)rptr;
	pp = (unsigned char *)p;
	np = (unsigned char *)((intptr_t)p-(cnt<<2));
	do
	{
		pp--;
		*pp = *(rpptr+(u>>16)); u -= uinc;
	} while (pp > np);
}


void mmxoverlay() { }

#if defined(FRANK_BOARD) && defined(FRANK_RSPLIT)
#undef hlineasm4
#undef slopevlin
#undef vlineasm1
#undef mvlineasm1
#undef tvlineasm1
#undef mhline
#undef thline
#undef spritevline
#undef mspritevline
#undef tspritevline
#undef drawslab
#undef stretchhline

/* frank-redneck: the spans drawn by core 1. Core 0 (the engine) keeps all
 * the geometry and puts each span into a ring with what it needs (the
 * setup globals copied in); core 1 draws them in order between its video
 * and sound work (frank_rq_service). In order, so what one span reads (a
 * translucent pixel, a tile drawn to before) is as core 0 left it. Core 0
 * waits for the ring to empty (frank_rq_flush) before it touches pixels
 * itself, swaps the frame, changes the render target or lets the cache
 * reuse a tile's memory. Sloped spans read a table core 0 rewrites a column
 * at a time: they run on core 0 after a flush. */
#include "hardware/sync.h"
#include "pico/time.h"

enum { RQ_HLINE4 = 1, RQ_VLINE1, RQ_MVLINE1, RQ_TVLINE1, RQ_MHLINE, RQ_THLINE,
	RQ_SPRV, RQ_MSPRV, RQ_TSPRV, RQ_SLAB };
typedef struct {
	unsigned char op, mode;
	short pad;
	int cnt;
	unsigned int a, b;
	int inc1, inc2;
	const unsigned char *buf, *pal;
	unsigned char *p;
	int sh1, sh2, stride;
} frank_rq_job;

#define RQ_SIZE 512	/* jobs, a power of two: 24 KB of SRAM */
frank_rq_job frank_rq[RQ_SIZE];
static volatile unsigned frank_rq_head, frank_rq_tail;
volatile int frank_rq_on;	/* core 1 has started taking jobs */
volatile int frank_rq_enable = 1;	/* the console's `rsplit 0`: core 0 draws its spans itself (A/B) */
volatile unsigned frank_rq_waits;	/* bench: times core 0 found the ring full */

/* Both cores take jobs from the tail under a hardware spinlock, each with a
 * copy (the slot is free again once taken). Core 0 takes one only when the
 * ring is full, and only a solid span (a wall or a floor: in drawrooms no
 * two of them share a pixel) while core 1 is not drawing a masked or
 * translucent one: those keep their order. */
static spin_lock_t *rq_lock;
static volatile int rq_c1_kind;	/* core 1: 0 idle, 1 a solid span, 2 any other */

static inline int rq_solid(int op) { return op == RQ_HLINE4 || op == RQ_VLINE1; }

static void rq_run(const frank_rq_job *j);

static void rq_steal(void)
{
	frank_rq_job job;
	const uint32_t save = spin_lock_blocking(rq_lock);
	const unsigned t = frank_rq_tail;
	if (t == frank_rq_head || !rq_solid(frank_rq[t].op) || rq_c1_kind == 2) {
		spin_unlock(rq_lock, save);
		return;
	}
	job = frank_rq[t];
	frank_rq_tail = (t + 1) & (RQ_SIZE - 1);
	spin_unlock(rq_lock, save);
	rq_run(&job);
}

static inline frank_rq_job *rq_slot(void)
{
	const unsigned h = frank_rq_head;
	if (((h + 1) & (RQ_SIZE - 1)) == frank_rq_tail) {
		frank_rq_waits++;
		while (((h + 1) & (RQ_SIZE - 1)) == frank_rq_tail) rq_steal();
	}
	return &frank_rq[h];
}
static inline void rq_push(void)
{
	__dmb();
	frank_rq_head = (frank_rq_head + 1) & (RQ_SIZE - 1);
}

void frank_rq_flush(void)
{
	while (frank_rq_tail != frank_rq_head || rq_c1_kind) {
		if (frank_rq_tail != frank_rq_head) rq_steal();
	}
	__dmb();
}

static void __not_in_flash_func(rq_run)(const frank_rq_job *j)
{
	int cnt = j->cnt;
	unsigned int a = j->a, b = j->b;
	const unsigned char *buf = j->buf, *pal = j->pal;
	unsigned char *pp = j->p, ch;
	const int stride = j->stride;
	switch (j->op) {
	case RQ_HLINE4: {
		const int sx = 32 - j->sh1, ly = j->sh2, sy = 32 - j->sh2;
		const unsigned int xinc = (unsigned)j->inc1, yinc = (unsigned)j->inc2;
		for (; cnt >= 0; cnt--) {	/* b: bx, a: by */
			*pp = pal[buf[((b >> sx) << ly) + (a >> sy)]];
			b -= xinc; a -= yinc; pp--;
		}
		break; }
	case RQ_VLINE1: {
		const int sh = j->sh2; const unsigned int vinc = (unsigned)j->inc1;
		for (; cnt >= 3; cnt -= 4) {
			pp[0] = pal[buf[a >> sh]]; a += vinc;
			pp[stride] = pal[buf[a >> sh]]; a += vinc;
			pp[2*stride] = pal[buf[a >> sh]]; a += vinc;
			pp[3*stride] = pal[buf[a >> sh]]; a += vinc;
			pp += 4*stride;
		}
		for (; cnt >= 0; cnt--) { *pp = pal[buf[a >> sh]]; pp += stride; a += vinc; }
		break; }
	case RQ_MVLINE1: {
		const int sh = j->sh2; const unsigned int vinc = (unsigned)j->inc1;
		for (; cnt >= 0; cnt--) { ch = buf[a >> sh]; if (ch != 255) *pp = pal[ch]; pp += stride; a += vinc; }
		break; }
	case RQ_TVLINE1: {
		const int sh = j->sh2; const unsigned int vinc = (unsigned)j->inc1;
		const unsigned char *tr = gtrans;
		if (j->mode) for (; cnt >= 0; cnt--) { ch = buf[a >> sh]; if (ch != 255) *pp = tr[(*pp) + (pal[ch] << 8)]; pp += stride; a += vinc; }
		else for (; cnt >= 0; cnt--) { ch = buf[a >> sh]; if (ch != 255) *pp = tr[((*pp) << 8) + pal[ch]]; pp += stride; a += vinc; }
		break; }
	case RQ_MHLINE: case RQ_THLINE: {
		const int sx = 32 - j->sh1, ly = j->sh2, sy = 32 - j->sh2;
		const unsigned int xinc = (unsigned)j->inc1, yinc = (unsigned)j->inc2;
		const unsigned char *tr = gtrans;
		if (j->op == RQ_MHLINE) {
			for (; cnt > 0; cnt--) { ch = buf[((a >> sx) << ly) + (b >> sy)]; if (ch != 255) *pp = pal[ch]; a += xinc; b += yinc; pp++; }
		} else if (j->mode) {
			for (; cnt > 0; cnt--) { ch = buf[((a >> sx) << ly) + (b >> sy)]; if (ch != 255) *pp = tr[(*pp) + (pal[ch] << 8)]; a += xinc; b += yinc; pp++; }
		} else {
			for (; cnt > 0; cnt--) { ch = buf[((a >> sx) << ly) + (b >> sy)]; if (ch != 255) *pp = tr[((*pp) << 8) + pal[ch]]; a += xinc; b += yinc; pp++; }
		}
		break; }
	case RQ_SPRV: case RQ_MSPRV: case RQ_TSPRV: {
		const int ysiz = j->sh2, xinc = j->inc1, yinc = j->inc2;
		int bx = (int)a, by = (int)b;
		const unsigned char *tr = gtrans;
		if (j->op == RQ_SPRV) {
			for (; cnt > 1; cnt--) { *pp = pal[buf[(bx >> 16) * ysiz + (by >> 16)]]; bx += xinc; by += yinc; pp += stride; }
		} else if (j->op == RQ_MSPRV) {
			for (; cnt > 1; cnt--) { ch = buf[(bx >> 16) * ysiz + (by >> 16)]; if (ch != 255) *pp = pal[ch]; bx += xinc; by += yinc; pp += stride; }
		} else if (j->mode) {
			for (; cnt > 1; cnt--) { ch = buf[(bx >> 16) * ysiz + (by >> 16)]; if (ch != 255) *pp = tr[(*pp) + (pal[ch] << 8)]; bx += xinc; by += yinc; pp += stride; }
		} else {
			for (; cnt > 1; cnt--) { ch = buf[(bx >> 16) * ysiz + (by >> 16)]; if (ch != 255) *pp = tr[((*pp) << 8) + pal[ch]]; bx += xinc; by += yinc; pp += stride; }
		}
		break; }
	case RQ_SLAB: {
		int dy = j->sh1, x; const int vi = j->inc1;
		while (dy > 0) { for (x = 0; x < cnt; x++) pp[x] = pal[buf[a >> 16]]; pp += stride; a += vi; dy--; }
		break; }
	}
}

/* core 1, between its video and sound work: a few spans, then back */
bool __not_in_flash_func(frank_rq_service)(void)
{
	frank_rq_job job;
	if (!rq_lock) rq_lock = spin_lock_instance(spin_lock_claim_unused(true));
	if (frank_rq_tail == frank_rq_head) { frank_rq_on = frank_rq_enable; return false; }
	for (int n = 0; n < 12; n++) {
		const uint32_t save = spin_lock_blocking(rq_lock);
		const unsigned t = frank_rq_tail;
		if (t == frank_rq_head) { spin_unlock(rq_lock, save); break; }
		job = frank_rq[t];
		rq_c1_kind = rq_solid(job.op) ? 1 : 2;
		frank_rq_tail = (t + 1) & (RQ_SIZE - 1);
		spin_unlock(rq_lock, save);
		rq_run(&job);
		__dmb();
		rq_c1_kind = 0;
	}
	return true;
}

void hlineasm4(int cnt, int skiploadincs, int paloffs, unsigned int by, unsigned int bx, void *p)
{
	if (!skiploadincs) { gbxinc = asm1; gbyinc = asm2; }
	if (!frank_rq_on) { frank_sync_hlineasm4(cnt, 1, paloffs, by, bx, p); return; }
	frank_rq_job *j = rq_slot();
	j->op = RQ_HLINE4; j->cnt = cnt; j->a = by; j->b = bx; j->inc1 = gbxinc; j->inc2 = gbyinc;
	j->buf = gbuf; j->pal = &ghlinepal[paloffs]; j->p = (unsigned char *)p; j->sh1 = glogx; j->sh2 = glogy;
	rq_push();
}

void slopevlin(void *p, int i, void *slopaloffs, int cnt, int bx, int by)
{
	if (frank_rq_on) frank_rq_flush();
	frank_sync_slopevlin(p, i, slopaloffs, cnt, bx, by);
}

static inline void rq_vline(int op, int vinc, void *paloffs, int cnt, unsigned int vplc, void *bufplc, void *p)
{
	gbuf = (unsigned char *)bufplc;
	gpal = (unsigned char *)paloffs;
	frank_rq_job *j = rq_slot();
	j->op = op; j->mode = transmode; j->cnt = cnt; j->a = vplc; j->inc1 = vinc;
	j->buf = (const unsigned char *)bufplc; j->pal = (const unsigned char *)paloffs; j->p = (unsigned char *)p;
	j->sh2 = glogy; j->stride = bpl;
	rq_push();
}
void vlineasm1(int vinc, void *paloffs, int cnt, unsigned int vplc, void *bufplc, void *p)
{
	if (!frank_rq_on) { frank_sync_vlineasm1(vinc, paloffs, cnt, vplc, bufplc, p); return; }
	rq_vline(RQ_VLINE1, vinc, paloffs, cnt, vplc, bufplc, p);
}
void mvlineasm1(int vinc, void *paloffs, int cnt, unsigned int vplc, void *bufplc, void *p)
{
	if (!frank_rq_on) { frank_sync_mvlineasm1(vinc, paloffs, cnt, vplc, bufplc, p); return; }
	rq_vline(RQ_MVLINE1, vinc, paloffs, cnt, vplc, bufplc, p);
}
void tvlineasm1(int vinc, void *paloffs, int cnt, unsigned int vplc, void *bufplc, void *p)
{
	if (!frank_rq_on) { frank_sync_tvlineasm1(vinc, paloffs, cnt, vplc, bufplc, p); return; }
	rq_vline(RQ_TVLINE1, vinc, paloffs, cnt, vplc, bufplc, p);
}

static inline void rq_hline(int op, void *bufplc, unsigned int bx, int cntup16, unsigned int by, void *p)
{
	gbuf = (unsigned char *)bufplc;
	gpal = (unsigned char *)asm3;
	frank_rq_job *j = rq_slot();
	j->op = op; j->mode = transmode; j->cnt = cntup16 >> 16; j->a = bx; j->b = by; j->inc1 = asm1; j->inc2 = asm2;
	j->buf = (const unsigned char *)bufplc; j->pal = (const unsigned char *)asm3; j->p = (unsigned char *)p;
	j->sh1 = glogx; j->sh2 = glogy;
	rq_push();
}
void mhline(void *bufplc, unsigned int bx, int cntup16, int junk, unsigned int by, void *p)
{
	if (!frank_rq_on) { frank_sync_mhline(bufplc, bx, cntup16, junk, by, p); return; }
	rq_hline(RQ_MHLINE, bufplc, bx, cntup16, by, p);
}
void thline(void *bufplc, unsigned int bx, int cntup16, int junk, unsigned int by, void *p)
{
	if (!frank_rq_on) { frank_sync_thline(bufplc, bx, cntup16, junk, by, p); return; }
	rq_hline(RQ_THLINE, bufplc, bx, cntup16, by, p);
}

static inline void rq_sprv(int op, int bx, int by, int cnt, void *bufplc, void *p)
{
	gbuf = (unsigned char *)bufplc;
	frank_rq_job *j = rq_slot();
	j->op = op; j->mode = transmode; j->cnt = cnt; j->a = (unsigned)bx; j->b = (unsigned)by; j->inc1 = gbxinc; j->inc2 = gbyinc;
	j->buf = (const unsigned char *)bufplc; j->pal = gpal; j->p = (unsigned char *)p; j->sh2 = glogy; j->stride = bpl;
	rq_push();
}
void spritevline(int bx, int by, int cnt, void *bufplc, void *p)
{
	if (!frank_rq_on) { frank_sync_spritevline(bx, by, cnt, bufplc, p); return; }
	rq_sprv(RQ_SPRV, bx, by, cnt, bufplc, p);
}
void mspritevline(int bx, int by, int cnt, void *bufplc, void *p)
{
	if (!frank_rq_on) { frank_sync_mspritevline(bx, by, cnt, bufplc, p); return; }
	rq_sprv(RQ_MSPRV, bx, by, cnt, bufplc, p);
}
void tspritevline(int bx, int by, int cnt, void *bufplc, void *p)
{
	if (!frank_rq_on) { frank_sync_tspritevline(bx, by, cnt, bufplc, p); return; }
	rq_sprv(RQ_TSPRV, bx, by, cnt, bufplc, p);
}

void drawslab(int dx, int v, int dy, int vi, void *vptr, void *p)
{
	if (!frank_rq_on) { frank_sync_drawslab(dx, v, dy, vi, vptr, p); return; }
	frank_rq_job *j = rq_slot();
	j->op = RQ_SLAB; j->cnt = dx; j->a = (unsigned)v; j->sh1 = dy; j->inc1 = vi;
	j->buf = (const unsigned char *)vptr; j->pal = gpal; j->p = (unsigned char *)p; j->stride = bpl;
	rq_push();
}

void stretchhline(void *p0, int u, int cnt, int uinc, void *rptr, void *p)
{
	if (frank_rq_on) frank_rq_flush();
	frank_sync_stretchhline(p0, u, cnt, uinc, rptr, p);
}
#endif

#endif

#ifdef __AMIGA__
static int bpl;
static unsigned char *gpal;

void setupdrawslab (int dabpl, void *pal)
	{ bpl = dabpl; gpal = (unsigned char *)pal; }

void drawslab(REG(d0,int dx), REG(d1, unsigned int v), REG(d2, unsigned short dy), REG(d3, int vi), REG(a0, void *vptr), REG(a1, void *p))
{
	short int x;
	unsigned char *pp, *vpptr;
	int stride;

	pp = (unsigned char *)p;
	vpptr = (unsigned char *)vptr;
	stride = bpl - dx;
	switch (dx)
	{
		case 1:
			while (dy > 0)
			{
				*pp++ = gpal[(int)(*(vpptr+(v>>16)))];
				pp += stride;
				v += vi;
				dy--;
			}
			break;
		case 2:
			while (dy > 0)
			{
				unsigned char col = gpal[(int)(*(vpptr+(v>>16)))];
				*pp++ = col;
				*pp++ = col;
				pp += stride;
				v += vi;
				dy--;
			}
			break;
		case 3:
			while (dy > 0)
			{
				unsigned char col = gpal[(int)(*(vpptr+(v>>16)))];
				*pp++ = col;
				*pp++ = col;
				*pp++ = col;
				pp += stride;
				v += vi;
				dy--;
			}
			break;
		case 4:
			while (dy > 0)
			{
				unsigned char col = gpal[(int)(*(vpptr+(v>>16)))];
				*pp++ = col;
				*pp++ = col;
				*pp++ = col;
				*pp++ = col;
				pp += stride;
				v += vi;
				dy--;
			}
			break;
		case 5:
			while (dy > 0)
			{
				unsigned char col = gpal[(int)(*(vpptr+(v>>16)))];
				*pp++ = col;
				*pp++ = col;
				*pp++ = col;
				*pp++ = col;
				*pp++ = col;
				pp += stride;
				v += vi;
				dy--;
			}
			break;
		case 6:
			while (dy > 0)
			{
				unsigned char col = gpal[(int)(*(vpptr+(v>>16)))];
				*pp++ = col;
				*pp++ = col;
				*pp++ = col;
				*pp++ = col;
				*pp++ = col;
				*pp++ = col;
				pp += stride;
				v += vi;
				dy--;
			}
			break;
		case 7:
			while (dy > 0)
			{
				unsigned char col = gpal[(int)(*(vpptr+(v>>16)))];
				*pp++ = col;
				*pp++ = col;
				*pp++ = col;
				*pp++ = col;
				*pp++ = col;
				*pp++ = col;
				*pp++ = col;
				pp += stride;
				v += vi;
				dy--;
			}
			break;
		case 8:
			while (dy > 0)
			{
				unsigned char col = gpal[(int)(*(vpptr+(v>>16)))];
				*pp++ = col;
				*pp++ = col;
				*pp++ = col;
				*pp++ = col;
				*pp++ = col;
				*pp++ = col;
				*pp++ = col;
				*pp++ = col;
				pp += stride;
				v += vi;
				dy--;
			}
			break;
		case 9:
			while (dy > 0)
			{
				unsigned char col = gpal[(int)(*(vpptr+(v>>16)))];
				*pp++ = col;
				*pp++ = col;
				*pp++ = col;
				*pp++ = col;
				*pp++ = col;
				*pp++ = col;
				*pp++ = col;
				*pp++ = col;
				*pp++ = col;
				pp += stride;
				v += vi;
				dy--;
			}
			break;
		case 10:
			while (dy > 0)
			{
				unsigned char col = gpal[(int)(*(vpptr+(v>>16)))];
				*pp++ = col;
				*pp++ = col;
				*pp++ = col;
				*pp++ = col;
				*pp++ = col;
				*pp++ = col;
				*pp++ = col;
				*pp++ = col;
				*pp++ = col;
				*pp++ = col;
				pp += stride;
				v += vi;
				dy--;
			}
			break;
		case 11:
			while (dy > 0)
			{
				unsigned char col = gpal[(int)(*(vpptr+(v>>16)))];
				*pp++ = col;
				*pp++ = col;
				*pp++ = col;
				*pp++ = col;
				*pp++ = col;
				*pp++ = col;
				*pp++ = col;
				*pp++ = col;
				*pp++ = col;
				*pp++ = col;
				*pp++ = col;
				pp += stride;
				v += vi;
				dy--;
			}
			break;
		case 12:
			while (dy > 0)
			{
				unsigned char col = gpal[(int)(*(vpptr+(v>>16)))];
				*pp++ = col;
				*pp++ = col;
				*pp++ = col;
				*pp++ = col;
				*pp++ = col;
				*pp++ = col;
				*pp++ = col;
				*pp++ = col;
				*pp++ = col;
				*pp++ = col;
				*pp++ = col;
				*pp++ = col;
				pp += stride;
				v += vi;
				dy--;
			}
			break;
		case 13:
			while (dy > 0)
			{
				unsigned char col = gpal[(int)(*(vpptr+(v>>16)))];
				*pp++ = col;
				*pp++ = col;
				*pp++ = col;
				*pp++ = col;
				*pp++ = col;
				*pp++ = col;
				*pp++ = col;
				*pp++ = col;
				*pp++ = col;
				*pp++ = col;
				*pp++ = col;
				*pp++ = col;
				*pp++ = col;
				pp += stride;
				v += vi;
				dy--;
			}
			break;
		case 14:
			while (dy > 0)
			{
				unsigned char col = gpal[(int)(*(vpptr+(v>>16)))];
				*pp++ = col;
				*pp++ = col;
				*pp++ = col;
				*pp++ = col;
				*pp++ = col;
				*pp++ = col;
				*pp++ = col;
				*pp++ = col;
				*pp++ = col;
				*pp++ = col;
				*pp++ = col;
				*pp++ = col;
				*pp++ = col;
				*pp++ = col;
				pp += stride;
				v += vi;
				dy--;
			}
			break;
		case 15:
			while (dy > 0)
			{
				unsigned char col = gpal[(int)(*(vpptr+(v>>16)))];
				*pp++ = col;
				*pp++ = col;
				*pp++ = col;
				*pp++ = col;
				*pp++ = col;
				*pp++ = col;
				*pp++ = col;
				*pp++ = col;
				*pp++ = col;
				*pp++ = col;
				*pp++ = col;
				*pp++ = col;
				*pp++ = col;
				*pp++ = col;
				*pp++ = col;
				pp += stride;
				v += vi;
				dy--;
			}
			break;
		case 16:
			while (dy > 0)
			{
				unsigned char col = gpal[(int)(*(vpptr+(v>>16)))];
				*pp++ = col;
				*pp++ = col;
				*pp++ = col;
				*pp++ = col;
				*pp++ = col;
				*pp++ = col;
				*pp++ = col;
				*pp++ = col;
				*pp++ = col;
				*pp++ = col;
				*pp++ = col;
				*pp++ = col;
				*pp++ = col;
				*pp++ = col;
				*pp++ = col;
				*pp++ = col;
				pp += stride;
				v += vi;
				dy--;
			}
			break;
		default:
			while (dy > 0)
			{
				unsigned char col = gpal[(int)(*(vpptr+(v>>16)))];
				for(x=0;x<dx;x++)
					*pp++ = col;
				pp += stride;
				v += vi;
				dy--;
			}
			break;
	}
}
#endif
/*
 * vim:ts=4:
 */

