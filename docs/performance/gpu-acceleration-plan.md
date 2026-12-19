# Prestazioni grafiche tegu: stato misurato, codice già presente e percorso Mali-G715

Data: 2026-12-19. Nota di analisi e piano; non dichiara ancora alcuna
accelerazione funzionante su tegu.

## Perché la UI è lenta oggi

Il boot del 2026-12-19 misurava **un solo core** (`cpus=1`) occupato al
74-99%, con `backboardd` fino al 26,1%, SpringBoard fino al 20,8% e
`kernel_task` fino al 13,5%. Il framebuffer alternava burst a 31-34 fps a
periodi a 0 fps. Il successivo `bls_hold=1` ha eliminato i respring, non
la causa del carico grafico. Quei numeri venivano dal boot diagnostico:
la nuova build pulita non è ancora stata misurata fisicamente.

La build pulita `hakios-tegu-ios272-clean.img` (SHA-256
`28d95df159e5bdac990e14de449197c8dc45a0c70e75b39749ffcaca15acc5c0`)
contiene l'hold BLS e i tasti ma i suoi boot-arg non includono `mali`,
`mali_keep` o `metal`. Quindi il renderer resta quello software.

## Cosa c'è già nel nostro fork (da riusare prima di riscrivere)

Il checkout WSL `hakios-xnu-kernel`, esaminato il 2026-12-19, contiene:

* `xnu-src/xnu-12377.121.6/bsd/dev/hakios.akita_mali.c` (130.348 byte):
  bring-up G715 con firmware `fw-gpu/mali_csffw-r54p2.bin`, reset, L2,
  firmware MCU, job/compute e interruzioni; comprende la modalità
  `mali_keep=1` che mantiene la GPU accesa per il servizio.
* `xnu-src/xnu-12377.121.6/iokit/Kernel/hakios.akita_gpu.cpp` (60.648 byte):
  `HakiosGPU` e `HakiosGPUUserClient`, interfaccia Panthor (VM, BO, gruppi,
  code, submission, sync object, tiler heap) e attese del display sui
  buffer GPU. Il commento del sorgente dichiara inoltre limiti espliciti:
  mancano sync file, interruzioni per l'attesa e recupero dei gruppi in
  fault. Non è stato ancora fatto un test funzionale su tegu.
* `hakios-metal/src/mali/c_api_mali.cpp` (365.106 byte): backend Mali
  nativo, con compilatore AIR→NIR→Panfrost e molte funzioni Metal; il
  sorgente contiene anche `hakios_metal_cb_draw`, non solo blit/compute.
  Il README di `hakios-metal` descrive soprattutto Adreno e una fase
  precedente del Mali: non è una fonte aggiornata sullo stato del backend.
* `tools/mesa/pan/mk-pan-ios.sh`: cross-build arm64e dei soli archivi del
  compilatore Mesa/Panfrost (Mesa 26.2.6) usati da `make ios-mali`.
* `MiniIOMobileFramebuffer.cpp`: con `metal=1` pubblica sull'acceleratore
  `MetalPluginName=HakiosMetal` (nome sovrascrivibile con `metal_plugin`)
  e `MetalPluginClassName=HakiosMetalDevice`.

Perciò **non è vero che manchi tutto il codice Mali**. Manca però la
build/link del backend e la verifica sul nostro hardware:

* `xnu-deps/build/mesa26` non esiste, quindi `make ios-mali` non ha ancora
  prodotto `hakios-metal/out/ios-mali-arm64e/libhakios-metal.a`.
* `userland/obj/HakiosMetal` è 105 KB, il solo plug-in senza backend;
  il log di build pulita dice `HakiosMetal from ../hakios-metal/plugin`,
  non `HakiosMetal with hakios-metal`.
* Nel percorso di build manca `meson` (`ninja` è presente).
* Nessun test della GPU risultava eseguito su tegu prima di questa nota.

Questa è la via potenzialmente più corta: compilare gli archivi Panfrost
già previsti, compilare `ios-mali` in `hakios-metal`, ricostruire la
userland con `HAKIOS_METAL_OUT=ios-mali`, poi provare separatamente il
driver con boot-arg Mali e solo dopo esporre `MetalPluginName` a
CoreAnimation. Tutto deve essere verificato con log, non dato per
funzionante perché il codice esiste.

## Cosa offre il donor iTensor e cosa integrare se serve

Riferimenti verificati il 2026-12-19 con `git ls-remote`:
`appmeloncreator/iTensor` main `ae97e97a`, malimetal `c566fa10`,
mali-kmod `d7b821f2`, metal2vulkan `56f0116b`; il ramo kernel era
avanzato a `bc4a2a8a` rispetto al pin `cc9e5c22` di `REFS.md`. È lo
stesso Tensor G4 e la stessa Mali-G715 MC7 di caiman, non un'altra GPU;
questo rende i registri e il firmware di riferimento pertinenti, ma non
dimostra ancora nulla sul nostro tegu.

Il README del donor dichiara su caiman: boot da flash, GPU/Metal su
Vulkan, Photos e Notes, circa 60 fps in UI/app opening. È un risultato
riportato dal donor, non una nostra misura.

### Stack completo MaliMetal/PanVK del donor

```
backboardd → aggancio acceleratore → NativeMaliMetal plugin
  → metal2vulkan (Rust) → libvulkan_panfrost (Mesa PanVK)
  → emulazione libdrm/Darwin → servizio kernel Panthor
  → Mali-G715 CSF
```

Componenti e confini:

* `kernel` ramo iTensor `bc4a2a8a`, `drivers/iokit/ZumaMali.cpp` (196 KB):
  driver completo Ken-u/Ken-u Mali adattato a zumapro, con ABI condivisa
  `mali_uapi.h` (hash SHA-256 parziale `53fad8f4d8dd8156`, identica al
  ramo `mali-kmod`).
