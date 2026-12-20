# 2026-12-20 — frequenze CPU reali di tegu, governor e limiti

## Dati hardware letti dal Pixel 9a (Android sysfs)

```text
policy0 cores 0-3: 820 955 1098 1197 1328 1425 1548 1696 1849 1950 MHz
policy4 cores 4-6: 357 578 648 787 910 1065 1221 1328 1418 1549 1795
                   1945 2130 2245 2367 2450 2600 MHz
policy7 core 7:    700 1164 1396 1557 1745 1885 1999 2147 2294 2363
                   2499 2687 2802 2914 2943 2970 3015 3105 MHz
```

Il FDT espone `exynos-acme/domain@0..2` (ACPM DVFS), non il blocco EPSS
Qualcomm usato dal `drivers/board/cpufreq.c` di iTensor. Quindi il governor
adatto alla baseline e' `hakios.akita_dvfs.c`. Le sue tabelle fisse Pixel 8
erano sbagliate: `dvfs=1` con quelle portava a reset/panic (vedi
`2026-12-20-akita-dvfs-negative.md`).

## Test con tabelle reali

Sostituite le tre tabelle mantenendo 10/15/15 stati (per non uscire dagli
array termici). LITTLE usa tutti i10 valori reali; MID e BIG includono il
minimo e il massimo reali con 15 valori intermedi. Kernel
`f729fa3c7c5d656d27b975ff0a4914582c185008830c7e4cf8c3dc6eaebe6a0a`.

### cpus=2, immagine dvfs-real

Immagine `hakios-tegu-baseline-dvfs-real.img`, SHA-256
`6023a8d4ab04f6aed7af227fd13ca4725fccef0b554e48bdedd90ba37534352b`.
Boot riuscito, Apple USB, UI lenta come prima. Pstore:

```text
akita dvfs: LITTLE=1950 MID=357 BIG=700 GPU=160/150
busy LITTLE 100 100 0 0, MID 0 0 0 0, GPU 0 %
```

Il governor funziona, ma con `cpus=2` i soli core avviati (0-1) sono nel
cluster LITTLE. MID e BIG sono spenti. Spiega perche' le frequenze non
cambiano la lentezza in questa configurazione.

### cpus=8

Immagine `hakios-tegu-dvfs-cpus8.img`, SHA-256
`26b41f4a93f25f9714111e18be5e92ac4bd17d51d7e519f9720f7106e16b9b7b`,
dispatch 15:00:35, Apple USB 15:01:16. Pstore:

```text
akita dvfs: LITTLE=1950 MID=2600 BIG=700 ...
busy LITTLE 100 100 100 100, MID 91 90 100 100
```

MID varia tra i ~910 e i 2600 MHz sotto carico; LITTLE resta al massimo.
Il mantenitore riporta: sblocco ancora lento, cambio pagina Home
precedentemente non rispondeva ora funziona ma lentamente, Impostazioni
un poco piu' reattive. Miglioramento minimo, nessun panic nel pstore.

### Altri tentativi negativi

- `cpus=7` con mappa cluster corretta MID=3/BIG=1: panic
  `sys_ulock.c:257 thread_max > 16`, con `cpu_signal failed ... ret=5` per
  cpu1..6. Argomento SMP non valido; governor non raggiunto.
- `cpus=8` con la stessa mappa corretta: nessuna UI, solo log di boot, non
  torna entro il timer; nessun pstore disponibile. La mappa corretta non e'
  utilizzabile cosi'.
- `mif_khz=3172000` con `cpus=8` e mappa precedente:
  immagine `hakios-tegu-dvfs-c8-mifhigh.img`, SHA-256
  `80cb9a1bcbaace640e12d356a6e1cce1a9e6b66eff9049cde93a9db2eb00dd11`.
  Apple USB 15:20:09, poi nessuna UI. Pstore: `MIF switches 0`, LITTLE/MID
  attivi, nessun panic; CPU scesa molto dopo ~129 s. Il pin MIF alto lascia
  il sistema fermo a valle. Non ripetere.

## Verdetto

Il governor ACPM con frequenze reali e' utilizzabile con `cpus=8` (mappa
originale, che include core7 nel gruppo MID a 2600 MHz), ma il guadagno
percepito e' minimo. Il Cortex-X4 separato a3105 MHz e il pin MIF alto non
sono utilizzabili con questo albero. La baseline affidabile resta
`hakios-tegu-baseline-keep.img` senza governor (`cpus=2`).

Prossimo lavoro: rendering software/compositing (render-server in attesa sul
mutex QuartzCore), non ulteriori modifiche a frequenze o memoria.
