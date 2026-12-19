# Risultati integrazione 2026-12-19: SMP a due core, Mali/Metal reale, limite del window server

Data: 2026-12-19, Europe/Rome. Segue
`2026-12-19-clean-build-feedback-and-performance-artifacts.md`. Qui sono
registrati solo esiti di boot e log letti dal telefono; l'impressione
visiva di fluidità/FPS della build finale deve ancora arrivare.

## Multi-core: due core provati

`hakios-tegu-ios272-smp2diag.img`, SHA-256
`11e9a8cfd019d475366c561a4566165416964434d1f85fb165b66aa8709db5d3`,
è stata avviata alle 09:32:04 e il ritorno automatico in Android è
arrivato alle 09:38:59. Il pstore locale è
`pstore-2026-12-19-smp2diag.txt` (359.788 byte).

`ustacks=top` riporta:

```text
[181.171826] top: in the last 181166 ms the processor was busy 128% of the time
[241.174099] top: in the last 60002 ms the processor was busy 198% of the time
```

Il dato oltre il 100% di un core prova che entrambi i processori hanno
eseguito lavoro; il boot è tornato regolarmente, senza panic nel buffer.
Quindi **`cpus=2` funziona** con il loader e il kernel correnti.
Non è stato fatto un test isolato affidabile di `cpus=4`: l'unico avvio
con quattro core provato comprendeva `metal=3` ed è fallito, ma anche il
gemello con due core e `metal=3` è fallito. La causa va cercata nel
window server, non si può attribuirla a `cpus=4`.

## Il backend Mali diretto funziona per Metal, driver e sincronizzazione

Primo avvio `gputest` (SHA-256 `d9802da7…a2893`), 09:39:22–09:46:20:
`metal_test` ha restituito `MTLCreateSystemDefaultDevice() = nil`.
Il driver kernel `HakiosGPU` era attivo, ma Metal cercava il bundle in
`/System/Library/Extensions/HakiosMetal.bundle`, mentre la root montata
lo porta in `/akita/lib/HakiosMetal.bundle`; il primo è un link dangling
nella root persistente. Nessun file persistente è stato modificato.

Correzione: boot-arg
`metal_plugin=../../../akita/lib/HakiosMetal`, accettato dal chiamante
esistente in `MiniIOMobileFramebuffer.cpp`, che fa risolvere a Metal il
percorso `/akita/lib/HakiosMetal.bundle`. Con `gputest2`, SHA-256
`80b8008243fe09f79437eb5946d971037b3ba3b84fa918b475f179169582bfbf`,
avviata alle 09:48:02 e rientrata alle 09:54:56, il pstore
`pstore-2026-12-19-gputest2.txt` mostra:

```text
HakiosMetal: a device for the accelerator port 5123 (made)
HakiosMetal: the GPU: 0xb8a21030 (Mali-G715), through hakios-metal
HakiosMetal: newCommandQueue: a queue of the GPU's
metal_test:   queue made, buffers at GPU addresses 0x100024000 and 0x10012c000, ...
metal_test:   blits: status 4, handler ran, copy ok, fill ok, edges untouched, 98438 us
metal_test:   blits WORK
metal_test:   compute WORKS
```

Passano quindi discovery Metal, device, code, blit con copy/fill e
controllo bytes, e compute `fill_id` compilato e dispatchato sul Mali.
Il test era `cpus=1`, `mali_keep=1`, `metal=1`; non è l'accelerazione
del window server.

## Fix iTensor `1c93e92` integrato nel kernel

Il commit `1c93e921ee817995b29421bd8005b1580969cce2` di iTensor riduce
`ZONE_MAP_VA_SIZE` da 24 a 12 GiB. Lo stesso cambiamento è stato
applicato a:

`xnu-src/xnu-12377.121.6/osfmk/kern/zalloc.c` nella define non-macOS.
Motivo documentato dal donor: i buffer GPU riempivano le due `kmem data
ranges`, poi allocazioni come il journal HFS fallivano e il kernel andava
in panic. Il nostro kernel è stato ricompilato; il binario promosso
`hakios-kernel` ha SHA-256
`c5ce4d6518af108bc22736dcdc00af9fff87576a697a3bba24cf2dcdc68a36dc`.
La procedura di link termina ancora con i noti errori del symbolset
`kextsymboltool`, ma produce il Mach-O eseguibile, come nelle build
precedenti. **`gputest2` ha eseguito proprio questo kernel** e il device
Mali/Metal ha completato i test.