* Lo stesso driver aggiunge ciò che il nostro servizio attuale in gran
  parte non fa: `IOAcceleratorES`/`AGXAccelerator` dinamico, proprietà
  `MetalPluginName=NativeMaliMetal`, `MetalPluginClassName=
  NativeMaliMetalDevice`, lista `NativeSandboxGrantProcess` per
  backboardd/SpringBoard/PosterBoard/widget, `mali_gpu_addon()` e fence
  del display (`mali_fence_take`/`mali_fence_done`). I suoi boot-arg sono
  `kmali=N`, `mali-metal`, `mali-grant`, `mali-plugin-grant`, non gli
  `mali*` del nostro port.
* `mali-kmod` è la base del driver (stesso `mali_uapi.h`); non è da
  copiare ciecamente perché il nostro `hakios.akita_mali.c` è già adattato
  a HakiOS/tegu, con GIC e gestione display/surface proprie.
* `malimetal` (BSD-2-Clause-Patent per l'originale): plugin
  `NativeMaliMetalPlugin.mm`, bridge Rust, shim `darwin-drm` che traduce
  ioctl DRM in chiamate sul user client; contiene già commenti e
  adattamenti ``HakiOS caiman''. Il README del ramo parla ancora di
  Mali-G610 su EVB10, mentre il codice cita caiman/G715: usare il codice
  e i commit, non il solo titolo del README.
* `metal2vulkan` (GPL/LGPL; runtime Rust separato) e
  `libvulkan_panfrost.dylib` (Mesa MIT con patch PanVK) vanno trattati
  come componenti distinti e con i rispettivi obblighi di licenza. Il
  ramo `main` conserva `tools/build/mmios.sh`: compila PanVK con
  chained fixups, bridge e plugin come bundle `HakiosMetal` con classe
  `HakiosMetalDevice`, poi esegue pacstrip/arm64e e ldid ad hoc. Gli
  output binari non sono nel git donor: vanno ricostruiti.

### Confronto delle due strade

| | Backend Mali nativo HakiOS già nel fork | Stack MaliMetal/PanVK di iTensor |
|---|---|---|
| Codice presente localmente | sì, ampio; parte Metal recente | cloni di riferimento in WSL, non integrati |
| Compilatore shader | AIR→NIR→Panfrost, Mesa 26.2.6 | PanVK/Mesa 26.3.2 + patch donor |
| Bridge / runtime | diretto nel plug-in HakiOS | Rust metal2vulkan + PanVK + shim libdrm |
| Driver kernel | `HakiosGPU` panthor già in albero | driver Ken-u completo + aggancio Metal/addon |
| Lavoro immediato | generare archivi Mesa, compilare libreria, linkarla e provare | ricostruire toolchain/output PanVK+bridge, integrare driver e bundle |
| Rischio | copertura Metal/rendering e performance non ancora misurate su tegu | più parti mobili e licenze; driver donor chiede arg/API propri |
| Evidenza esterna su GPU uguale | commenti di sviluppo su Pixel 8a, non nostro test | risultato riportato su caiman |

Scelta consigliata: **provare prima la via diretta già nel fork**, perché
richiede meno componenti nuovi e meno obblighi di licenza. Tenere iTensor come riferimento per il
driver completo e per l'aggancio `AGXAccelerator`/grant/addon; passare a
MaliMetal/PanVK se dal backend diretto emergono funzioni CoreAnimation
mancanti o fps insufficienti.

## Ordine operativo proposto

1. Chiudere la prova fisica della build pulita già pronta: stabilità lock
   screen, HUD Volume, Power/wake e misura visiva del lag. Non attribuire
   ancora a GPU un miglioramento dovuto solo alla soppressione di OSLOG e
   respring.
2. Offline, senza toccare il telefono: installare `meson` e lanciare
   `tools/mesa/pan/mk-pan-ios.sh` con `ARCH=arm64e`; compilare
   `hakios-metal` con `make ios-mali HAKIOS=<tree> ARCH=arm64e`; verificare
   che la static library esista e che il plug-in linki davvero il backend
   (`HakiosMetal with hakios-metal`, non il solo stub da 105 KB).
3. Ricostruire una userland con `HAKIOS_METAL_OUT=ios-mali`, senza OSLOG.
   Conservare una variante di imaging separata: non modificare l'immagine
   pulita già pronta per la prova utente.
4. Sul telefono, in boot RAM-only bounded: prima `mali=N` a passi con log
   (identità G715/firmware/MCU/lavoro), poi servizio + Metal. Serve una
   verifica di un lavoro GPU reale e dei suoi tempi prima di abilitare il
   plugin al window server. Se i test di queue/BO/display del driver
   falliscono, confrontare con `ZumaMali.cpp` del donor e portare solo i
   blocchi mancanti.
5. Misurare frame/tempi `MiniIOMobileFramebuffer`, CPU per processo e
   `tl:p/tl:w`; confrontare con la baseline software pulita. Solo risultati
   sul tegu entrano in tracker/evidenze come funzionanti.

Ottimizzazione CPU parallela a basso costo, da provare separatamente:
oggi il kernel viene avviato con `cpus=1`; più core A520 sarebbero un
guadagno anche senza GPU. I primi test multi-core documentati nel port
avevano però core che non entravano, quindi non inserire `cpus>1` nella
prima prova grafica: isolare la variabile e verificare i log.

Ultimo, non dimenticato: `bls_hold=1` evita l'abort ma la transizione
CoreBrightness/backboardd→BacklightServices resta da completare davvero;
questo lavoro è indipendente dal backend grafico e può procedere dopo la
stabilizzazione misurata.
