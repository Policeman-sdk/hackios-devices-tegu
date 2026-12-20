# Audit delle finestre RAM nei pstore — 20 dicembre 2026

Scansione di tutti i `pstore*.txt` in `tegu-artifacts` (48 file) e dei file
testuali in `docs/evidence/` (22 file): 45 file contengono la finestra del
loader, tutti in artefatti locali. Ogni file ha `claim status 0`.

| File (in `tegu-artifacts`, salvo dove indicato) | Base | Size | Claim | Esito mostrato dal file |
|---|---:|---:|---:|---|
| 22 file HakiOS con `kernel returned` (baseline, dvfs, c8, render-active, E1 check, ecc.) | 0x880000000 | 0x17c000000 | 0 | kernel returned; UI non dedotta dal file |
| 10 file HakiOS con `panic(cpu ... caller ...)` (bgstack-attempt1, longtop-attempt1, rollback-check, after-reducemotion, baseline-dvfs, epss, epss-probe*, dvfs-c7) | 0x880000000 | 0x17c000000 | 0 | panic (kmem_alloc, sys_ulock, unhandled) |
| 5 file HakiOS senza `kernel returned` ne' `panic(...)` | 0x880000000 | 0x17c000000 | 0 | nessun esito dimostrato dal file |
| 8 file iTensor (`itensor-pure-*`, `itensor-next*`) | 0x880000000 | 0x17a000000 | 0 | `kernel returned`; UI non dedotta dal file |

L'elenco macchina per-file e' in `tegu-artifacts/ram-window-audit-2026-12-20.csv`.

**Osservato:** i boot HakiOS hanno tutti la stessa finestra 0x17c000000
(6.375.342.080 byte = 5,9375 GiB) e i boot iTensor 0x17a000000 (6.341.787.648
byte, 32 MiB in meno). Nessun file con 0x17a000000 porta un panic HakiOS; ma
gli 8 file sono di un'altra immagine, quindi non e' un confronto isolato.
Tutti i panic registrati nei diari stanno nella stessa finestra dei boot
HakiOS che sono tornati con `kernel returned`: **nessuna correlazione
osservata fra dimensione della finestra e panic**. Non e' una causa
dimostrata ne' esclude che altri stati di memoria siano coinvolti.

## Perche' queste estremi

Verificato in `xnuloader/loader.c:3425+ choose_window`: ad ogni avvio prende
la UEFI memory map, considera **solo** `EfiConventionalMemory`, esclude
l'intersezione col payload, allinea base e fine a `BASE_ALIGN`, sceglie il
blocco piu' grande (a parita' tiene il primo), lo limita a `MAX_MEM_SIZE`
(0x180000000, 6 GiB) e fa `allocate_pages(AllocateAddress, EfiLoaderData)`.
Non c'e' un indirizzo fisso cablato.

La DT tegu dichiara quattro regioni da 2 GiB: 0x80000000, 0x880000000,
0x900000000, 0x980000000 (8 GiB totali, non contigui). Il pstore dice
`largest free block 880000000 size 17c000000`: la finestra scelta parte dalla
seconda regione e copre 6 GiB meno 64 MiB. I primi 2 GiB non sono parte di
quel blocco ConventionalMemory: **ipotesi** che siano frammentati da
payload/firmware o marcati non convenzionali; il pstore disponibile non
stampa la mappa dettagliata, quindi **non verificato**. Gli ultimi 64 MiB
(fino a 0xa00000000) mancano dal blocco libero piu' grande, non per il cap
(0x17c000000 < 0x180000000): **osservato** che il blocco massimo e' piu'
piccolo; la ragione EFI precisa e' **non verificata**. Se la mappa EFI cambia
fra boot, `choose_window` puo' cambiare base o size; fra i pstore esaminati
cio' non e' avvenuto all'interno della stessa famiglia di immagini.
