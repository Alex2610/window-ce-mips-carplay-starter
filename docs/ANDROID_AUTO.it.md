# Android Auto via cavo su Renault MediaNav Evolution

> **Non più sviluppato. Usa [MN2-auto](https://github.com/Alex2610/mn2-auto).** È la continuazione di questo progetto: lo stesso Android Auto e in più CarPlay via cavo, con un solo installatore e un solo pulsante che riconosce il telefono. Funziona senza debug USB (confermato in auto) e può sostituire l'Android Auto installato da qui. È ancora una versione di prova, provata su una sola auto: guarda la sua tabella. Quello che c'è qui resta com'è, come riferimento. Riavvia l'autoradio quando passi dall'uno all'altro.

> **Versione di sviluppo (25), meno stabile.** Aggiunge il microfono per l'assistente e non ha bisogno del debug USB. È stata provata solo per poco tempo su una sola auto, ancora nessuna sessione lunga. Per l'uso normale prendi la versione stabile 20, [ramo `android-auto`](https://github.com/Alex2610/window-ce-mips-carplay-starter/tree/android-auto/docs/ANDROID_AUTO.it.md).

*[English](ANDROID_AUTO.md)*

Android Auto sul cavo USB, senza dongle, come programma avviato da una chiavetta. **Sperimentale: immagine, tocco e musica funzionano via cavo su una sola auto. Manca ancora qualcosa.** Leggi prima [SAFETY.md](SAFETY.md) (in inglese).

Provato su una sola auto: Renault Clio IV, MediaNav Evolution, software **9.1.3** (Windows CE 6, MIPS Au13xx, 800×480, una porta USB, stack Jungo USBware), con un Samsung Galaxy S25.

> **Solo ad auto parcheggiata.** Il programma dichiara sempre al telefono "auto ferma", quindi Android Auto non applica i suoi limiti alla guida.

## Stato (2 gennaio 2027, versione 25, sviluppo)

| Parte | Stato |
|---|---|
| Collegamento USB e passaggio in modo accessorio | Funziona in auto |
| Lo scollegamento viene visto e la chiavetta funziona di nuovo | Funziona in auto |
| TLS e certificato | Accettati dal telefono |
| Video 800×480 | Funziona in auto, nessun errore del decoder. Nella versione 15, con la musica, il ritardo cresceva fino a 3 secondi e si perdevano immagini. La versione 16 trattiene le conferme che permettono al telefono di inviare troppo, invia da un thread a parte e decifra più in fretta: in auto il ritardo è quasi sparito |
| Dati alterati in arrivo | Trovati e riparati, tutti (37 nella sessione più lunga). Il progetto originale ha visto lo stesso difetto su un'altra unità |
| Connessione stabile | Funziona in auto dalla versione 10: una sessione di 5-10 minuti, 145 MB, 13.321 scritture, nessuna bloccata. Prima le sessioni finivano dopo 3 KB - 4,5 MB |
| Tocco | Funziona nell'emulatore. In auto i tocchi sono stati inviati e seguiti da immagini nuove |
| Suono via USB | Si sente in auto con la versione 15, a scatti. Il programma sceglie la sorgente Bluetooth, toglie il muto dell'audio multimediale, suona sulla prima uscita e alla fine rimette la sorgente di prima. Solo se MicomManager dichiara la versione 9.1.3.0210. La versione 16 raccoglie 250 ms di suono prima di partire. Anche annunciato come indicazione vocale il suono si sente (`samples/aa_sound`), e intanto la radio tace |
| Indicazioni vocali | Si sentono in auto quando la sorgente è il telefono. Dalla versione 19 la radio resta accesa finché il telefono non riproduce musica. Quando il telefono parla, l'autoradio viene avvisata come fa il suo navigatore: la radio tace e poi torna. Se qualcuno sceglie un'altra sorgente mentre il telefono suona, al telefono viene detto di mettersi in pausa. Funziona in auto |
| Tasti al volante | Dalla versione 20 è il menu di fabbrica a passare al Bluetooth: il programma gli manda il messaggio del tasto sorgente e nient'altro. Così il menu conosce la sorgente: il tasto sorgente torna alla radio e avanti/indietro arrivano al telefono via Bluetooth. Il telefono deve essere collegato anche in Bluetooth. Altrimenti il programma cambia sorgente come prima e i tasti non vanno. Funziona in auto |
| Installazione nell'unità | Fatta in auto: tutti i file scritti, dieci programmi di fabbrica confrontati e invariati |
| Pulsante fluttuante all'accensione, senza chiavetta | Funziona in auto |
| Retrocamera | Funziona in auto: il pulsante e Android Auto le lasciano il posto |
| Una seconda sessione senza spegnere l'unità | Funziona in auto |
| Microfono | Funziona in auto, provato per poco tempo. Quando il telefono vuole ascoltare, all'autoradio si chiede la modalità assistente con il messaggio che il menu di fabbrica manda per Siri. Così il microfono si accende senza una chiamata. Viene letto dall'ingresso audio 1 (16000 Hz, qualità telefonica), mandato al telefono e poi spento, al più tardi dopo due minuti. Durante una chiamata non si tocca niente. L'ingresso 2 è l'audio delle chiamate e non viene mai aperto: chi lo tiene prima di una chiamata le toglie il microfono |
| Cavo USB | Usa un buon cavo dati, corto. Con un cavo l'autoradio spegneva la porta USB per un errore (stato della porta 0501 invece di 0503) dopo un tempo tra uno e cinquanta secondi, con i programmi dell'autoradio attivi. Con un altro cavo non si è visto in prove brevi |
| Senza debug USB | Il driver riconosce il telefono anche dall'interfaccia per il trasferimento file (MTP) e non prende mai un iPhone. Viene da MN2-auto, dove funziona in auto con un Samsung Galaxy S25. Questo programma con quel driver: per ora solo nell'emulatore |
| Il collegamento cade | Il programma lo riprende da solo, in circa dieci secondi: visto in auto |

## Nella memoria dell'autoradio, con un pulsante fluttuante

Il programma in inglese chiama il disinstallatore `aa_remove.exe` e il rapporto del controllo `aa_check.txt`; entrambi i nomi del disinstallatore valgono in tutte e due le lingue.

`aa_button.exe` avviato dalla chiavetta propone di copiare Android Auto in `\Storage Card4\AndroidAuto`, e in seguito di aggiornarlo o rimuoverlo. Scrive solo in quella cartella e prima chiede. Avviato da lì mostra un piccolo pulsante sopra tutto il resto: un tocco avvia Android Auto, che aspetta il telefono. Si trascina per spostarlo e si tiene premuto 3 secondi per chiuderlo. Per avere il pulsante senza avviare niente a mano, metti una copia di `aa_button.exe` chiamata `ULC2_recovery.exe` accanto agli altri file nella cartella principale della chiavetta: l'autoradio esegue un file con quel nome ogni volta che compare una chiavetta. Quando il pulsante c'è, la chiavetta si può togliere.

Per avere il pulsante all'accensione, senza chiavetta, `aa_button.exe` propone di scrivere un altro file: `\Storage Card\iTaskMgr.exe` (2,5 KB, `samples/aa_boot`). Secondo il suo codice, `ULC_launcher.exe` del software 9.1.3 esegue all'accensione un file con quel nome, che la fabbrica non ha messo. Il file passa la mano e termina subito, quindi non trattiene l'autoradio. Dopo cinque avvii di fila finiti male il pulsante non si presenta più, finché non viene reinstallato. Un file con quel nome che non è nostro non viene mai toccato. Confermato in auto: il pulsante compare all'accensione.

**Disinstallare:** una copia di `aa_button.exe` chiamata `aa_rimuovi.exe`, avviata dalla chiavetta, rimuove la cartella e `iTaskMgr.exe` dopo aver chiesto. Toglie solo i file scritti da noi.

**Niente viene sovrascritto.** I file nuovi vengono creati con `CREATE_NEW`, che Windows rifiuta se il nome esiste già. In un aggiornamento vengono prima cancellati solo i nostri file, riconosciuti dalle somme di controllo in `installati.txt`. Se la cartella o `iTaskMgr.exe` non sono nostri, lì non viene scritto niente. Installazione e disinstallazione leggono dieci programmi di fabbrica prima e dopo, confrontano le somme di controllo e scrivono il risultato in `aa_controllo.txt` sulla chiavetta.

Da lì `aa_run.exe` si chiude da solo quando il telefono viene staccato, rinuncia dopo dieci minuti senza telefono, non ha limite di tempo con il telefono collegato e lascia `aa_report.txt` in quella cartella. Al telefono viene detto sempre che l'auto è parcheggiata, quindi i suoi blocchi durante la guida non funzionano: non usarlo guidando.

Mentre sullo schermo c'è la retrocamera (finestra `RVC WND`), Android Auto e il pulsante si nascondono e la musica continua. Confermato su una sola auto: controllalo nella tua, da fermo, prima di farci affidamento.

## Che cosa manca

1. Una sessione di 30 minuti o più senza cadute, con un rapporto.
2. Sessioni lunghe con la versione con il microfono.
3. Convivenza con il software di fabbrica: volume, chiamate, spegnimento.
4. Lo stato di guida reale dell'auto.

## Il certificato

Il telefono accetta solo un'unità con un certificato della catena di Google. `aa_run` vuole `aa_cert.pem` e `aa_key.pem` accanto al programma. **In questo repository non ci sono, e per favore non aggiungeteli:** `.gitignore` li esclude. Con una coppia fatta in casa `aa_usb` funziona, `aa_run` si ferma all'accordo TLS.

## Compilare

```bash
./build.sh aadrv aa_run aa_button aa_boot aa_usb aa_sound play264
```

Con `XFLAGS="-DAA_ENGLISH"` davanti il programma è in inglese. I testi stanno uno accanto all'altro nei sorgenti, come `TR("italiano", "english")`.

Per la chiavetta, copia `build/aa_button.exe` altre due volte, come `ULC2_recovery.exe` e come `aa_rimuovi.exe`. Va tutto nella cartella principale della chiavetta: `aadrv.dll`, `aa_run.exe`, `aa_button.exe`, `aa_boot.exe`, le due copie e i tuoi due file PEM. Se usi [MN2-alt-launcher](https://github.com/Alex2610/MN2-alt-launcher), anche lui vuole il nome `ULC2_recovery.exe`: conserva una copia del tuo.

I file finiscono in `build/`. Valori modificabili con `XFLAGS="-D..."`: `AAP_DPI=140`, `AAP_VIDEO_UNACKED=1`, `AA_MINUTES=30`, `AA_NO_SOUND`, `AA_SOURCE=5` (`-1` non tocca la sorgente audio).

## Provare

Regole: auto parcheggiata, motore acceso (all'aperto) o caricabatterie, **spegnere del tutto l'unità e riaccenderla prima e dopo ogni prova**. Fino ad allora un driver resta caricato, e il programma ne rifiuta uno vecchio.

| Programma | Cambia lo stato USB | Che cosa mostra |
|---|---|---|
| `play264.exe` | no | Il decoder è giusto e abbastanza veloce? |
| `aa_usb.exe` | **sì** | Il telefono passa in modo accessorio e risponde? Non serve il certificato |
| `aa_run.exe` | **sì** | Tutto |

1. Metti in una cartella della chiavetta il programma, `aadrv.dll` e, per `aa_run`, i due file PEM, poi avvialo da lì. Si copia da solo in `\Temp`.
2. Togli la chiavetta quando lo dice. **Aspetta** che chieda il telefono.
3. Collega il telefono, sbloccato. Il debug USB non serve. Se non si apre niente, scegli "Trasferimento file" nella notifica USB del telefono, scollegalo e ricollegalo.
4. Per uscire tieni premuto 3 secondi l'angolo in alto a sinistra.
5. Scollega il telefono quando lo chiede. Dopo `FINE` reinserisci la chiavetta **prima di spegnere** e aspetta `Rapporto copiato sulla chiavetta`.

`aa_report.txt` è il rapporto. `aa_dump.bin` contiene gli ultimi dati cifrati di una sessione interrotta. Tienili per te o controllali prima di condividerli.

## Che cosa dice il rapporto

| Riga | Significato |
|---|---|
| `USBware riconosciuto: 0` | Altra versione del software. Non è stato toccato nulla |
| `driver in memoria, versione` | È ancora caricato un driver vecchio: spegni e riaccendi |
| `TLS, accordo fallito` | Certificato rifiutato, o nessuna suite in comune |
| `RIPARATO al byte` | Un blocco è arrivato alterato ed è stato corretto; quali bit sono cambiati |
| `blocchi rovinati, usati lo stesso` | Blocchi di video o suono alterati e non riparabili |
| `scrittura USB, esito: c` | Una scrittura è scaduta (5 s) |
| `coda del controller, stato` | Lo stato della coda del controller. Bit 7 acceso: sta provando, il telefono rifiuta |
| `scritture non multiple di 4` | Dovrebbero essere 3, tutte all'inizio |
| `... s: arrivate ... mostrate ...` | Una riga ogni 10 secondi: immagini arrivate e mostrate, KB di video e totali, tempo di decodifica e di schermo |
| `dal tocco all'immagine` | Tempo da un tocco alla prima immagine arrivata dopo |
| `distacco ricevuto` | L'unità ha visto che il telefono è stato scollegato |

## Che cosa abbiamo imparato su USBware 9.1.3

Tutti gli indirizzi valgono solo per questa versione. Il driver confronta le prime istruzioni di ogni funzione che usa e, se una è diversa, non fa nulla.

**Il lucchetto.** USBware fa lavorare un thread alla volta (semaforo a `0xC0AFBDD4`). Chi lo chiama da fuori deve chiamare `0xC09BB31C` prima e `0xC09BB33C` dopo, in ogni uscita. Le attese interne di USBware (`0xC09B782C`, `0xC09B7768`) rilasciano il lucchetto e *lo riprendono*. Senza la prima chiamata resta preso per sempre dopo un solo trasferimento sincrono, il thread dell'hub si ferma e nessun dispositivo va o viene fino allo spegnimento. `probe`, `attach` e `detach` vengono chiamate a lucchetto già preso. *Dimostrato in auto.*

**Le letture corte** finiscono con esito `0x14`, a meno che la richiesta abbia il flag 4.

**Il byte rovinato.** Cinque blocchi alterati su cinque avevano un solo byte sbagliato: il primo dell'ultima parola di 32 bit incompleta del trasferimento. La ragione probabile è che il controller trattiene quell'ultimo pezzo finché la sua memoria non viene letta, e la prima lettura vede ancora il valore vecchio. Per i dati in arrivo il programma ricava i bit cambiati dalla differenza fra i due codici GCM, li ripara e ricontrolla tutto il blocco.

Il progetto originale descrive la stessa cosa per il suo dongle, su un'unità con lo stesso tipo di processore e di stack USB: circa 1 immagine su 100 arrivava con l'ultimo byte sbagliato ([CARPLAY.md](CARPLAY.md)).

**Perché cadeva la connessione.** Lo stesso può succedere ai dati che mandiamo. Il telefono non può ripararli, chiude il TLS e non accetta più dati: la coda del controller resta allora a `80278c81`, attiva, in stato PING, senza errori. Simulando questo difetto nell'emulatore, la versione 9 si ferma come in auto. La versione 10 allunga ogni messaggio cifrato a un multiplo di 4 byte con un campo protobuf sconosciuto (2047), e arriva in fondo; in auto ha funzionato per 145 MB senza una scrittura bloccata. Il quadro torna, ma al telefono non è mai stata chiesta conferma.

**Controllo allentato.** Un blocco di video o suono che resta alterato viene usato lo stesso, senza controllo di integrità. È una scelta adatta a un cavo nella propria auto, non a una rete. I messaggi di controllo non vengono mai accettati così. Vedi `aa/tls/library/ssl_msg.c`.

## Verificato al computer

- Il decoder dà le stesse immagini di ffmpeg su 12 video e su due registrazioni integre del telefono.
- Protocollo e TLS contro un telefono simulato, con 4 suite di cifratura.
- I veri programmi MIPS in un emulatore con USBware simulato: collegamento, sessione, tocco, scollegamento improvviso, uscita pulita, dati alterati, trasferimenti persi e rifiutati. Questa parte dell'emulatore non è nel repository, perché ha bisogno di una copia del codice dell'unità.

## Dove sta che cosa

| File | Che cos'è |
|---|---|
| `aa/aap.c` | Protocollo Android Auto |
| `aa/aa_tls.c`, `aa/tls/` | TLS 1.2, parti di Mbed TLS 2.28 con piccole modifiche |
| `aa/app.c` | Finestra, thread, video, suono, rapporto |
| `aa/aadrv.h` | Che cosa capisce il driver `AAD1:` |
| `samples/aadrv/` | Il driver USB |
| `samples/aa_usb/`, `samples/aa_run/` | Prova del cavo e programma principale |
| `samples/aa_button/`, `samples/aa_boot/` | Pulsante fluttuante, installazione, disinstallazione; avvio all'accensione |
| `aa/lang.h` | Testi in italiano e in inglese |
| `decoder/` | Decoder H.264, ora anche con CAVLC e i colori dichiarati nel video |

Se la connessione cade, il telefono può sapere perché. Subito dopo, senza riavviarlo: `adb logcat -d`. Può contenere dati personali: condividi solo le righe su Android Auto.
