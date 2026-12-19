# Stack iTensor MaliMetal/PanVK compilato per tegu (pronto per il primo boot)

Data: 2026-12-19, Europe/Rome. Questo documento registra una build host
e il confezionamento dell'immagine. **Non dichiara ancora un boot o un
risultato grafico dello stack iTensor sul telefono.**

## Perché si cambia strada

Il test fisico di `hakios-tegu-ios272-metal-ws.img` (backend Mali
diretto HakiOS, con il solo backboardd abilitato) ha dato: lock screen
stabile e tasti Volume funzionanti, ma UI ancora molto lenta, reattività
insufficiente, **sfondo assente e widget di fabbrica bianchi**.
La stabilità non equivale quindi a compositing accelerato usable.

`gpu-issues` sul tracker descrive:

* widget bianchi come fallback quando CMPhoto non riesce a salvare gli
  snapshot HEIC perché VideoToolbox non fornisce l'encoder HEVC e le tile
  session `ests/epti/etil/ecti` non rispondono (`hvc1`, errore -12900):
  il fix registrato per s24-ultra richiede
  `AppleVideoToolboxParavirtualizationDriver` collegato a MediaCodec;
* sfondo/poster che restano neri o bianchi quando il renderer Metal
  richiesto da PosterBoard non riesce a produrre il primo frame.

Queste indicazioni sono di altri port e non sono state ancora verificate
nei log tegu. In particolare non si attribuisce senza prove il sintomo
tegu a CMPhoto finché non ci sarà un pstore della build nuova.

## Cosa è stato compilato dal donor

Sorgenti verificati:

* iTensor `metal2vulkan` `56f0116b985f187de1227090918de1f7b4751fc0`;
* iTensor `malimetal` `c566fa10ef2be7b265633299d66b501433988f15`;
* iTensor `mesa` `d3e552f835593e58cfb6a24a238fdb58fd3a45c9`;
* `mali-kmod` `d7b821f2308606c64562e94c5923fc5bebbece56` (solo header
  ABI per compilare lo shim libdrm e come riferimento);
* il driver kernel eseguito resta il nostro `HakiosGPU` Panthor già
  funzionante in gputest2, con il fix `ZONE_MAP_VA_SIZE` di iTensor.

Componenti costruiti in WSL:

1. **Bridge Rust metal2vulkan**, target `aarch64-apple-ios` (rustc 1.100,
   LLVM21 `llvm-as` per i fixture AIR, iPhoneOS16.5 SDK), profilo release
   senza LTO per contenere RAM: `libnative_metal_bridge.a`, 309.713.448
   byte, SHA-256
   `2f3c9a0feb412cde6fbe01e5077c0ee176b2495f4b4378cb4ed712aa88376447`.
   Il ramo iTensor contiene già le correzioni iOS 27; non è stato
   applicato retroattivamente il vecchio elenco di patch AdrenoMetal.
2. **Mesa host**: LLVM21, SPIRV-LLVM-Translator21, SPIRV-Tools, libdrm,
   libclc di Ubuntu; costruiti `mesa_clc`, `vtn_bindgen2`,
   `panfrost_compile` e PanVK host.
3. **PanVK iOS**: `libvulkan_panfrost.dylib` arm64-ios linkato con clang21
   e ld64.lld21; lo script ha riscritto 8137 import weak in lookups
   interni e rifatto il cdhash, `MESA-IOS-EXIT=0`. Copia nel bundle
   SHA-256
   `c632b2fd68509d517408df9167da5480e21742af128cd0bd9910231a85b3b636`.
4. **Plugin NativeMaliMetal**, compilato per il nostro nome classe
   `HakiosMetalDevice` e bundle `HakiosMetal.bundle`; il codice è quello
   iTensor, non il backend diretto `hakios-metal`. I simboli/DWARF sono
   stati rimossi e la firma ad hoc rifatta con ldid del toolchain.
   SHA-256 del file strippato:
   `3d9d86c16f509c0cee16c4f63cdb40796e878e8637ab4ae691aeecef4eae30f7`.

