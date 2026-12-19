# Build pulita: riscontro fisico; artefatti pronti per test SMP e Mali

Data: 2026-12-19, Europe/Rome. Questa nota separa ciò che è stato
osservato dall'utente sul telefono da ciò che è soltanto compilato e
ancora da avviare.

## Build pulita provata sul Pixel 9a

`hakios-tegu-ios272-clean.img`, SHA-256
`28d95df159e5bdac990e14de449197c8dc45a0c70e75b39749ffcaca15acc5c0`,
è stata avviata RAM-only alle 09:09:17; Apple USB è comparsa alle
09:10:05. Argomenti: `QUIET=1`, `touchscreen=2`, `buttons=1`,
`bls_hold=1`, senza `OSLOG` diagnostico e senza `loader_return_after`.
La build pulita non è stata modificata da questo giro.

Il manutentore riporta, dopo pressioni fisiche reali:

* **Volume e Power funzionano**. Questo conferma anche il consumo
  userland dei record GPIO nel nuovo avvio, che il solo log del driver
  non dimostrava.
* **La UI rimane troppo lenta** per usare e testare comodamente i tasti.
  Il collo di bottiglia è quindi ancora presente anche senza respring e
  senza il logging diagnostico.
* **Batteria mostrata sempre scarica**, anche mentre il telefono è in
  carica e quando ieri era carico. Il dato è del manutentore ed è un bug
  reale della UI/batteria, non una lettura di questo documento.

Al momento della preparazione dei test sotto il telefono è ancora in
iOS; il pstore di questo avvio sarà disponibile solo dopo il riavvio.

## Perché la batteria risulta scarica

La configurazione di tegu lascia spenti sia `CONFIG_HAKIOS_BATTERY` sia
`CONFIG_HAKIOS_AKITA_BATTERY`. Gli hook di `inject_sb.c` leggono
`kern.hakios.battery_soc` e lo trasformano in `UIDevice.batteryLevel`,
stato di carica e bolt; senza un provider kernel i valori utili per la UI
non arrivano. Non è quindi una batteria fisicamente scarica: il telefono,
in Android, prima del test era al 30% e `AC powered: true`.

Il driver `hakios.akita_battery.c` già presente non è un innesto per
tegu: è scritto per il **MAX77759 del Pixel 8** sul suo bus
`10cb0000`, mentre la documentazione hardware del port indica in tegu un
**MAX77779** su `hsi2c6 0x108d0000`, con il carburante/charger da
adattare. Non è dimostrato che basti abilitare il simbolo di
configurazione, e non è stato fatto.

Inventario delle fonti:

* il fork originale `3kierz/hackios-devices-tegu` è ancora a
  `ed872443`, lo stesso commit da cui nasce questo fork; non ha un fix
  nuovo da prendere;
* `Martinvlba/hakios-xnu-kernel` `akita-port` è ancora a `6cd8689`, il
  nostro stesso pin;
* nel ramo kernel iTensor esaminato (`bc4a2a8a`), il driver batteria
  presente (`drivers/board/battery.c`, `BoardBattery.cpp`) legge una
  cache di stato del firmware/UEFI o dell'ADSP, non un accesso diretto
  al MAX77779 di tegu. Portarlo richiederebbe anche il corrispondente
  contratto loader/firmware e resta un lavoro hardware-specifico.

**Correzione batteria: diagnóstico fatto, fix non ancora applicato.**

## Multi-core CPU: pronto il primo test isolato

Il loader non ha un divieto fisso a più core: `cpus=1` viene aggiunto
solo quando il payload non contiene `cpus=`/`cpumask=`; con un valore
maggiore crea nel device tree i core PSCI spenti, e CONFIG_CPUS=8 è già
attivo. I test vecchi documentavano core secondari che non entravano;
non risultano test recenti dopo le patch del loader.

Preparata l'immagine separata `hakios-tegu-ios272-smp2diag.img`,
SHA-256
`11e9a8cfd019d475366c561a4566165416964434d1f85fb165b66aa8709db5d3`,
con **`cpus=2`** (un solo core secondario in più, scelta conservativa),
`touchscreen=2 buttons=1 bls_hold=1`, `ustacks=top` a 120 s e ritorno
automatico a 300 s. Non è ancora stata avviata. Se il secondo core non
entrasse, il log del loader/kernel e il ritorno diagnostico dovranno
dire perché; non si deve presumere che due core siano già funzionanti.

