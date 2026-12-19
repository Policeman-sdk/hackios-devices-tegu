# HakiOS baseline: CPU-profile del lag con cpus=2

Data: 2026-12-19. Telefono: Google Pixel 9a (tegu), HakiOS RAM-only.

## Metodo

Immagine `hakios-tegu-baseline-prof.img`, SHA-256
`ed4d3f53965b1b9f7d58d2a79ff808b55e9e325f789dd68895d5375c978ba337`:
baseline ricompilata + `cpus=2` + `loader_return_after=240` +
`ustacks=top ustacks_at=120 ustacks_ms=30000 ustacks_count=6`.
Apple USB alle 19:37:02, rientro alle 19:42:21. Il pstore legge il tail
conservato; l'output ha prefisso `top:` (non `ustacks:`).

Secondo test identico ma con campioni piu' vicini al rientro:
`hakios-tegu-baseline-prof2.img`, SHA-256
`085a02dabb9243eadbbb7150af4ad24edff5d1c59be3529fb9d4b3ea56686a8f`,
`ustacks_at=210 ustacks_ms=5000 ustacks_count=5`. Dispatch 19:43:26,
rientro 19:49:12. Cinque campioni completi nel pstore.

## Misure

Primo test, quattro campioni. Il primo e' cumulativo dall'avvio; gli altri
sono finestre di circa30 s:

```text
[164.700] busy 141% (cumulativo): SpringBoard 22.4%, launchd 8.2%,
          kernel_task 5.9%, iconservicesagent 5.5%, backboardd 4.7%
[194.703] busy 197% (30 s): launchd 9.5%, kernel_task 9.0%, cloudd 7.0%,
          biomed 5.7%, dasd 5.6%, SpringBoard 3.8%
[224.705] busy 194% (30 s): launchd 14.6%, runningboardd 8.9%,
          kernel_task 8.7%, pkd 7.9%, PosterBoard 5.9%, SpringBoard 5.7%
[254.708] busy 196% (30 s): sharingd 14.8%, locationd 13.8%,
          eligibilityd 10.7%, healthd 10.4%, launchd 8.5%, kernel_task 8.3%
```

Secondo test, cinque campioni. Primo cumulativo, poi finestre di circa5 s:

```text
[254.623] busy 159% (cumulativo): SpringBoard 19.7%, backboardd 18.2%,
          launchd 8.0%, kernel_task 7.2%
[259.624] busy 198%: sharingd 18.5%, accessoryd 13.4%, healthd 13.2%,
          homed 13.0%, pkd 12.0%, swcd 11.6%, kernel_task 9.7%,
          backboardd 7.7%
[264.627] busy 197%: launchd 21.0%, homed 18.9%, sharingd 18.3%,
          WeatherWidget 15.9%, healthd 12.3%, fitcored 10.3%,
          kernel_task 8.1%, backboardd 7.4%
[269.629] busy 196%: sharingd 22.6%, healthd 17.4%, chronod 17.4%,
          homed 13.9%, kernel_task 9.3%, backboardd 7.4%
[274.631] busy 198%: runningboardd 30.2%, chronod 30.2%, sharingd 23.0%,
          healthd 19.2%, kernel_task 8.6%, backboardd 7.6%
```

## Lettura prudente

- Con **due core**, il tetto teorico e' 200%. Dopo l'avvio i campioni
  sostenuti sono **194-198%**: entrambi i core sono praticamente saturi.
- Il primo campione cumulativo e' piu' basso (141%/159%): la saturazione
  cresce avviando i servizi, non e' un valore unico dall'inizio.
- Nessun processo domina in modo costante. SpringBoard e backboardd hanno
  quote importanti nel cumulativo (22.4%/4.7% e 19.7%/18.2%), poi scendono
  mentre numerosi daemon di background si alternano nelle prime posizioni.
  I dati **non** provano che il solo rendering software sia la causa: c'e'
  contesa aggregata di CPU e servizi.
- Questi sono profili di processo, non stack: non dicono ancora *cosa*
  facciano SpringBoard/backboardd o i daemon. Non attribuire il lag a un
  singolo servizio da questi numeri.

## Prossimo esperimento controllato

Confrontare la stessa immagine e gli stessi argomenti con **`cpus=4`** (non
`cpus=8`), senza cambiare driver GPU e senza `metal=3` che aveva confuso i
vecchi tentativi. Sempre `loader_return_after=240` e profiling tardivo.
Se il boot arriva ad Apple e i campioni mostrano meno saturazione, misurare
anche la reattivita' percepita. Se non arriva ad Apple o si resetta, il
test e' negativo e si torna alla keep `cpus=2`.

## Risultato del test controllato cpus=4

`hakios-tegu-baseline-c4-prof.img`, SHA-256
`c6ceed48f86526425588d0bb06f27bb7334226b12ab3dc9a035b622e367bd29b`:
stessa baseline, `cpus=4`, `metal=1` come nella baseline, nessun `metal=3`,
`loader_return_after=240`, `ustacks=top ustacks_at=210 ustacks_ms=5000
ustacks_count=5`.

