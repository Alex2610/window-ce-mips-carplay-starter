# Windows CE su MIPS: un punto di partenza

*[English](README.md)*

Scrivi i tuoi programmi per vecchie autoradio e altri dispositivi con **Windows CE 6 su un processore MIPS a 32 bit**, da un normale computer Mac o Linux. Senza SDK Microsoft e senza macchina virtuale.

È quello che è rimasto, in senso buono, dal lavoro per portare CarPlay sull'unità di fabbrica di una Hyundai Santa Fe Sport del 2015. **Non è un'app CarPlay pronta e non installa nulla.** È la parte che non dipende da quella singola auto.

![L'esempio della finestra nell'emulatore](docs/window.png)

## Questo fork: Android Auto via USB (sperimentale)

> **Non più sviluppato. Usa [MN2-auto](https://github.com/Alex2610/mn2-auto).** È la continuazione di questo progetto: lo stesso Android Auto e in più CarPlay via cavo, con un solo installatore e un solo pulsante che riconosce il telefono. Funziona senza debug USB (confermato in auto) e può sostituire l'Android Auto installato da qui. È ancora una versione di prova, provata su una sola auto: guarda la sua tabella. Quello che c'è qui resta com'è, come riferimento. Riavvia l'autoradio quando passi dall'uno all'altro.

**Versione di sviluppo, meno stabile:** questo ramo contiene la versione 25 con il microfono per l'assistente e senza bisogno del debug USB, provata solo per poco tempo. La versione stabile 20 è nel [ramo `android-auto`](https://github.com/Alex2610/window-ce-mips-carplay-starter/tree/android-auto).

Android Auto via cavo, senza dongle, per una sola unità: Renault MediaNav Evolution, software 9.1.3. In auto mostra il telefono con poco ritardo, ne riproduce la musica via cavo e si può installare con un pulsante fluttuante e un disinstallatore. **È ancora sperimentale**, provato su una sola auto. Il programma parla italiano o inglese. Stato, punti aperti, prove e ciò che abbiamo imparato sullo stack USB: **[docs/ANDROID_AUTO.it.md](docs/ANDROID_AUTO.it.md)**. Solo ad auto parcheggiata.

Di nuovo qui: `aa/` (protocollo, TLS, programma), `samples/aadrv` (driver USB), `samples/aa_usb` (prova del cavo), `samples/aa_run` (il programma), `samples/aa_button` e `samples/aa_boot` (pulsante fluttuante, installazione, disinstallazione, avvio all'accensione), `samples/aa_sound` (prova audio), e in `decoder/` il supporto a CAVLC e ai colori. A differenza del progetto originale, questo fork contiene un driver USB con indirizzi fissi. Controlla che il software sia proprio quella versione e su ogni altra si rifiuta di partire.

Nessun certificato e nessuna chiave privata sono inclusi. `aa/tls` contiene parti di [Mbed TLS](https://github.com/Mbed-TLS/mbedtls) 2.28 con piccole modifiche, con la loro licenza (`aa/tls/LICENSE`). Android Auto è un marchio di Google LLC; questo progetto non ha nulla a che fare con Google o Renault.

## Che cosa c'è dentro

| Cartella | Che cos'è |
|---|---|
| `build.sh`, `tools/celd.py` | Compila con un normale clang. `celd.py` è un piccolo linker che scrive programmi e DLL per Windows CE |
| `include/`, `ordinals/` | Le funzioni di Windows CE che puoi chiamare, dichiarate senza alcun SDK |
| `samples/` | `hello`, `window` (una pagina con un pulsante), `sysinfo` (esplora la tua unità, sola lettura), `hello_dll`, `play264` (riproduce un video) |
| `decoder/` | Un decoder H.264 in C con parti MIPS scritte a mano, per le unità il cui chip video non regge il flusso |
| `carplay/` | I messaggi di un dongle CarPlay Carlinkit, vedi [docs/CARPLAY.md](docs/CARPLAY.md) |
| `tools/cerun.py` | Esegue prima il tuo programma sul computer |
| `tools/scan.py` | Legge i binari della tua unità per trovare dove agganciarsi |
| `reference/` | Appunti su sistema, USB, video e integrazione |
| `tools/peinfo.py`, `tools/hive.py` | Guardano dentro programmi e file di registro della tua unità |

I documenti del progetto originale in `docs/` e `reference/` sono in inglese.

## Va bene per la tua unità?

Copia un `.exe` o una `.dll` dall'unità al computer e chiedi:

```bash
python3 tools/peinfo.py IL_FILE.exe
```

Deve dire **MIPS (32 bit)** e **Windows CE**. Molte autoradio con Windows CE hanno invece un processore ARM. Per quelle le idee restano utili, ma lo script di compilazione e il codice MIPS no.

## Per cominciare

Su Mac serve LLVM da [Homebrew](https://brew.sh), perché il clang di Apple non sa fare MIPS:

```bash
brew install llvm
```

Su Debian o Ubuntu: `sudo apt install clang python3-venv`. Poi:

```bash
python3 -m venv .venv && .venv/bin/pip install -r requirements.txt
```

```bash
./build.sh
```

```bash
.venv/bin/python tools/cerun.py build/hello.exe
```

Se finisce con `code 0`, copia `build/hello.exe` su una chiavetta USB e avvialo sull'unità. **Prima leggi [docs/SAFETY.md](docs/SAFETY.md).** La strada da lì a una vera app è in [docs/GUIDE.md](docs/GUIDE.md).

**Come è arrivato il pulsante CarPlay nel menu dell'auto?** Tutta la storia, dal menu nascosto all'app installata, è in [docs/CASE_STUDY.md](docs/CASE_STUDY.md).

**Vuoi farti guidare dalla tua AI?** Dalle [docs/FOR_YOUR_AI.md](docs/FOR_YOUR_AI.md) insieme a questo repository e chiedile di accompagnarti sulla tua unità, un passo alla volta. Le spiega il metodo e le regole di sicurezza.

## Che cosa è stato provato e che cosa no

Questa parte riguarda il progetto originale; per Android Auto vedi [docs/ANDROID_AUTO.it.md](docs/ANDROID_AUTO.it.md).

- **Su un'unità vera** (Windows CE 6, Alchemy Au1300): programmi e DLL di questo compilatore e linker, il decoder e i messaggi del dongle, tutti come parte di un'app più grande che funziona in quell'auto.
- **Solo nell'emulatore:** gli esempi esattamente in questa forma. Sono stati ripuliti per la pubblicazione e da allora non sono più stati su un'unità vera.
- **Su nessun'altra unità**, oltre alla Renault di questo fork. La tua può comportarsi diversamente. Se provi, racconta com'è andata, bene o male.

Il decoder dà le stesse immagini di ffmpeg, bit per bit. `decoder/test.sh` lo controlla su video generati (serve ffmpeg).

## Che cosa manca di proposito

- Tutto ciò che appartiene al costruttore dell'auto: nessun programma, dump, firmware o immagine.
- Nel progetto originale: il codice che si aggancia al software di fabbrica, il driver USB e l'installatore, perché hanno indirizzi fissi di una sola versione. Su un'altra versione potrebbero toglierti la radio o la telecamera posteriore. Come funziona è descritto nel [case study](docs/CASE_STUDY.md).
- Tutto ciò che serve ad aggirare l'autenticazione di Apple. Quella parte la fa un dongle CarPlay, comprato regolarmente, che resta intatto.

**Quando chiedi aiuto, non pubblicare nemmeno i file della tua unità.** Appartengono al costruttore, e i registri di un navigatore possono contenere dove vivi e dove vai.

## ☕ Sostieni il progetto

Il progetto originale è di [cluth17](https://github.com/cluth17/window-ce-mips-carplay-starter): fai riferimento prima di tutto al suo e sostienilo. Questo fork aggiunge Android Auto via USB. Se questa parte ti è utile, puoi [offrirmi un caffè su Ko-fi](https://ko-fi.com/alex2610).

Altri autori sul cui lavoro si basa:

- [opencardev](https://github.com/opencardev/aasdk) (aasdk) e [mrmees](https://github.com/mrmees/openauto-prodigy) (openauto-prodigy), per Android Auto
- [rhysmorgan134](https://github.com/rhysmorgan134/node-CarPlay) (node-CarPlay) e [electric-monk](https://github.com/electric-monk/pycarplay) (pycarplay), per il dongle CarPlay

Non abbiamo trovato un link pubblico per donazioni a cluth17 o a questi autori. Puoi comunque sostenerli con una stella o un contributo ai loro progetti. Se conosci un link, apri una segnalazione e lo aggiungeremo qui.

## Riconoscimenti

- Il progetto originale è [cluth17/window-ce-mips-carplay-starter](https://github.com/cluth17/window-ce-mips-carplay-starter).
- I messaggi di Android Auto sono stati imparati dai progetti aperti [aasdk](https://github.com/opencardev/aasdk) e [openauto-prodigy](https://github.com/mrmees/openauto-prodigy). Il codice qui è nuovo.
- Il protocollo del dongle è stato imparato da [node-CarPlay](https://github.com/rhysmorgan134/node-CarPlay) e [pycarplay](https://github.com/electric-monk/pycarplay). Il codice qui è nuovo.
- I valori iniziali in `decoder/h264_tables.h` sono quelli dello standard H.264, letti da una compilazione di ffmpeg invece che copiati a mano dal PDF.
- Emulazione: [Unicorn](https://www.unicorn-engine.org).
- Gran parte del codice è stata scritta da Claude, l'AI di Anthropic, e provata da una persona in un'auto parcheggiata.

Il progetto originale: licenza MIT, vedi [LICENSE](LICENSE). La parte Android Auto di questo fork: GPL 3 o successiva. Mbed TLS: Apache 2.0. Quale file ha quale licenza: [LICENSES.md](LICENSES.md). Nessuna garanzia: lo fai sul tuo dispositivo e a tuo rischio. Windows, CarPlay, Hyundai e gli altri nomi appartengono ai rispettivi proprietari, che non hanno nulla a che fare con questo progetto.
