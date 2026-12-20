# 2026-12-20 — test `dvfs=1` sulla baseline HakiOS tegu: negativo

La baseline HakiOS ha `hakios.akita_dvfs.c`, ma senza boot-arg `dvfs=1`
`akita_dvfs_init()` ritorna subito. `tegu.config` avverte che le sue tabelle
fisse sono quelle del Pixel 8 e che zumapro ha frequenze diverse.

## Test

Immagine `hakios-tegu-baseline-dvfs.img`, SHA-256
`a98dcff0f624a15dbd44dc782fbd4709b2818f942aad04b1c3c8c3f53834dc3e`:
baseline `cpus=2 metal=1` + `dvfs=1 loader_return_after=240`.

- Primo tentativo 10:07:46: nessun Apple USB; tornato ad Android con panic
  `sys_ulock.c:257 Assertion failed: thread_max > 16` (caller
  `0xfffffff007c01db0`). Non e' un panic del governor ma la baseline e' gia'
  risultata soggetta a panic sporadici.
- Retry 10:10:14: Apple USB 10:10:58, rientro automatico 10:16:04.
  Il pstore del retry era gia' stato sovrascritto da Android: nessuna riga
  `akita dvfs` o `kernel returned` disponibile.
- Variante senza timer `hakios-tegu-baseline-dvfs-keep.img` (SHA-256
  `8be379d9f93a2c803b54620de6cd61e4e96ec9b1e616a242215d45a2008f9bed`),
  avvio 10:17:35, Apple USB 10:18:19. Dopo ~1 minuto era gia' tornato in
  Android senza interazione: nessuna interfaccia iOS usabile.
- Nuovo test timed: avvio 10:22:07, Apple USB 10:22:50; il mantenitore riferisce
  che il telefono si stava riavviando e nessuna interfaccia iOS era apparsa.
  Android ADB era di nuovo presente alle 10:23:50. Pstore da 91.384 byte con
  solo U-Boot/Android; nessun `kernel returned`, panic o riga del governor.

## Conclusione

`dvfs=1` con le tabelle fisse Pixel 8 non e' utilizzabile su tegu: il boot
puo' arrivare ad Apple USB ma non a una UI stabile. Non si dichiara un guasto
del governor in generale; si chiude l'uso di queste tabelle senza adattamento.
La frequenza reale non e' stata misurata perche' il pstore e' stato perso.

Baseline ripristinata: `hakios-tegu-baseline-keep.img` (senza `dvfs`),
avvio 10:24:11, Apple USB 10:24:54.

Prossimo lavoro eventuale: portare in modo verificabile le tabelle/lettura
EPSS zumapro dal `drivers/board/cpufreq.c` iTensor, non riattivare queste
tabelle. Il governor caiman cita esplicitamente il problema opposto (cluster
fermi a 600/700 MHz) ma il suo driver dipende dalla nuova infrastruttura
board/kconfig e non e' un semplice boot-arg.