- dispatch 19:50:51, **Apple USB 19:51:35**, rientro automatico 19:56:54;
- cinque campioni completi nel pstore;
- il boot con quattro core e' riuscito e non si e' resettato.

Campioni (media dei quattro core; massimo teorico 400%):

```text
[254.659] busy 296% (cumulativo): BackgroundShortcuts 37.5%,
          SpringBoard 19.9%, launchd 17.3%, iconservicesagent 11.7%,
          backboardd 10.5%, Preferences 9.4%, chronod 7.2%, kernel_task 7.1%
[259.662] busy 296% (5 s): BackgroundShortcuts 206.9%, siriinferenced 12.2%,
          audiomxd 11.3%, launchd 9.0%
[264.665] busy 257% (5 s): BackgroundShortcuts 151.9%, audiomxd 18.1%,
          PerfPowerService 9.0%, assetsd 8.3%
[269.667] busy 259% (5 s): BackgroundShortcuts 141.5%,
          intelligenceflow 16.2%, intents_helper 14.7%, audiomxd 12.8%,
          photoanalysisd 8.6%
[274.670] busy 178% (5 s): audiomxd 34.5%, ReportCrashService 28.6%,
          PerfPowerService 22.4%, siriinferenced 19.4%, kernel_task 8.6%
```

### Lettura

Il test four-core e' un **successo di boot**, non ancora una prova di
reattivita' migliore. La CPU resta carica (296% cumulativo, poi 257-296%,
178% all'ultimo campione su 400%), ma il profilo e' cambiato: un singolo
processo `BackgroundShortcuts` assorbe fino a ~207% in una finestra breve.
Non e' dimostrato se sia lavoro transitorio di indicizzazione o un loop;
servono campioni piu' lunghi. Il ritorno al 178% e la presenza di
`ReportCrashService` vanno anch'essi verificati, non interpretati come causa.

Immagine d'uso preparata senza timer:
`hakios-tegu-baseline-c4-keep.img`, SHA-256
`3a4d6e4d25a3e954bf3d129f29cae7f5910761a91aa3f6fcd61c7206508cfcb1`;
avviata 19:57:45, Apple USB 19:58:30. Il giudizio sulla reattivita'
percepita spetta al mantenitore; la CPU elevata impedisce di chiamarla
ottimizzata.

## Osservazione lunga (600 s): il carico non si esaurisce

Immagine `hakios-tegu-baseline-longtop.img`, SHA-256
`6ec2e82f85ba2a515818e6bf6ce2cbbd1a7bbb6e49f6e3a56e28a1390f0d838c`:
baseline `cpus=2`, `metal=1`, `loader_return_after=600`,
`ustacks=top ustacks_at=300 ustacks_ms=60000 ustacks_count=5`.

Primo tentativo: il kernel HakiOS ha panato per un'allocazione VM da 8 GiB:

```text
panic(cpu 0 caller 0xfffffff007bfeb84):
kmem_alloc(0xfffffff1b8420100, 8589934592, 0x200181): failed with 6 @vm_kern.c:186
reset: by the watchdog at 10060000, so that the log survives for Android
```

Batteria Android 99%. Lo stesso file e' stato riavviato senza modifiche:
Apple USB 20:43:50, rientro 20:55:16. Il secondo tentativo e' arrivato a
destinazione. **La baseline ha quindi un panic VM sporadico da tenere presente**
(non attribuito a ustacks; un solo evento osservato).

Secondo tentativo, quattro campioni sopravvissuti nel tail (finestra ~60 s):

```text
[404.105] busy 170%: launchd 10.6%, dasd 10.1%, audiomxd 7.5%,
          kernel_task 7.0%, cloudd 6.5%, geod 4.9%, SpringBoard 4.7%
[464.107] busy 182%: linkd 7.0%, launchd 6.6%, kernel_task 5.8%,
          logd 5.7%, SpringBoard 2.6%
[524.110] busy 183%: BackgroundShortcuts[447] 72.4%, audiomxd 10.5%,
          cloudd 9.4%, PerfPowerService 7.7%, kernel_task 6.2%,
          SpringBoard 3.4%
[584.112] busy 170%: BackgroundShortcuts[447] 92.9%,
          icloudmailagent 10.4%, PerfPowerService 8.5%, logd 7.1%,
          kernel_task 5.4%, SpringBoard 1.7%
```

Conclusione: dopo 7-10 minuti la CPU e' ancora quasi satura (170-183% su
200%). `BackgroundShortcuts` non e' solo lavoro iniziale nella breve finestra
vista con cpus=4: qui compare piu' tardi (PID 447) e sale a ~0.72-0.93 core.
Non sappiamo ancora cosa faccia: il prossimo campione deve essere **stack dei
suoi thread**, non abbatterlo alla cieca. Il render-server intanto resta in
attesa sul mutex QuartzCore; il peso persistente di BackgroundShortcuts e'
un secondo fatto distinto e ora quantificato.
