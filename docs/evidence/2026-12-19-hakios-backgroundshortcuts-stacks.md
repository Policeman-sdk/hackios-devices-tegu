# BackgroundShortcuts: stack mirati sulla baseline HakiOS cpus=2

Data 2026-12-19. Dopo il lungo `top` (BackgroundShortcuts 72.4% a uptime524 s,
92.9% a584 s) catturo i thread del processo.

Immagine `hakios-tegu-baseline-bgstack.img`, SHA-256
`4bb0ebb5ed5c2cf9ef437a5e5c6aa9464dbef4c907e45f644a33ed23d23206a5`:
baseline `cpus=2 metal=1`, `loader_return_after=600`,
`ustacks=BackgroundShortc ustacks_at=480 ustacks_ms=5000
ustacks_tname=* ustacks_threads=32 ustacks_count=3`.

Primo tentativo: panic saltuario HakiOS prima di Apple USB,
`kmem_alloc(..., 17179869184, ...): failed with 6 @vm_kern.c:186`,
caller `0xfffffff007bfeb84`. Batteria 99%. E' il secondo evento della stessa
famiglia (il precedente chiedeva 8 GiB). Retry identico riuscito: Apple USB
21:06:27, rientro 21:17:48. Il pstore del retry non contiene panic.

## Campioni

PID 374, 5 thread, slide shared cache `0x63fc000`, tre campioni a uptime
524.116, 529.118, 534.120 s. Stack identici nei tre campioni e **nessun
thread marcato `(running)`**.

| Thread | Primi frame significativi |
| --- | --- |
| 0x1135 | `mach_msg2_trap` -> CoreFoundation -> Foundation |
| 0x1136 | `semaphore_wait_trap` -> libdispatch -> ToolKit |
| 0x1137 | `mach_msg2_trap` -> libdispatch -> `xpc_connection_send_message_with_reply_sync` -> Foundation -> CoreLocation `_CLClientStartLocationUpdates` -> WorkflowKit |
| 0x1142 | stesso stack di 0x1137 |
| 0x179d | `___workq_kernreturn` -> `__pthread_wqthread` (worker idle) |

Esempi di frame nominati (runtime -> immagine/simbolo):

```text
0x242fe5cd4 libsystem_kernel.dylib _mach_msg2_trap + 8
0x242fe5c50 libsystem_kernel.dylib _semaphore_wait_trap + 8
0x242fe5a80 libsystem_kernel.dylib ___workq_kernreturn + 8
0x1869afae0 libxpc.dylib _xpc_connection_send_message_with_reply_sync + 0x12c
0x1ae8cee78 CoreLocation _CLClientStartLocationUpdates + 0x11c
0x1da9a9308 WorkflowKit <redacted> + 0x38
0x1b57c986c libdispatch.dylib <redacted> + 0x1c
0x1c7420670 ToolKit <redacted> + 0xb360
0x1c725f988 ToolKit <redacted> + 0x26c4
```

I simboli locali CoreFoundation/Foundation/ToolKit/WorkflowKit sono ancora
`<redacted>` (stub export-only). Il thread 0x1135 sembra il main in attesa
nel runloop; 0x1136 attende un semaforo dispatch; 0x1137/0x1142 attengono due
chiamate sincrone XPC verso WorkflowKit/CoreLocation; 0x179d e' un worker idle.

## Interpretazione prudente

`top` attribuisce al processo una media di 72-93% di un core nelle finestre di
60 s, ma ai tre istanti di `ustacks` (5 s di distanza) tutti i thread sono in
attesa, nessuno running. Non e' una prova che i numeri `top` siano sbagliati:
il lavoro puo' essere a burst tra i campioni, oppure il thread che consuma CPU
puo' essere transitorio/molto breve. Non si conclude che BackgroundShortcuts
sia un loop ne' che ucciderlo migliori la UI.

Prossimo test: campionare molto piu' fitto attorno alla finestra calda
(es. `ustacks_at` intorno a520-560, `ustacks_ms` 500-1000, piu' campioni)
per cogliere almeno un thread `(running)` e nominarne lo stack; in parallelo
osservare `top` con intervalli brevi per capire se il consumo e' continuo o
a burst. La baseline ha inoltre almeno due panic VM sporadici da monitorare.

## Ultimo tentativo denso (pausa)

Immagine `hakios-tegu-baseline-bgstack-dense.img`, SHA-256 `9a53c891c9de3dec6f27455b3e315c513fd328f07080f6560c1ee55b0439b3fb`: `cpus=2`, `loader_return_after=600`, `ustacks=BackgroundShortc ustacks_at=500 ustacks_ms=500 ustacks_count=24`. Dispatch 21:24:26, Apple USB 21:25:11, rientro 21:36:22, nessun panic. Il kernel ha stampato per tutti i 24 campioni `ustacks: no process called BackgroundShortc`: in questo boot il processo non era ancora partito nella finestra ~544-557 s, a differenza del precedente (PID 374 a524 s). Nessun campione utile; la variabilita' dell'avvio del processo rende la finestra fissa inadatta. Test sospeso e telefono riportato su baseline keep.
