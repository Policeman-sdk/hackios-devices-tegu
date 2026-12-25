/* tegu probe: MAX77779FG gauge read only and ACPM/TMU/NTC reads. No writes to slave chips. */
#include <kern/clock.h>
#include <kern/locks.h>
#include <kern/startup.h>
#include <kern/thread.h>
#include <kern/thread_call.h>
#include <libkern/libkern.h>
#include <mach/mach_types.h>
#include <pexpert/pexpert.h>
#include <sys/hakios.input.h>
#include <sys/systm.h>
extern vm_offset_t ml_io_map(vm_offset_t phys_addr, vm_size_t size);
extern int akita_acpm_xfer(unsigned channel, uint32_t cmd[4]);
#define ZB_I2C_PA 0x108d0000u
#define ZB_GAUGE 0x36u
#define ZB_RSENSE_MOHM 2
#define ZB_CTL 0x00
#define ZB_FIFO_CTL 0x04
#define ZB_TRAILIG_CTL 0x08
#define ZB_INT_ENABLE 0x20
#define ZB_INT_STATUS 0x24
#define ZB_FIFO_STATUS 0x30
#define ZB_TX_DATA 0x34
#define ZB_RX_DATA 0x38
#define ZB_CONF 0x40
#define ZB_AUTO_CONF 0x44
#define ZB_TRANS_STATUS 0x50
#define ZB_TIMING_HS1 0x54
#define ZB_ADDR 0x70
#define ZB_USI_CON 0xc4
#define ZB_USI_OPTION 0xc8
#define ZB_CTL_FUNC_I2C (1u << 0)
#define ZB_CTL_MASTER (1u << 3)
#define ZB_CTL_RXCHON (1u << 6)
#define ZB_CTL_TXCHON (1u << 7)
#define ZB_CTL_SW_RST (1u << 31)
#define ZB_FIFO_RX_EN (1u << 0)
#define ZB_FIFO_TX_EN (1u << 1)
#define ZB_INT_TRANS_DONE (1u << 7)
#define ZB_INT_ERRORS (0xfu << 8)
#define ZB_RX_EMPTY (1u << 24)
#define ZB_RX_LVL(x) (((x) >> 16) & 0x7f)
#define ZB_TX_EMPTY (1u << 8)
#define ZB_CONF_AUTO (1u << 31)
#define ZB_AUTO_READ (1u << 16)
#define ZB_AUTO_STOP (1u << 17)
#define ZB_AUTO_RUN (1u << 31)
#define ZB_MASTER_BUSY (1u << 17)
static vm_offset_t zb_va;
static uint32_t zb_saved[8];
static uint32_t zb_trailing;
static uint64_t zb_reads, zb_failures, zb_resets;
static LCK_GRP_DECLARE(zb_grp, "hakios-hsi2c6-tegu1");
static LCK_MTX_DECLARE(zb_lock, &zb_grp);
static inline uint32_t zb_rd(uint32_t off) { return *(volatile uint32_t *)(zb_va + off); }
static inline void zb_wr(uint32_t off, uint32_t v) { *(volatile uint32_t *)(zb_va + off) = v; }
static bool zb_wait(uint32_t off, uint32_t mask, uint32_t want, unsigned usecs)
{
	for (unsigned i = 0; i < usecs / 10; i++) {
		if ((zb_rd(off) & mask) == want) return true;
		delay(10);
	}
	return (zb_rd(off) & mask) == want;
}
static void zb_reset(void)
{
	zb_resets++;
	zb_wr(ZB_CTL, zb_rd(ZB_CTL) | ZB_CTL_SW_RST);
	delay(10);
	zb_wr(ZB_CTL, zb_rd(ZB_CTL) & ~ZB_CTL_SW_RST);
	zb_wr(ZB_CONF, zb_saved[0] | ZB_CONF_AUTO);
	for (unsigned i = 0; i < 7; i++) zb_wr(ZB_TIMING_HS1 + 4 * i, zb_saved[1 + i]);
	zb_wr(ZB_TRAILIG_CTL, zb_trailing);
	zb_wr(ZB_INT_ENABLE, 0);
	zb_wr(ZB_CTL, ZB_CTL_MASTER | ZB_CTL_FUNC_I2C);
}
static int zb_done(bool reading, unsigned want_rx)
{
	for (unsigned i = 0; i < 2000; i++) {
		uint32_t is = zb_rd(ZB_INT_STATUS), fs = zb_rd(ZB_FIFO_STATUS);
		if (is & ZB_INT_ERRORS) return (int)(is & ZB_INT_ERRORS);
		if (is & ZB_INT_TRANS_DONE) return 0;
		if (i >= 100 && (reading ? ZB_RX_LVL(fs) >= want_rx : (fs & ZB_TX_EMPTY) != 0) &&
		    (zb_rd(ZB_TRANS_STATUS) & ZB_MASTER_BUSY) == 0) return 0;
		delay(10);
	}
	return -1;
}
static int zb_readn(uint8_t slave, uint8_t reg, uint8_t *b, unsigned n)
{
	uint32_t ctl = (zb_rd(ZB_CTL) & ~(ZB_CTL_RXCHON | ZB_CTL_TXCHON)) | ZB_CTL_MASTER | ZB_CTL_FUNC_I2C;
	int e;
	if (!zb_wait(ZB_TRANS_STATUS, ZB_MASTER_BUSY, 0, 5000)) return -2;
	for (unsigned i = 0; i < 64 && !(zb_rd(ZB_FIFO_STATUS) & ZB_RX_EMPTY); i++) (void)zb_rd(ZB_RX_DATA);
	zb_wr(ZB_INT_STATUS, zb_rd(ZB_INT_STATUS));
	zb_wr(ZB_ADDR, ((uint32_t)slave & 0x3ff) << 10);
	zb_wr(ZB_FIFO_CTL, ZB_FIFO_RX_EN | ZB_FIFO_TX_EN | (1u << 4) | (1u << 16));
	zb_wr(ZB_CTL, ctl | ZB_CTL_TXCHON);
	zb_wr(ZB_AUTO_CONF, 1);
	zb_wr(ZB_TX_DATA, reg);
	zb_wr(ZB_AUTO_CONF, 1 | ZB_AUTO_RUN);
	if ((e = zb_done(false, 0)) != 0) return e;
	zb_wr(ZB_INT_STATUS, zb_rd(ZB_INT_STATUS));
	zb_wr(ZB_CTL, ctl | ZB_CTL_RXCHON);
	zb_wr(ZB_AUTO_CONF, n | ZB_AUTO_READ | ZB_AUTO_STOP);
	zb_wr(ZB_AUTO_CONF, n | ZB_AUTO_READ | ZB_AUTO_STOP | ZB_AUTO_RUN);
	if ((e = zb_done(true, n)) != 0) return e;
	if (ZB_RX_LVL(zb_rd(ZB_FIFO_STATUS)) < n) return -3;
	for (unsigned i = 0; i < n; i++) b[i] = (uint8_t)zb_rd(ZB_RX_DATA);
	zb_reads++;
	return 0;
}
static int zb_read16(uint8_t reg, uint16_t *out)
{
	uint8_t b[2];
	int e = zb_readn(ZB_GAUGE, reg, b, 2);
	if (e == 0) *out = (uint16_t)(b[0] | (b[1] << 8));
	return e;
}
static int zb_get_locked(uint8_t reg, uint16_t *out)
{
	int e = zb_read16(reg, out);
	if (e != 0) {
		zb_failures++; zb_reset(); e = zb_read16(reg, out);
		if (e != 0) { zb_failures++; zb_reset(); }
	}
	return e;
}
static int tegu_meter_read(uint8_t reg, uint8_t *value)
{
	uint32_t cmd[4] = { (1u << 12) | (0x0au << 8) | (reg & 0xff), 0xffu << 16, 0, 0 };
	int e = akita_acpm_xfer(2, cmd);
	if (e != 0) return e;
	if ((cmd[1] >> 24) != 0) return (int)(cmd[1] >> 24);
	*value = (uint8_t)(cmd[1] >> 8);
	return 0;
}
extern int zuma_mali_slc_status(int *ptid, unsigned *pbha, int *rc);
static void tegu_probe_once(void)
{
	uint32_t f[9]; int fe[9]; int t[7]; int te[7]; uint32_t tans[7]; uint8_t c3 = 0xff, c5 = 0xff; int ce3, ce5; uint16_t raw[8];
	for (unsigned d = 0; d <= 8; d++) {
		uint32_t cmd[4] = { d, 0, 1, 0 };
		fe[d] = akita_acpm_xfer(0, cmd); f[d] = fe[d] == 0 ? cmd[1] : 0;
	}
	printf("tegu_probe: acpm_freq: 0=%u 1=%u 2=%u 3=%u 4=%u 5=%u 6=%u 7=%u 8=%u\n", f[0], f[1], f[2], f[3], f[4], f[5], f[6], f[7], f[8]);
	for (unsigned d = 0; d <= 8; d++) if (fe[d] != 0) printf("tegu_probe: acpm_err: %u=0x%x\n", d, fe[d]);
	for (unsigned d = 0; d < 7; d++) {
		uint32_t cmd[4] = { 0, 0x02u | (d << 16), 0, 0 };
		te[d] = akita_acpm_xfer(9, cmd);
		tans[d] = cmd[1];
		t[d] = te[d] == 0 && (cmd[1] & 0xffffu) == 0x02u && ((cmd[1] >> 16) & 0xffu) == d ? (int)(cmd[1] >> 24) : -1;
	}
	printf("tegu_probe: tmu: 0=%d 1=%d 2=%d 3=%d 4=%d 5=%d 6=%d\n", t[0], t[1], t[2], t[3], t[4], t[5], t[6]);
	for (unsigned d = 0; d < 7; d++) if (t[d] < 0) printf("tegu_probe: tmu_err: %u=0x%x ans=0x%x\n", d, te[d], tans[d]);
	ce3 = tegu_meter_read(0x0a, &c3); ce5 = tegu_meter_read(0x0c, &c5);
	printf("tegu_probe: ntc_ctrl: ctrl3=0x%02x ctrl5=0x%02x\n", c3, c5);
	if (ce3 != 0 || ce5 != 0) printf("tegu_probe: ntc_ctrl_err: ctrl3=0x%x ctrl5=0x%x\n", ce3, ce5);
	for (unsigned d = 0; d < 8; d++) {
		uint8_t lo = 0, hi = 0; int a = tegu_meter_read((uint8_t)(0xd4 + 2 * d), &lo);
		int b = a == 0 ? tegu_meter_read((uint8_t)(0xd5 + 2 * d), &hi) : a;
		if (a == 0 && b == 0) raw[d] = (uint16_t)(lo | ((hi & 0x0f) << 8)); else { raw[d] = 0xffff; printf("tegu_probe: ntc_raw_err: %u=0x%x,0x%x\n", d, a, b); }
	}
	printf("tegu_probe: ntc_raw: 0=0x%03x 1=0x%03x 2=0x%03x 3=0x%03x 4=0x%03x 5=0x%03x 6=0x%03x 7=0x%03x\n", raw[0], raw[1], raw[2], raw[3], raw[4], raw[5], raw[6], raw[7]);
	{ int pt = 0, rc = 0; unsigned pb = 0; int st = zuma_mali_slc_status(&pt, &pb, &rc); printf("tegu_probe: slc: state=%d ptid=%d pbha=%u rc=0x%x\n", st, pt, pb, (unsigned)rc); }
}
static bool zb_ready(void)
{
	if (zb_va != 0) return true;
	zb_va = ml_io_map(ZB_I2C_PA, 4096);
	if (zb_va == 0) { printf("tegu_batt: hsi2c6 map failed\n"); return false; }
	zb_saved[0] = zb_rd(ZB_CONF) & ~ZB_CONF_AUTO;
	for (unsigned i = 0; i < 7; i++) zb_saved[1 + i] = zb_rd(ZB_TIMING_HS1 + 4 * i);
	zb_trailing = zb_rd(ZB_TRAILIG_CTL);
	if (zb_rd(ZB_USI_CON) & 1) zb_wr(ZB_USI_CON, zb_rd(ZB_USI_CON) & ~1u);
	zb_reset();
	return true;
}
static int tegu_sample(int *err_reg)
{
	static const uint8_t regs[10] = { 0x05, 0x06, 0x0d, 0x0e, 0x10, 0x18, 0x1a, 0x1b, 0x1c, 0x1d };
	static unsigned tcpc_backoff; static int lastpct = -1, laststatus = -1, lastexternal = -1, tick;
	uint16_t v[10]; int e = 0, te = 0, ce = 0, fe = 0; struct hakios_battery_state b; int32_t current_ua, pct, vbus, cc_sink, cc_rp;
	uint8_t tcpc[2] = { 0, 0 }, chg[4] = { 0, 0, 0, 0 }, c00 = 0; int changed;
	*err_reg = -1; lck_mtx_lock(&zb_lock);
	for (unsigned i = 0; i < 10; i++) { e = zb_get_locked(regs[i], &v[i]); if (e != 0) { *err_reg = regs[i]; break; } }
	if (e == 0) {
		if (tcpc_backoff) { tcpc_backoff--; te = -999; }
		else { te = zb_readn(0x25, 0x1d, tcpc, 2); if (te != 0) { tcpc_backoff = 6; printf("tegu_batt: tcpc read error code=0x%x; current fallback, retry 30s\n", te); } }
		ce = zb_readn(0x69, 0xb6, chg, 4); fe = zb_readn(0x69, 0xbc, &c00, 1);
	}
	lck_mtx_unlock(&zb_lock);
	if (e != 0) return e;
	if (ce != 0 || fe != 0) printf("tegu_batt: charger raw read error chg=0x%x c00=0x%x\n", ce, fe);
	current_ua = (int32_t)(int16_t)v[8] * 1562 / ZB_RSENSE_MOHM;
	pct = (int32_t)v[3] * 100 / 256; if (pct < 0) pct = 0; if (pct > 10000) pct = 10000;
	vbus = te == 0 && (tcpc[1] & 0x04); cc_sink = (tcpc[0] & 0x10) != 0; cc_rp = (tcpc[0] & 3) > ((tcpc[0] >> 2) & 3) ? (tcpc[0] & 3) : ((tcpc[0] >> 2) & 3);
	memset(&b, 0, sizeof(b)); b.size = sizeof(b); b.percent_hundredths = pct;
	b.voltage_uv = (int32_t)((uint64_t)v[6] * 78125ULL / 1000ULL); b.current_ua = current_ua;
	b.temperature_hundredths = (int32_t)(int16_t)v[7] * 100 / 256; b.present = 1;
	b.external = te == 0 ? vbus : current_ua > 20000;
	if (b.external) b.status = current_ua > 20000 ? 1 : pct >= 9800 ? 4 : 3; else b.status = 2;
	b.full_uah = (int32_t)v[4] * 5000 / ZB_RSENSE_MOHM; b.design_uah = (int32_t)v[5] * 5000 / ZB_RSENSE_MOHM;
	b.charge_uah = (int32_t)((int64_t)b.full_uah * v[3] / 25600); hakios_battery_report(&b);
	changed = pct != lastpct || b.status != laststatus || b.external != lastexternal; lastpct = pct; laststatus = b.status; lastexternal = b.external;
	if (tick == 0 || tick % 6 == 0 || changed) {
		printf("tegu_batt: raw repcap=0x%04x repsoc=0x%04x mix=0x%04x av=0x%04x full=0x%04x design=0x%04x vcell=0x%04x temp=0x%04x cur=0x%04x avg=0x%04x | pct=%d.%02d voltage_uv=%d current_ua=%d temp=%d.%02d charge_uah=%d full_uah=%d design_uah=%d status=%d external=%d tcpc=%02x:%02x chg=%02x:%02x:%02x:%02x c00=%02x cc_sink=%d cc_rp=%d\n",
		    v[0], v[1], v[2], v[3], v[4], v[5], v[6], v[7], v[8], v[9], pct / 100, pct % 100, b.voltage_uv, current_ua,
		    b.temperature_hundredths / 100, b.temperature_hundredths < 0 ? -b.temperature_hundredths % 100 : b.temperature_hundredths % 100,
		    b.charge_uah, b.full_uah, b.design_uah, b.status, b.external, tcpc[0], tcpc[1], chg[0], chg[1], chg[2], chg[3], c00, cc_sink, cc_rp);
	}
	tick++; return 0;
}
static bool tegu_probe_enabled, tegu_batt_enabled, tegu_boost_enabled, tegu_dvfs_enabled;
extern uint64_t zuma_mali_submit_count(void); extern uint64_t zuma_mali_last_submit_abs(void); extern uint64_t akita_touch_boost_last_abs(void);
static void tegu_dvfs_thread(__unused void *p, __unused wait_result_t r);
static uint32_t boost_before[9]; static bool boost_started; static boolean_t boost_raised;
static void tegu_boost_read_tmu(int t[7], int te[7], uint32_t ans[7]) {
	for (unsigned d = 0; d < 7; d++) { uint32_t cmd[4] = { 0, 0x02u | (d << 16), 0, 0 }; te[d] = akita_acpm_xfer(9, cmd); ans[d] = cmd[1]; t[d] = te[d] == 0 && (cmd[1] & 0xffffu) == 0x02u && ((cmd[1] >> 16) & 0xffu) == d ? (int)(cmd[1] >> 24) : -1; }
}
static void tegu_boost_freqs(const char *tag) {
	uint32_t v[9];
	for (unsigned d = 0; d <= 8; d++) { uint32_t cmd[4] = { d, 0, 1, 0 }; v[d] = akita_acpm_xfer(0, cmd) == 0 ? cmd[1] : 0; }
	printf("tegu_boost: %s: 0=%u 1=%u 2=%u 3=%u 4=%u 5=%u 6=%u 7=%u 8=%u\n", tag, v[0], v[1], v[2], v[3], v[4], v[5], v[6], v[7], v[8]);
}
static int boost_set(unsigned d, uint32_t khz) { uint32_t cmd[4] = { d, khz, 0, 0 }; int e = akita_acpm_xfer(0, cmd); printf("tegu_boost: set: d=%u khz=%u rc=0x%x ok=%d\n", d, khz, e, e == 0); return e; }
static void tegu_boost_rollback(const char *why) {
	static const unsigned ds[7] = { 0, 1, 2, 3, 4, 8, 7 };
	printf("tegu_boost: ROLLBACK (%s)\n", why);
	for (unsigned i = 0; i < 7; i++) if (boost_before[ds[i]] && boost_set(ds[i], boost_before[ds[i]]) != 0) printf("tegu_boost: rollback set failed d=%u\n", ds[i]);
	boost_raised = false; boost_started = false;
	tegu_boost_freqs("after rollback");
}
static void tegu_boost_thread(__unused void *p, __unused wait_result_t r) {
	int t[7], te[7]; uint32_t ans[7]; uint32_t max = 0; unsigned failures = 0, n = 0;
	tegu_boost_freqs("before"); tegu_boost_read_tmu(t, te, ans);
	printf("tegu_boost: tmu before: 0=%d 1=%d 2=%d 3=%d 4=%d 5=%d 6=%d\n", t[0], t[1], t[2], t[3], t[4], t[5], t[6]);
	for (unsigned d = 0; d <= 8; d++) { uint32_t cmd[4] = { d, 0, 1, 0 }; boost_before[d] = akita_acpm_xfer(0, cmd) == 0 ? cmd[1] : 0; }
	for (unsigned d = 0; d < 7; d++) if (te[d] != 0 || t[d] <= 0 || t[d] >= 70) { printf("tegu_boost: aborted (tmu)\n"); return; }
	boost_raised = TRUE;
	static const unsigned ds[7] = { 0, 1, 2, 3, 4, 8, 7 };
	static const uint32_t hz[7] = { 1352000, 533000, 1548000, 1795000, 1999000, 659000, 521000 };
	for (unsigned i = 0; i < 7; i++) (void)boost_set(ds[i], hz[i]);
	tegu_boost_freqs("after");
	for (;;) {
		delay_for_interval(2000, NSEC_PER_MSEC);
		tegu_boost_read_tmu(t, te, ans); n++; bool all = true; max = 0;
		for (unsigned d = 0; d < 7; d++) { if (te[d] != 0 || t[d] <= 0 || t[d] >= 160) { all = false; break; } if ((uint32_t)t[d] > max) max = (uint32_t)t[d]; }
		if (!all) { failures++; if (failures >= 3) { tegu_boost_rollback("tmu read failures"); return; } }
		else { failures = 0; if (max >= 75) { tegu_boost_rollback("tmu max >= 75"); return; } }
		if (all && (n % 10) == 0) {
			uint32_t f[8]; static const unsigned fs[8] = { 0, 1, 2, 3, 4, 7, 8 };
			for (unsigned i = 0; i < 8; i++) { uint32_t cmd[4] = { fs[i], 0, 1, 0 }; f[i] = akita_acpm_xfer(0, cmd) == 0 ? cmd[1] : 0; }
			printf("tegu_boost: tick: tmu max=%u acpm_freq: 0=%u 1=%u 2=%u 3=%u 4=%u 7=%u 8=%u\n", max, f[0], f[1], f[2], f[3], f[4], f[5], f[6]);
		}
	}
}
static void tegu_thread(__unused void *p, __unused wait_result_t r)
{
	bool probe = tegu_probe_enabled, batt = tegu_batt_enabled; unsigned errors = 0;
	if (probe) tegu_probe_once();
	if (tegu_dvfs_enabled) { thread_t dt; if (kernel_thread_start(tegu_dvfs_thread, NULL, &dt) == KERN_SUCCESS) thread_deallocate(dt); else printf("tegu_dvfs: no thread\n"); } else if (tegu_boost_enabled) { thread_t bt; if (kernel_thread_start(tegu_boost_thread, NULL, &bt) == KERN_SUCCESS) thread_deallocate(bt); else printf("tegu_boost: no thread\n"); }
	if (batt && !zb_ready()) batt = false;
	if (!batt) return;
	for (;;) {
		int reg; int e = tegu_sample(&reg);
		if (e == 0) { if (errors >= 3) printf("tegu_batt: recovered after %u errors; normal 5s polling\n", errors); errors = 0; delay_for_interval(5000, NSEC_PER_MSEC); }
		else { errors++; if (errors == 3) printf("tegu_batt: error reg=0x%02x code=0x%x after %u errors; retry every 30s\n", reg, e, errors); else if (errors > 3) printf("tegu_batt: retry failed reg=0x%02x code=0x%x failures=%u reads=%llu resets=%llu\n", reg, e, errors, zb_reads, zb_resets); delay_for_interval(errors >= 3 ? 30000 : 5000, NSEC_PER_MSEC); }
	}
}
static const unsigned dvfs_dom[7] = { 0, 1, 2, 3, 4, 8, 7 };
static const uint32_t dvfs_prof[4][7] = {
	{ 676000, 356000, 1098000, 1065000, 1164000, 160000, 150000 },
	{ 1352000, 533000, 1548000, 1795000, 1999000, 659000, 521000 },
	{ 1539000, 533000, 1696000, 1945000, 2294000, 749000, 649000 },
	{ 1716000, 664000, 1849000, 2245000, 2499000, 900000, 723000 },
};
static uint64_t dvfs_elapsed_ms(uint64_t now, uint64_t last) { uint64_t ns; if (!last || now <= last) return ~(uint64_t)0; absolutetime_to_nanoseconds(now - last, &ns); return ns / 1000000ULL; }
static void dvfs_readback(const char *tag) { uint32_t v[9]; for (unsigned d=0; d<=8; d++) { uint32_t c[4]={d,0,1,0}; v[d]=akita_acpm_xfer(0,c)==0?c[1]:0; } printf("tegu_dvfs: %s: 0=%u 1=%u 2=%u 3=%u 4=%u 7=%u 8=%u\n",tag,v[0],v[1],v[2],v[3],v[4],v[7],v[8]); }
static int dvfs_write(unsigned d, uint32_t khz) { uint32_t c[4]={d,khz,0,0}; int rc=akita_acpm_xfer(0,c); printf("tegu_dvfs: set: d=%u khz=%u rc=0x%x ok=%d\n",d,khz,rc,rc==0); return rc; }
static void tegu_dvfs_thread(__unused void *p, __unused wait_result_t r) {
	int t[7], te[7]; uint32_t ans[7], before[9]; unsigned cap=3, cur=4, desired=0, down=0, maxt=0, tmu_win=0, tmu_peak=0, fail=0, tcnt=0, dtick=0, cap_hits=0, hot_hits=0, crit_streak=0; uint64_t transitions=0, touch_hits=0, ms[4]={0,0,0,0}, hist1, hist2, last_change=0, cap_hold_until=0, tmu_log_last=0, prev_ns=mach_absolute_time(), stat_last=prev_ns, stat_sub_last, errors=0; unsigned tmu_log_mx=0; bool prevtouch=false, seen1=false, seen2=false, seen3=false, slc_printed=false; uint32_t maxlvl=3; (void)PE_parse_boot_argn("tegu_max_lvl",&maxlvl,sizeof(maxlvl)); if(maxlvl>3)maxlvl=3;
	dvfs_readback("before"); for(unsigned d=0;d<=8;d++){uint32_t c[4]={d,0,1,0};before[d]=akita_acpm_xfer(0,c)==0?c[1]:0;}
	tegu_boost_read_tmu(t,te,ans); printf("tegu_dvfs: tmu before: 0=%d 1=%d 2=%d 3=%d 4=%d 5=%d 6=%d\n",t[0],t[1],t[2],t[3],t[4],t[5],t[6]); for(unsigned d=0;d<7;d++){if(te[d]!=0||t[d]<=0||t[d]>=70){printf("tegu_dvfs: aborted (tmu)\n");return;}if((unsigned)t[d]>maxt)maxt=(unsigned)t[d];} tmu_win=tmu_peak=maxt;
	hist1=hist2=stat_sub_last=zuma_mali_submit_count();
	for(;;){
		delay_for_interval(100,NSEC_PER_MSEC); uint64_t now=mach_absolute_time(), now_ns=0, dns=0, prevms=0; absolutetime_to_nanoseconds(now,&now_ns); absolutetime_to_nanoseconds(now-prev_ns,&dns); prevms=dns/1000000ULL; prev_ns=now; dtick++;
		uint64_t s=zuma_mali_submit_count(), d200=s>=hist2?s-hist2:0; hist2=hist1; hist1=s;
		uint64_t ta=akita_touch_boost_last_abs(), tage=dvfs_elapsed_ms(now,ta), gage=dvfs_elapsed_ms(now,zuma_mali_last_submit_abs()); bool gpu=gage<=600, touch=s>0&&ta!=0&&tage<=1000; if(touch&&!prevtouch)touch_hits++; prevtouch=touch;
		unsigned target=(d200>=24||(touch&&d200>=8))?3:(touch||d200>=10)?2:gpu?1:0;
		if(++tcnt>=10){tcnt=0;tegu_boost_read_tmu(t,te,ans);bool ok=true;unsigned mx=0;for(unsigned d=0;d<7;d++){if(te[d]!=0||t[d]<=0||t[d]>=160){ok=false;break;}if((unsigned)t[d]>mx)mx=t[d];}
			if(!ok){if(++fail>=3){printf("tegu_dvfs: ROLLBACK tmu read failures=%u\n",fail);for(int i=6;i>=0;i--)if(before[dvfs_dom[i]])dvfs_write(dvfs_dom[i],before[dvfs_dom[i]]);dvfs_readback("after rollback");return;}}
			else {
				fail=0; maxt=mx;
				if(mx>tmu_win)tmu_win=mx;
				if(mx>tmu_peak)tmu_peak=mx;
				if(mx>=84)crit_streak++; else crit_streak=0;
				if(mx>=74&&(tmu_log_last==0||now_ns-tmu_log_last>=2000000000ULL||mx>tmu_log_mx)){
					printf("tegu_dvfs: tmu_mx=%u crit_streak=%u tmu0=%d tmu1=%d tmu2=%d tmu3=%d tmu4=%d tmu5=%d tmu6=%d\n",mx,crit_streak,t[0],t[1],t[2],t[3],t[4],t[5],t[6]);
					tmu_log_last=now_ns; tmu_log_mx=mx;
				}
				if(mx>=90||crit_streak>=3){
					printf("tegu_dvfs: ROLLBACK tmu_max=%u crit_streak=%u hot_hits=%u\n",mx,crit_streak,hot_hits);
					for(int i=6;i>=0;i--)if(before[dvfs_dom[i]])dvfs_write(dvfs_dom[i],before[dvfs_dom[i]]);
					dvfs_readback("after rollback");
					return;
				}
				if(mx>=80){
					if(cap>0)cap_hits++;
					hot_hits++; cap=0; cap_hold_until=now_ns+6000000000ULL;
					printf("tegu_dvfs: tmu_hot mx=%u crit_streak=%u hot_hits=%u cap=%u\n",mx,crit_streak,hot_hits,cap);
				}else if(mx>=74){if(cap>0)cap_hits++;cap=0;cap_hold_until=now_ns+4000000000ULL;}else if(mx>=70&&cap>1){cap_hits++;cap=1;cap_hold_until=now_ns+3000000000ULL;}else if(mx>=66&&cap>2){cap_hits++;cap=2;cap_hold_until=now_ns+3000000000ULL;}
				if(now_ns>=cap_hold_until){if(cap==0&&mx<=64){cap=1;cap_hits++;cap_hold_until=now_ns+2000000000ULL;}else if(cap==1&&mx<=62){cap=2;cap_hits++;cap_hold_until=now_ns+2000000000ULL;}else if(cap==2&&mx<=60){cap=3;cap_hits++;cap_hold_until=now_ns+2000000000ULL;}}
			}
		}
		unsigned next=cur; if(cur==4)next=0; else if(target>cur){down=0;if(now_ns-last_change>=500000000ULL)next=cur+1;}else if(target<cur){if(++down>=3&&now_ns-last_change>=1000000000ULL){next=target;down=0;}}else down=0;
		unsigned lim=cap<maxlvl?cap:maxlvl, final=next<lim?next:lim;
		if(final!=cur){
			bool up=cur==4||final>cur; unsigned old=cur; const char *why=(final<next)?(cap<next?"tmu_cap":"max_lvl"):(cap<3&&final==cap&&final>old?"tmu_cap":(final==3?(touch?"touch":"gpu"):(final==2?(touch?"touch":"gpu"):(final==1?"gpu":"idle"))));
			cur=final; last_change=now_ns; transitions++; printf("tegu_dvfs: [%u] change: from=%u to=%u cur=%u next=%u cap=%u max_lvl=%u reason=%s tmu_max=%u order=%s\n",final,old,final,old,final,cap,maxlvl,why,maxt,up?"up":"down");
			for(unsigned j=0;j<7;j++){unsigned i=up?j:6-j;int rc=dvfs_write(dvfs_dom[i],dvfs_prof[final][i]);if(rc){if(++errors>=3){printf("tegu_dvfs: ROLLBACK write errors=%llu\n",errors);for(int k=6;k>=0;k--)if(before[dvfs_dom[k]])dvfs_write(dvfs_dom[k],before[dvfs_dom[k]]);dvfs_readback("after rollback");return;}}else errors=0;}
			if(final==1&&!seen1){seen1=true;dvfs_readback("after NORMAL");} if(final==2&&!seen2){seen2=true;dvfs_readback("after HIGH");} if(final==3&&!seen3){seen3=true;dvfs_readback("after BOOST");}
		}
		if(!slc_printed&&dtick>=150){int st,pt=0,rc=0;unsigned pb=0;st=zuma_mali_slc_status(&pt,&pb,&rc);printf("tegu_dvfs: slc: state=%d ptid=%d pbha=%u rc=0x%x\n",st,pt,pb,(unsigned)rc);slc_printed=true;}
		if(cur<4)ms[cur]+=prevms;
		if(now_ns-stat_last>=15000000000ULL){uint64_t sd=s-stat_sub_last;uint32_t f[7];static const unsigned fs[7]={0,1,2,3,4,7,8};stat_sub_last=s;stat_last=now_ns;for(unsigned z=0;z<7;z++){uint32_t c[4]={fs[z],0,1,0};f[z]=akita_acpm_xfer(0,c)==0?c[1]:0;}printf("tegu_dvfs: stats: tmu_now=%u tmu_win_max=%u tmu_peak_all=%u cap=%u lvl=%u ms_idle=%llu ms_norm=%llu ms_high=%llu ms_boost=%llu transitions=%llu cap_hits=%u hot_hits=%u submits_delta=%llu touch_hits=%llu touch_age_ms=%llu gpu_age_ms=%llu submits_tot=%llu acpm_freq: 0=%u 1=%u 2=%u 3=%u 4=%u 7=%u 8=%u\n",maxt,tmu_win,tmu_peak,cap,cur,ms[0],ms[1],ms[2],ms[3],transitions,cap_hits,hot_hits,sd,touch_hits,tage,gage,s,f[0],f[1],f[2],f[3],f[4],f[5],f[6]);tmu_win=maxt;}
	}
}
static void tegu_start(__unused thread_call_param_t p0, __unused thread_call_param_t p1)
{
	thread_t thread;
	if (kernel_thread_start(tegu_thread, NULL, &thread) == KERN_SUCCESS) thread_deallocate(thread);
	else printf("tegu_probe: no thread\n");
}
__startup_func
static void tegu_battery_init(void)
{
	uint32_t p = 0, b = 0, u = 0, v = 0; uint64_t deadline; static thread_call_t start;
	if (!PE_parse_boot_argn("tegu_probe", &p, sizeof(p))) p = 0;
	if (!PE_parse_boot_argn("zbatt", &b, sizeof(b))) b = 0;
	if (!PE_parse_boot_argn("tegu_boost", &u, sizeof(u))) u = 0;
	if (!PE_parse_boot_argn("tegu_dvfs", &v, sizeof(v))) v = 0;
	if (!p && !b && !u && !v) return;
	tegu_probe_enabled = p != 0; tegu_batt_enabled = b != 0; tegu_boost_enabled = u != 0;
	tegu_dvfs_enabled = v != 0; if (tegu_dvfs_enabled && tegu_boost_enabled) { printf("tegu_dvfs: warning tegu_boost=1 ignored; tegu_dvfs=1 takes precedence\n"); tegu_boost_enabled = FALSE; }
	start = thread_call_allocate(tegu_start, NULL);
	clock_interval_to_deadline(10, NSEC_PER_SEC, &deadline);
	thread_call_enter_delayed(start, deadline);
}
STARTUP(EARLY_BOOT, STARTUP_RANK_LAST, tegu_battery_init);
