# E2a — campionamento `ustacks=top` sulla baseline (20 dicembre 2026)

## Immagine `hakios-tegu-top.img`

Basa: `hakios-tegu-baseline-debug.img`, SHA-256
`603782709f6bb3c7f512cc9316c127ff68dc535367d1828799e637ddf09c6c7c`.
Kernel identico `6e0dc97e42e1a876dcc357c3bd9d8cd36013c144358bf98c87c027bf52d9ad72`.
L'unica modifica di configurazione e' la cmdline:

```text
cpus=2 ufs=2 ufs_write=1 root_apfs=ufs_darwin var_hfs=ufs_darwin_data
touchscreen=2 buttons=1 bls_hold=1 mali_keep=1 metal=1
metal_plugin=../../../akita/lib/HakiosMetal ignition_force_dylib_root=cryptex
launchd_unsecure_cache=1 usbmux=1 loader_return_after=300
ustacks=top ustacks_at=60 ustacks_ms=30000 ustacks_count=7 hakios_arm64e=1
```

La rigenerazione completa con `mk-first-boot.sh` e' stata scartata: diff vs
`baseline-debug` 174 intervalli / 26.003.015 byte (U-Boot e ramdisk
ricostruiti). L'immagine consegnata e' invece costruita da una copia
originale: decompresso il kernel LZ4 (U-Boot decompresso 57.233.408 byte),
modificata l'entry XNUP `cmdline` (276 -> 335 caratteri), aggiornati
`payload.size`, spostata l'entry `kernel.ver` nello spazio libero HKUB,
ricalcolato il CRC del payload, ricompresso con `lz4 -l -12` e rifatto il
footer AVB con `tools/mkubootimg.py`.

- SHA-256 finale: **`87ddc6afc4f820199202df6501e3b3353bca983e33ef2580d96410ae5dae4567`**
- 67.108.864 byte; header v4, compressed kernel 26.625.868 byte (era
  26.625.827).
- Compressore verificato deterministico: ricomprimendo il decompresso
  originale si ottengono esattamente i 26.625.827 byte originali.
- HKUB: payload size 56.086.264, loader offset 0x357e000 size 92.672; entrambi
  i CRC32 validi. `XNUP.size`=56.086.256 e `cmdline` letta di nuovo dal
  binario e' quella sopra.
- Diff raw vs baseline-debug: **43.563 byte differenti in 7 intervalli**
  (67.065.301 byte identici), tutti confinati a: campo kernel_size dell'header
  Android, stream LZ4 ricompresso (inevitabile anche se il decompresso cambia
  solo localmente), digest SHA-256 del footer AVB. Decompresso U-Boot:
  154 byte differenti in 7 intervalli: CRC/size HKUB, size XNUP, header
  cmdline e stringa, spostamento dell'entry kernel.ver e padding azzerato.
  Non sono cambiati kernel, ramdisk, loader, il resto di U-Boot.
- Hash immagini originali prima/dopo:
  - baseline-keep `c20cf8e463f51b9fc9ffb64309172d3e746836d8c0e4de196e22ab224362717f`
  - baseline-debug `603782709f6bb3c7f512cc9316c127ff68dc535367d1828799e637ddf09c6c7c`

## Boot E2a

Prova 1/4 — **PANIC EARLY**: dispatch 23:54:49; Apple USB **non comparso** entro le 23:56:35;
Android di nuovo disponibile alle 23:56:39. Pstore salvato come
`pstore-2026-12-20-e2a-top-boot1.txt` (102.394 byte):
`kernel returned: log at 883cd9178, 23092 bytes` e
`panic(cpu 0 caller 0xfffffff007bfeb84): kmem_alloc(0xfffffff1c1fa97c0,
17179869184, 0x200181): failed with 6 @vm_kern.c:186`.
La cmdline nel pstore contiene `loader_return_after=300`, `ustacks=top`,
`ustacks_at=60`, `ustacks_ms=30000`, `ustacks_count=7`.
**Nessun campione `top:` e' stato prodotto**: il boot e' terminato sul panic
noto prima dei campionamenti. Esito UI non osservato (nessuna Apple USB).
Prove 2-4 non avviate: attesa indicazione del mantenitore.

Prova 2/4: **Apple USB comparso alle 00:01:40** (dispatch 00:00:56, 44 s).
Pstore prelevato subito dopo il rientro in Android (00:07:45), prima di
qualsiasi altro boot: `pstore-2026-12-20-e2a-top-boot2.txt`, 355.058 byte;
`kernel returned: log at 883cd9178, 1218992 bytes`, nessun `panic(`;
6 campioni `top:` (72 righe processo) a uptime 134.618, 164.620, 194.623,
224.625, 254.627, 284.630 s con CPU totale 199/199/199/198/198/195% su200%.
Il primo campione cumulativo atteso non e' nel tail: il primo visibile
dichiara "in the last 30001 ms". Esito UI riferito dal mantenitore:
**sempre lenta, nessun miglioramento**.

**E2a chiuso con 2 boot:** 1 panic precoce (boot1), 1 boot con6 campioni
top (boot2). Boot3/4 non avviati. La lunghezza della cmdline non mostra
legami con i panic: 3 dei6 panic kmem sono su immagini senza ustacks e il
margine e'152 caratteri. Valutazione su2 boot soltanto: nessuna conclusione
causale sulla cmdline.
