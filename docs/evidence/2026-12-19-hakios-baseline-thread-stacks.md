# HakiOS baseline cpus=2: stack mirati di backboardd e SpringBoard

Data: 2026-12-19. Dopo il profiling `top`, che mostrava ~194-198% di carico
su due core, e il test `cpus=4` senza aumento percepito di reattivita',
raccolgo stack per-thread con `ustacks` del kernel HakiOS.

## Backboardd / CoreAnimation render-server

Immagine `hakios-tegu-c2-stack-backboardd.img`, SHA-256
`e40316b0824911954738eb27e5a2054426f69cce3c2ad81e859a5b4d3189f333`.
Argomenti: baseline `cpus=2`, `metal=1`, `loader_return_after=240`,
`ustacks=backboardd ustacks_at=210 ustacks_ms=5000 ustacks_count=3
ustacks_tname=render-server`.

Dispatch 20:05:06, Apple USB 20:05:49, rientro 20:11:17. Pstore 355009 byte.
Trovato **un solo thread**, `0x1e4 "com.apple.coreanimation.render-server"`,
in tre campioni a uptime 254.096, 259.097, 264.098 s, slide shared cache
`0xee0000`. I primi tre campioni hanno lo stesso stack:

```text
0x23dad00dc 0x18141e548 0x18141bedc 0x185247ab0 0x18528e844
0x1851cb29c 0x18528e708 0x1851d85f0 0x18536a124 0x1851d8614
0x1851d7fc8 0x18523c7b4 0x18523c878 0x1851cd1b8 0x185566160
0x18141f01c
```

Nel terzo campione gli ultimi frame cambiano leggermente:
`0x18523c7b4 0x18523c878` sono sostituiti da
`0x185366c38 0x1851ccf48`, poi restano `0x185566160 0x18141f01c`.
Il thread non e' marcato `(running)` nei campioni. Il primo indirizzo
`0x23dad00dc` non e' nell'intervallo della shared cache; richiede la mappa
delle immagini (rootfs/HakiOS), non basta la cache dyld.

## SpringBoard

Immagine `hakios-tegu-c2-stack-springboard.img`, SHA-256
`6026cd5cd3084d4bbab5786698613b8dca707fbc81ed0c2201a288f5bca6cc85`.
Argomenti: baseline `cpus=2`, `metal=1`, `loader_return_after=240`,
`ustacks=SpringBoard ustacks_at=210 ustacks_tname=* ustacks_threads=32
ustacks_ms=5000 ustacks_count=2`.

Dispatch 20:11:39, Apple USB 20:12:22, rientro 20:17:24. Pstore 354914 byte.
Primo campione: `ustacks: SpringBoard[10] 32 threads, shared cache slide
0xbab8000, uptime 254.077`. Sono presenti 32 thread, alcuni `(running)` e
alcuni con nome (`SBWiFiManager callback thread`,
`com.apple.CoreMotion.MotionThread`, `CommonUtilities-WiFi-Thread`).
Il pstore contiene anche il secondo campione (`ustacks: SpringBoard` count 4
comprende le righe con prefisso).

Esempi di stack grezzi del primo campione:

```text
thread 0xda:
0x2486a1cd4 0x2486a5308 0x2486a5228 0x2486a5074 0x18c0ef45c
0x18c0ee428 0x18c0ef7e4 0x238ffef24 0x1902c4aa4 0x232db8030
0x18bf40524 0x0
thread 0x133 (running):
0x2486a1cd4 0x2486a5308 0x2486a5228 0x2486a5074 0x1bae9f89c
0x1bae9fce8 0x18c06bae0 0x19b925c18 0x19b944568 0x19b926860 ...
```

Tutte le 128 righe `thread 0x` e i 4 header sono nel pstore locale
`pstore-2026-12-19-baseline-c2-stack-springboard.txt`; il file non e'
committato perche' contiene log del dispositivo. Non ci sono ancora nomi di
funzione e quindi non si attribuisce il lag a SpringBoard o al render-server.

## Simbolizzazione

`oneios-tool sym --dsc <cartella n104> --slide 0xee0000 --index
/home/emanu/tegu-build/dsc-index <addresses>` tenta di costruire l'indice ma
si ferma con:

```text
image 0 (/usr/lib/libobjc.A.dylib): no dyld_shared_cache_arm64e.symbols file
```

Anche `--no-index` richiede lo stesso `.symbols`. Quindi la cache e' presente
ma mancano le tabelle di simboli attese dallo strumento. Prossimo passo:
generarle/estrarle con gli strumenti dyld esistenti, oppure risolvere gli
indirizzi con i simboli delle dylib/app dal rootfs; poi mappare anche
`0x23dad00dc` che non e' nella shared cache. Solo dopo si puo' dire in che
funzione esatta gira il render-server e se e' un loop di rendering software o
un'attesa.

## Simbolizzazione esterna riuscita

Il file `.symbols` della cache n104 non e' fornito nella cartella HakiOS. Ho
creato in locale una tabella locale **vuota** valida (header `local_off=0x100`,
zero entry) per far leggere a `oneios-tool` le tabelle di simboli **esportati**
delle immagini. Non e' una tabella di simboli locali recuperata: quindi i nomi
`<redacted>` restano non risolti. Il file derivato e' solo nell'albero di build
locale, non nel repo.

Comando: `oneios-tool sym --dsc <24B119__iPhone12,1> --no-index --slide
<slide> <indirizzi>`.