## Immagine pronta da avviare

Il bundle finale contiene `HakiosMetal` (28,7 MB prima dello strip,
21 MB dopo), `libvulkan_panfrost.dylib` (18,9 MB) e Info.plist con
classe `HakiosMetalDevice`. È dentro `root.apfs` del boot RAM.

Per rientrare nel limite XNU di 66.060.288 byte del payload, la copia
RAM esclude **solo `fw/aoc.bin` (28 MB)**, firmware dell'AoC che la
configurazione tegu lascia comunque spento. L'originale resta in
`fw-aoc`/`fw-gpu` e la partizione persistente non è stata toccata.
Senza quel taglio il payload era 74.366.632 byte; dopo il taglio è
43.994.792 byte. `root.apfs` finale: 21.057.536 byte, SHA-256
`04135916a915cc879c80cbb0035d64e7f4952c8c569c04f29b34b1327911c9fb`.

**Immagine:** `hakios-tegu-ios272-itensor.img`, 64 MiB, SHA-256
`743da05b5ebfa12b050b92945c79009c5c9027ac7f0f6b3d3f17500344aefa41`.
Argomenti:

```text
cpus=2 ufs=2 ufs_write=1 root_apfs=ufs_darwin var_hfs=ufs_darwin_data
touchscreen=2 buttons=1 bls_hold=1 mali_keep=1 metal=1
metal_plugin=../../../akita/lib/HakiosMetal
ignition_force_dylib_root=cryptex launchd_unsecure_cache=1 usbmux=1
```

`HakiosMetal.clients` elenca backboardd, iconservicesagent, PosterBoard
e WidgetRenderer_Default. `metal=1` è solo il gate di discovery del
nostro MiniIOMobileFramebuffer; il plugin iTensor non usa i livelli del
vecchio plugin diretto per decidere il renderer.

Al termine questo telefono era ancora in iOS sulla vecchia immagine
`metal-ws`, quindi **la nuova immagine è pronta ma non ancora avviata**.
Serve riavviarlo in Android/Fastboot per `fastboot boot` RAM-only.
Dopo l'avvio dovranno essere letti i log di NativeMaliMetal/PanVK e
verificati fisicamente sfondo, widget, fluidità e FPS. Il fix batteria e
la termica non sono stati integrati in questo passaggio.

## Tentativi di boot: immagine non avviata

Dopo il riavvio in Fastboot, `fastboot boot` della prima immagine
(`743da05b…efa41`) ha risposto `Booting OKAY` ma l'USB è ricomparso
come Android Bootloader Interface invece di Apple. Ripetuto il
19-12-2026 alle 13:06:50: stessa firma, bootloader di nuovo presente
dopo pochi secondi. La vecchia `metal-ws` è stata avviata subito dopo e
ha enumerato Apple USB (13:09:30), quindi il dispositivo è sano e il
difetto è specifico della nuova immagine.

Per escludere il percorso mancante `fw/aoc.bin` è stata rigenerata una
seconda immagine con quel file come segnaposto vuoto (init.c prevede
esplicitamente un'immagine senza aoc.bin; l'AoC è comunque disabilitato).
Nuovo SHA-256:
`b025aebd10180b1e3524f3c6ba86680a32261d4c531a0aa7d39213b0c62af8b2`.
`check-image.sh` conferma APFS pulito e tutti i 793 entry riletti uguali.
Avvio del 19-12-2026 alle 13:13:05: stesso esito, di nuovo Fastboot,
nessuna enumerazione Apple. **Lo stack iTensor/PanVK è compilato e
confezionato, ma non è ancora stato eseguito sul telefono.** La causa
del rifiuto prima di Apple USB è da individuare (U-Boot/loader/payload
più piccolo); il segnaposto AoC non l'ha risolta. Non ci sono risultati
di fluidità, sfondo o widget da questa build.
