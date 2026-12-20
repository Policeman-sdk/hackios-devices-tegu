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
| 3/5 | 19:32:04 | 19:32:48 | molto lag ma usabile; all'apertura di un'app parte l'animazione (mantenitore) | vivi (mantenitore) | pstore salvato prima del boot4 come `pstore-2026-12-20-e1-boot3.txt`: `kernel returned`, nessun `panic(` | nessun panic nel pstore |
| 4/5 | 19:45:58 | 19:46:42 | lenta come il boot 3, Impostazioni un po' più lente ad aprirsi, "il resto come prima" (mantenitore) | non verificati esplicitamente | pstore salvato prima del boot5 come `pstore-2026-12-20-e1-boot4.txt`: `kernel returned`, nessun `panic(` | nessun panic nel pstore |
| 5/5 | 19:56:43 | 19:57:27 | lenta | sì (mantenitore) | pstore salvato come `pstore-2026-12-20-e1-boot5.txt`: `kernel returned`, nessun `panic(` | nessun panic nel pstore |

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

Aggiornamento boot3: `pstore-2026-12-20-e1-boot3.txt` (354.942 byte, mtime
pstore 19:37) e' stato prelevato alle 19:45:36 **prima** del dispatch del
boot4; contiene `cmdline ... loader_return_after=240`, `kernel returned:
log at 883cd9178, 1066509 bytes`, `largest free block 880000000 size
17c000000`, nessun `panic(`. L'esito UI e widget e' quello riferito dal
mantenitore: UI con molto lag ma usabile, animazione all'apertura di un'app,
widget vivi. Il file non misura la reattivita'.

## Riepilogo finale

Cinque boot, stesso file `hakios-tegu-baseline-debug.img` (SHA-256
`603782709f6bb3c7f512cc9316c127ff68dc535367d1828799e637ddf09c6c7c`).

- Apple USB visto: **5/5**; ritardo dispatch -> Apple USB: **43, 44, 44,
  44, 44 secondi** per i boot 1..5.
- UI usabile: **1/5 dichiarato esplicitamente** (boot3); boot4 e' stato
  riferito "lenta come il boot3" senza ripetere l'etichetta; boot2 non
  usabile; boot1 non osservata nei dettagli; boot5 solo "lenta".
- Widget vivi dichiarati: **3/5** (boot1, boot3, boot5); non verificati
  esplicitamente boot4; non verificabili boot2.
- Panic: **0/5 registrati**; per boot2-5 nel pstore non compare `panic(`;
  il pstore del boot1 non e' disponibile. `kernel returned` e' presente nei
  pstore dei boot2-5.

Avvertenze: i boot **non sono indipendenti** (`ufs_write=1`, stato HFS
persistente); gli esiti UI/widget sono quelli riferiti dal mantenitore,
non misure dei log; la CPU non e' stata misurata in E1.

## Watchdog widget nei pstore E1 (verificato nei file)

Tutti `ChronodWidgetExtensionWatchdog`. Boot2: 6 kill in 10:22:48.321-
10:23:37.387, sei estensioni ciascuna una volta (ScreenTimeWidget,
PhotosReliveWidget, weather.widget, stocks.widget, HomeWidget.Interactive,
ShortcutsWidget); nessun kill ripetuto. Boot3: 9 kill in 10:35:07.647-
10:36:07.098; stocks.widget, PhotosReliveWidget, ScreenTimeWidget e
weather.widget ciascuno ucciso due volte con uno spawn fra i due kill;
CalendarWidgetExtension una volta. Boot4: 4 kill in 10:49:35.642-
10:49:58.798, PhotosReliveWidget, ScreenTimeWidget, ShortcutsWidget,
BatteriesAvocadoWidgetExtension una volta ciascuna. Il boot3 usabile ha
dunque piu' kill/respawn del boot2 inutilizzabile: **i watchdog widget non
spiegano da soli la differenza**; un consumo CPU associato non e' misurato.
