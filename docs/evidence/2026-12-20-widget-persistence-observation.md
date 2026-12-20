# 2026-12-20 — i widget sopravvivono al riavvio sulla baseline HakiOS

Dopo i test `cpus=8` + `dvfs=1` con tabelle reali zumapro, il telefono e' stato
riportato piu' volte sulla baseline `hakios-tegu-baseline-keep.img`
(`cpus=2`, nessun governor, root e kernel vecchi). In questa sessione il
mantenitore riferisce che, per la prima volta, i widget della Home si vedono
vivi e funzionano invece di essere bianchi. Non e' un effetto del governor:
quell'immagine non passa `dvfs=1`.

Dopo un nuovo riavvio della **stessa** immagine baseline (dispatch
2026-12-20 16:27:04, Apple USB 16:27:47), il mantenitore conferma che i widget
restano vivi e funzionanti. Quindi lo stato che li rende vivi **persiste nel
volume dati HFS** tra i boot e non e' solo memoria/cache della sessione.

Osservazioni collegate:

- nelle prime sessioni HakiOS della giornata i widget erano bianchi;
- `usr/src`/`userland/src` contiene commenti su widget disegnati dal plugin
  Metal, ma questa baseline ha GPU non usata (GPU busy 0% nei log del
  governor) e `metal=1` come gli altri boot; non si attribuisce il merito a
  Metal;
- sono stati fatti numerosi boot `cpus=8 + dvfs=1` con UI parzialmente
  reattiva e poi rientri automatici; il volume `var_hfs=ufs_darwin_data` e'
  condiviso tra le immagini;
- la causa esatta (snapshot WidgetKit/HFS cache, servizio che finalmente ha
  completato l'inizializzazione, o altro stato persistente) non e' ancora
  dimostrata.

Stato: **widget vivi dopo riavvio = osservazione verificata**. Non e' ancora
dimostrato che sopravvivano a una cancellazione della cache o a un volume dati
nuovo. Il telefono resta acceso su questa baseline per preservare l'evidenza.
