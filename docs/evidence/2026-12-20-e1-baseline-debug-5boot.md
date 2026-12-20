# E1 — cinque boot della baseline HakiOS debug

Immagine: `hakios-tegu-baseline-debug.img`, SHA-256
`603782709f6bb3c7f512cc9316c127ff68dc535367d1828799e637ddf09c6c7c`,
baseline `cpus=2`, nessun governor, `loader_return_after=240`, root e kernel
baseline puliti. I boot sono **non indipendenti**: `ufs_write=1` e il volume
dati HFS conservano stato fra un boot e l'altro.

| Boot | Dispatch | Apple USB | UI osservata | Widget | Esito/rientro | Panic |
|---|---|---|---|---|---|---|
| 1/5 | 2026-12-20 19:06:12 | 19:06:55 | non osservata nei dettagli | vivi (mantenitore) | Android disponibile alle 19:19:10 dopo verifica; rientro non datato dal pstore | non dichiarato; pstore del boot non conservato |
| 2/5 | 19:19:30 | 19:20:14 | molto lenta, UI non usabile, nessuna interazione riuscita | non verificabili | pstore: `kernel returned`, nessun panic | nessun panic nel pstore |
| 3/5 | 19:32:04 | 19:32:48 | in attesa | in attesa | in attesa | in attesa |

Prove del boot 1: osservazione del mantenitore (widget vivi, UI non
osservata); Android ADB era disponibile alle 19:19:10. Il pstore del boot 1
era gia' stato sostituito da quello del boot 2 al primo prelievo (19:31:19),
quindi **non dimostra** l'orario o l'automaticita' del rientro del boot 1.
Non si deduce l'orario del rientro dalla disponibilita' ADB.

Prove del boot 2: `pstore-2026-12-20-e1-boots1-2-check.txt` contiene
`cmdline ... loader_return_after=240`, `kernel returned: log at ...` e nessun
`panic(cpu ...)`. Il file `.../sys/fs/pstore` Android non era listabile senza
root; il contenuto e' stato letto via `adb exec-out su -c cat`. Alle 19:31:48
`/proc/uptime` Android era 399.05 s, coerente con un rientro automatico prima
delle 19:26 ma non una misura diretta del timer. L'osservazione del
mantenitore e' **UI non usabile per lentezza**, non un panic.

Stato al commit: 2 boot avviati, 3-5 da fare uno alla volta attendendo
l'esito del mantenitore.
