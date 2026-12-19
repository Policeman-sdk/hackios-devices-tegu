# iTensor puro su tegu: primo kernel eseguito, panic zalloc anche con un core

Data: 2026-12-19. Dispositivo: Google Pixel 9a (`tegu`), iOS 27.2 n104.

## Catena compilata

L'albero separato `/home/emanu/tegu-build/itensor-pure` usa il ramo `kernel`
di `appmeloncreator/iTensor` al commit `9362f0f` e `malimetal` a `3b3d400`.
Il pacchetto device `tegu` e' registrato con `tools/device.py`; `make kernel`
e `arch/arm64/boot/build.sh` sono riusciti. `loader.efi` e' stato compilato
dell'identita' iPhone n104 estratta da `DeviceTree.n104ap.im4p`; il payload
generato con `tools/image.py` dichiara l'identita' Apple nel manifest.

Per il solo boot minimo, il wrapper U-Boot tegu carica in RAM un HKUB con il
loader e il payload XNUP di iTensor. Non uso il loader HakiOS dentro il
container. La catena grafica nativa non e' stata modificata.

## Esiti misurati

| Test | Cmdline rilevante | Esito |
| --- | --- | --- |
| payload iTensor nativo, `phone_first` personalizzato | `cpus=2 gpu=0 metal=0 loader_return_after=240` | kernel restituisce il riepilogo; `cpu_signal_all failed. cpu1 ret=5 proceed`; panic a circa 38,63 s |
| stesso payload, solo core 0 | `cpus=1 gpu=0 metal=0 loader_return_after=240` | kernel restituisce il riepilogo; panic a circa 38,61 s, senza errore cpu1 |

Le immagini RAM provate erano `hakios-tegu-ios272-itensor-pure-first.img`
(`cpus=2`) e la variante `cpus=1` con SHA-256
`bb4794d2fa18ad4c25d575e06df1ba776957aaef8ab7875442c1115c28c89608`.
Entrambe sono rientrate in Android. Non sono state eseguite scritture
permanenti sul telefono.

Il riepilogo del test `cpus=1` (fotografia locale del telefono, non pubblicata)
mostra:

```text
kernel returned: log at 883e40e00, 15681 bytes
[38.613135]: PMRD: PowerChangeDone: ON_STATE->ON_STATE
panic(cpu 0 caller 0xfffffff007d51bd0)
zalloc ... element modified after free (off:0, val:0x0000000040000000, sz:24, ...)
Kernel text base: 0xfffffff007004000
```

Nome della zona e puntatore non sono interamente leggibili nella fotografia;
il testo e' stato verificato con la stringa corrispondente nel kernel.
`kernel returned` e' presente nel `pstore`, ma il buffer contiene soltanto il
tail U-Boot e non il testo completo del riepilogo.

## Simbolizzazione

`llvm-symbolizer` sul Mach-O `.unstripped` della build, prendendo l'indirizzo
runtime completo, risolve il chiamante del panic:

```text
0xfffffff007d51bd0 -> zalloc_uaf_panic
```

La funzione identifica quindi il rilevatore di un elemento modificato dopo la
free; non e' la funzione che ha corrotto la memoria. Gli altri LR trascritti
dalla fotografia non sono abbastanza leggibili per una attribuzione affidabile
e non vanno usati come prova contro un singolo driver.

## Conseguenze

- il solo `cpus=1` elimina l'errore PSCI/CPU1, ma non il panic: il SMP non e'
  la causa primaria;
- il panic avviene con `gpu=0 metal=0` e gli altri driver richiesti spenti;
- non esistono ancora log che attribuiscano la corruzione a Mali, touch o
  all'userland;
- prima di altri cambi alla GPU serve recuperare il log completo del kernel,
  simbolizzare il backtrace e correggere la corruzione di base.

Stato tracker/iTensor: nessuna nuova marca `works`; il boot minimo iTensor puro
resta non riuscito.
