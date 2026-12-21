# boot_args loader/XNU sfasati e canary E2b

## Layout (verificato)

`boot_args` del loader (`xnuloader/loader.c:50-67`) e' 736 byte; quella
arm64 XNU (`pexpert/pexpert/arm64/boot.h:18-64`) e' 1152 byte. Fino a
`commandLine`/`CommandLine` (offset108) i campi coincidono. Il loader ha
`CommandLine[608]`, XNU `[1024]`: bootFlags loader720/XNU1136,
memSizeActual loader728/XNU1144. Il loader azzera solo i suoi736 byte e
scrive memSizeActual a728; XNU lo legge a1144, lasciato non inizializzato.
top=ba_pa+0x4000 (16 KiB) quindi non c'e' sovrapposizione con la DT.

## E2b canary

Kernel canary: SHA-256 `524fee43932cd376703bd46fdd836b6df78a3835feeb2ced36b050828071b810`,
branch locale `tegu-memdiag` commit `5592e74`. Immagine
`hakios-tegu-memdiag.img` SHA-256
`ebbc95045924d38141a5bfa341e176a5794bcb30c9d894d4c0d1de13c1d14536`.

Boot1: dispatch2026-12-21 00:20:32, Apple USB 00:21:14, Android 00:24:21;
nessun panic. gPhysBase0x880000000, memSize/memSizeActual0x17c000000/0,
max_mem_actual0x17c000000, sane_size0x173bb0000; scale2, task_max1024,
thread_max5120, canary SAME in tutti i punti e a104/134 s.
Impressione soggettiva del mantenitore: touch sembrava piu' veloce, ma
animazioni e lag peggiori. Non attribuita alla build; tempo di valutazione
non noto.

Boot2: dispatch00:27:56, Apple USB00:28:40, Android00:31:47; nessun panic;
canary thread_max40960 SAME in tutti i punti. **max_mem_actual stampato
0x050a00041c0c206e** (363102737607172206), scale16, task_max8192. La stampa
vm manca nel tail. Impressione: tutto lento, soggettiva, non attribuita
alla build; tempo di valutazione non noto.

## scale_setup: raggiungibilita' dei thread_max anomali

La formula normalemente limita scale a16, task_max<=8192 e
thread_max<=40960. Tuttavia, per max_mem_actual molto grande il quoziente
uint64 /4GiB convertito a int puo' diventare negativo, `scale` non viene
limitato, e `512*scale` va in overflow signed32. Il modello twos-complement
riproduce esattamente tutti i6 thread_max osservati:

| thread_max | scale int32 | task_max risultante | max_mem_actual che lo produce |
|---:|---:|---:|---|
|1342835200| -7864063 (`0xff880101`)|268567040|`0xff88010100000000..0xff880101ffffffff`|
|638189568| -4783872 (`0xffb70100`)|1845624832|`0xffb7010000000000..0xffb70100ffffffff`|
|1577964544| -6094494 (`0xffa30162`)|1174586368|`0xffa3016200000000..0xffa30162ffffffff`|
|170316800| -8322078 (`0xff8103e2`)|34063360|`0xff8103e200000000..0xff8103e2ffffffff`|
|387901440| -8237084 (`0xff824fe4`)|77580288|`0xff824fe400000000..0xff824fe4ffffffff`|
|1982169088| -4258880 (`0xffbf03c0`)|2114420736|`0xffbf03c000000000..0xffbf03c0ffffffff`|

Quindi un valore di max_mem_actual esiste per ciascuno, ma richiede il ramo
di overflow. C e' signed overflow (UB); la conversione uint64->int e'
implementation-defined. E' ipotesi che il codice compilato si comporti
come il modello; corrispondenza numerica esatta e valori tutti multipli di
512 sono coerenti. Catena da memoria sporca a panico ancora da dimostrare.