## Mali-G715/Metal: compilato e linkato, runtime ancora da provare

Attività host completate in WSL:

1. installato `meson 1.10.1` e `python3-mako` (Mesa richiedeva anche
   PyYAML, già presente);
2. `tools/mesa/pan/mk-pan-ios.sh` con `ARCH=arm64e` ha prodotto
   **13 archivi** Mesa/Panfrost in
   `xnu-deps/build/mesa26/build-ios-arm64e/out-ios-arm64e` (`archives`
   e `cflags` scritti);
3. `make -C hakios-metal ios-mali HAKIOS=... ARCH=arm64e` ha prodotto
   `hakios-metal/out/ios-mali-arm64e/libhakios-metal.a` (17 MiB,
   SHA-256 `4f467f348ccf2fba34268b84a5d12916f53a7a1ab0642b59055bfcf6f1b3ff07`);
4. ricostruita la userland pulita con `HAKIOS_METAL_OUT=ios-mali`,
   `BIG_IN_ROOT=1` e senza OSLOG. Il log dice
   `HakiosMetal with hakios-metal (../hakios-metal/out/ios-mali-arm64e)`.
   Il bundle reale `HakiosMetal` è **11.820.976 byte**, SHA-256
   `cad4fec9a33f4a4c4de5b264c1d02c8bb660bd944ea50cb2d81f013218acf1e5`,
   ed è dentro `root.apfs` (38.170.624 byte, SHA-256
   `fa0f10fb3536245f612f4058c121cb84e6ca2e6447776ec93c20606d004d0874`).

La prima ricompilazione senza `BIG_IN_ROOT=1` aveva lasciato il bundle
grande in `userland/big`, con un link che un boot RAM senza immagine di
sistema non avrebbe risolto. È stata scartata e rifatta: la verifica
finale mostra il bundle come file regolare dentro `userland/root/lib/`.
Anche il plugin precedente nella build pulita di riferimento era lo stub
da 105 KB, non questo bundle.

### Immagine di test pronta, non ancora eseguita

`hakios-tegu-ios272-gputest.img`, SHA-256
`d9802da7fea309f6d0f90347f6d8cb666a965413780d33847282903dc2aa2893`,
è costruita sopra il root con il bundle reale e il job
`rc.jobs.metalmali`. Argomenti:

```text
QUIET=1 cpus=1 ufs=2 ufs_write=1 root_apfs=ufs_darwin
var_hfs=ufs_darwin_data touchscreen=2 buttons=1 bls_hold=1
mali_keep=1 metal=1 ustacks=top ustacks_at=120 ustacks_ms=60000
ustacks_count=3 ignition_force_dylib_root=cryptex launchd_unsecure_cache=1
usbmux=1 loader_return_after=300
```

È un **primo test controllato**: `metal=1` espone il device solo a
`metal_test`, che prova buffer/blit attraverso il backend Mali e HakiosGPU,
mentre il window server resta software. Non è ancora l'immagine con
`metal=3` per CoreAnimation accelerato: quella seguirà solo se questo
test darà esito positivo. Non si dichiara quindi alcun fps o
accelerazione GPU finché non ci saranno il log del telefono e la prova
fisica.

## Stato degli artefatti e prossimo ordine

Nel folder locale `tegu-artifacts\` restano solo le tre immagini utili:
build pulita di riferimento, test `smp2diag` e test `gputest`. Le
dipendenze e gli archivi Mesa sono nella build WSL; l'archivio sorgente
`.tar.xz` ridondante, gli script temporanei e i log di questo giro sono
stati rimossi. Backup originali e toolchain non sono stati toccati.

Prossimo passo, appena il Pixel torna in Android: avviare prima
`smp2diag`; al rientro leggere quanti core hanno partecipato e i tempi
CPU, poi avviare `gputest` e leggere i log Mali/HakiosMetal. Solo un
esito positivo autorizza il passaggio all'immagine con `metal=3`.