Il kernel include anche il fix BLS del giro precedente e il bundle Mali;
`userland/root.apfs` dell'immagine finale prima del filtro client aveva
SHA-256 `2a38c666116f8462b5f663620d64457e2c2712668f1ab1056792a97d6297a313`.
Non si dichiara ancora di avere esercitato il consumo di memoria GPU fino
a riempire le vecchie zone: il fix è la modifica esatta del donor,
compilata ed eseguita, ma il test YouTube/lungo è futuro.

## `metal=3` a tutti i processi non è utilizzabile su questo stato

Sono state provate entrambe le immagini costruite con il bundle reale e
`metal=3`:

* `hakios-tegu-ios272-usable-metal3.img` (`cpus=4`, SHA-256
  `5d4ba3564cfca7e15aab606b86d0a64e695edd55d7c32813fbd4ba8c893f6552`):
  dispatch 09:56:10, Apple USB 09:56:57, USB sparita/Android di nuovo
  disponibile attorno alle 09:58.
* `hakios-tegu-ios272-metal3-c2.img` (`cpus=2`, SHA-256
  `a1ef9e7e267f260af5bf3fb37b6dfd0a1dc1ed34df347d624a232512aa53abcf`):
  dispatch 09:58:24, Apple USB 09:59:19, USB sparita 09:59:42, Android
  disponibile 10:00:11.

Il ritorno è troppo rapido per essere il `loader_return_after` (non
presente). Il pstore utile è stato sovrascritto dal boot Android; quello
che resta riporta `Reset message: APC Watchdog Early`. La medesima firma
con due e quattro core indica che il problema è esporre il backend
incompleto a tutti i client, non il numero di core. Non è stato possibile
ottenere uno stack del guasto window server da quel pstore.

## Build avviata sul telefono: Metal solo a backboardd

Per non fermarsi a una nuova diagnostica e provare subito il compositing
è stata usata la possibilità già prevista dal plugin:
`HakiosMetal.clients` con il solo nome `backboardd`, insieme a
`metal=1`. Il file è dentro il bundle in `root.apfs` dell'immagine; non
è stata modificata la root persistente. Il root con il filtro ha SHA-256
`f06d485c87b0ecd3bb8b46547fedc799453a03b48552ea6b920b785ba2d240a2`.

**Immagine unica avviata sul telefono:**
`hakios-tegu-ios272-metal-ws.img`, SHA-256
`117b73b4d5a269b889e96fd3f6a919985654592f18bff31041ce49083460c116`.
Argomenti effettivi:

```text
cpus=2 ufs=2 ufs_write=1 root_apfs=ufs_darwin var_hfs=ufs_darwin_data
touchscreen=2 buttons=1 bls_hold=1 mali_keep=1 metal=1
metal_plugin=../../../akita/lib/HakiosMetal
ustacks=top ustacks_at=120 ustacks_ms=60000 ustacks_count=4
ignition_force_dylib_root=cryptex launchd_unsecure_cache=1 usbmux=1
```

Dispatch **10:00:58**. Apple USB è comparsa alle **10:01:50** ed era
ancora presente alle **10:04:04**, oltre due minuti; a differenza delle
due prove `metal=3` non è tornato in Android. Era ancora in esecuzione
quando questa nota è stata scritta. L'uso effettivo del renderer Metal da
parte di backboardd, la fluidità e gli FPS reali devono essere verificati
dal manutentore e in un pstore successivo: la stabilità e la discovery
del device sono documentate, non si anticipa il risultato visivo.

## Batteria, termica ed efficienza

La lettura MAX77779 non è stata integrata in questa sessione. Il
sorgente Android `max77779_fg.c` è stato identificato e il driver attuale
è per un altro chip; l'adattamento di bus, scala, charger USB-C/PD e
pubblicazione `HakiosBattery` richiede modifiche e test dedicati. La
build avviata **non contiene ancora il fix batteria**. Allo stesso modo
non sono stati applicati il routing dei thread in background sugli
efficiency core né le soglie termiche di iTensor: quelle modifiche
dipendono da scheduler e sensori propri e non sono state esposte come
pronte dai riferimenti.

## Pulizia

Nel folder artefatti resta la sola immagine finale `metal-ws`; le
diagnostiche e i candidati falliti/superati sono stati rimossi. Restano
localmente i pstore grezzi delle prove (non pubblici, contengono
identificativi) e il backup originale di 42 file/8 GPT. Gli script /tmp
di questo giro sono stati rimossi. Restano in WSL, perché servono alla
build incrementale: Mesa 26.2.6 estratta e i 13 archivi, la static
library Mali e l'oggetto kernel. WSL usa circa 24 GiB.