Render-server (`slide 0xee0000`), primi frame:

```text
0x23dad00dc  libsystem_kernel.dylib   ___psynch_mutexwait + 0x8
0x18141e548  libsystem_pthread.dylib  <redacted> + 0x54
0x18141bedc  libsystem_pthread.dylib  <redacted> + 0xd8
0x185247ab0  QuartzCore               <redacted> + 0x3c
0x18528e844  QuartzCore               <redacted> + 0x114
...
0x185566160  QuartzCore               <redacted> + 0x20
0x18141f01c  libsystem_pthread.dylib  __pthread_start + 0x88
```

Quindi il render-server campionato **e' fermo su un mutex pthread**
(`__psynch_mutexwait`), non sta bruciando CPU in un loop di rendering. Questo
spiega perche' non era `(running)`. Non dice ancora **quale** thread possieda il
mutex o se il blocco sia fisiologico: i frame QuartzCore sono simboli locali
redatti, servirebbe la tabella locale completa.

SpringBoard (`slide 0xbab8000`), esempi:

```text
thread 0xda: mach_msg2_trap -> mach_msg2_internal -> mach_msg_overwrite
             -> mach_msg -> libdispatch
             -> xpc_connection_send_message_with_reply_sync -> BoardServices
thread 0x15b (running): ulock_wake -> libsystem_platform
             -> libobjc A.dylib -> _objc_lookUpImpOrForward
thread 0x1e4: thread start_wqthread
```

Questi sono thread in attesa normale su IPC/ulock o lookup Objective-C; non
sono una prova di rendering software in spin. Quadro finora: con cpus=2 entrambi
i core saturano, ma il render-server campionato e' in attesa su un mutex.
Prossimo passo: tabella `.symbols` locale completa (o disassemblaggio/caller
dei frame QuartzCore) per nominare il lock e l'eventuale detentore.

## Conferma: tutti i thread di backboardd

Immagine `hakios-tegu-c2-stack-backboardd-all.img`, SHA-256
`1a089c59f5e652eac0ee82eac62e32ba1893d6c95755c1894d0a5746d4f9d8a0`.
Argomenti: baseline `cpus=2`, `metal=1`, `loader_return_after=240`,
`ustacks=backboardd ustacks_at=210 ustacks_tname=* ustacks_threads=32
ustacks_ms=5000 ustacks_count=2`.
Dispatch 20:25:09, Apple USB 20:25:52, rientro 20:31:21. Due campioni,
17 thread per campione, slide `0x3b98000`.

I tre thread marcati `(running)` sono tutti worker idle del thread pool:

```text
0x1840d3908 -> _start_wqthread + 0x0
0x1840d4284 -> __pthread_wqthread + 0x170
0x240781a80 -> ___workq_kernreturn + 0x8
```

Il render-server (`thread 0x1cf`) ha lo stesso inizio dello stack precedente:
`___psynch_mutexwait` -> `libsystem_pthread` -> QuartzCore. Anche
`display.primary`, `frameinfo.primary`, `asynchronous` e `akita input` sono
in attesa su IPC/mutex/input, non marcati running in questi campioni.

Disassemblando il call-site QuartzCore al ritorno `0x187effab0` (slide
`0x3b98000`, quindi unslid `0x184367ab0`) si trova la chiamata
`bl 0x18813b850`, un trampolino con GOT `0x1e1f5b750`. Decodificato il
chained pointer, il target e' `_pthread_mutex_lock`. La chiamata successiva
al ritorno usa `_pthread_mutex_unlock`; sono quindi un lock/unlock ordinari
attorno a un oggetto QuartzCore dell'offset `[x19,#96]`.

Conclusione misurata: **il render-server e' in attesa su `_pthread_mutex_lock`
in QuartzCore; nessun altro thread backboardd era running in quei campioni**.
Il detentore non e' quindi identificato tra i running di backboardd. Puo'
essere un thread backboardd non running che detiene il lock, un lock
condiviso con un altro processo, oppure un'attesa fisiologica. Mancano ancora i
nomi locali QuartzCore per dire quale oggetto/operazione sia; non si attribuisce
il lag a questo lock senza quella prova.

## Bound della funzione QuartzCore e limiti della risoluzione

Il prologo e' unslid `0x184367a74` (`pacibsp`, frame di 80 byte): prende
`x0=this`, `x1`, `v0` double, salva `this` in x19 e immediatamente fa
`add x0, x0, #944; bl _pthread_mutex_lock`. Aggiorna poi alcuni campi floating
point/bitmask dell'oggetto e chiama `_pthread_mutex_unlock` prima di tornare.
La funzione non referenzia stringhe o selettori Objective-C nell'intervallo
disassemblato. `sym callers` non trova chiamate dirette; `sym ptrs` trova tre
entry in tabelle di IMP (`0x1e2258590`, `0x1e22587f8`, `0x2f56bd468`). I record
sono puntatori concatenati/autenticati, non un `method_t` direttamente
decodificabile con il selettore; non attribuisco quindi un nome.

Quindi per arrivare al nome del metodo QuartzCore serve la tabella locale
`.symbols` completa o un'analisi dei metadati Objective-C piu' profonda.
Stato attuale: lock nominato (`_pthread_mutex_lock`), funzione e offset del
mutex individuati, detentore e nome del metodo ancora sconosciuti.
