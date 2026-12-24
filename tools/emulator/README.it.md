# Emulatore del PMR-171

*[In English](README.md)*

Fa girare il firmware openpmr sul computer, con schermo, tasti e manopola della radio in una pagina del browser. L'`.elf` è lo stesso che compili per la radio: menu, grafica ed elaborazione del segnale sono quindi il codice vero del firmware. La scheda che gli sta intorno è simulata con [Renode](https://renode.io).

Serve per guardare un menu, provare un'app o far vedere una schermata a qualcuno senza avere la radio sul tavolo. Su radiofrequenza, calibrazione e trasmissione non dice niente: per quelle ci vuole la radio.

## Come si comincia

Ti servono Python 3.8 o più recente, Renode (noi abbiamo provato la 1.17.1) e un firmware `.elf`. Su Windows Renode gira dentro WSL, quindi va installato lì; tutto il resto si usa da Windows.

1. Scarica la versione portable di Renode per Linux dalla [pagina delle release](https://github.com/renode/renode/releases) ed estraila in `~/renode`. Se la tieni altrove, indica il programma con la variabile `RENODE`, oppure su Linux mettila nel PATH. Su Windows `RENODE` va impostata in Windows, con il percorso completo dentro WSL, per esempio `/opt/renode/renode`: quello che scrivi in `.bashrc` qui non viene letto.
2. Compila il firmware: `tools/build-uhsdr.sh firmware-pmr171`.
3. Avvia con `python3 tools/emulator/emu.py`. Su Windows basta un doppio clic su `emu.cmd`.

Si apre la pagina http://localhost:1710 e dopo una ventina di secondi compare lo schermo. Per provare un'altra versione, passa il suo `.elf` come argomento o trascinalo su `emu.cmd`.

All'avvio la radio si lamenta della EEPROM seriale e della temperatura del finale. Qui è normale: la EEPROM simulata è vuota e nessuno misura la temperatura.

## Cosa è vero e cosa no

| Parte | Nell'emulatore |
|---|---|
| Processore, menu, grafica, DSP | il firmware vero |
| Schermo, tasti, manopola, gli otto espansori di I/O | simulati |
| Segnali sullo spettro e S-meter | inventati, uguali su ogni frequenza |
| Batteria | sempre 13,7 V |
| EEPROM di calibrazione | vuota |
| BK4819, flash NOR, GPS, USB, Bluetooth, rete | assenti |
| Audio in cuffia, trasmissione | assenti |

Due tasti del pannello portano il nome di quello che fanno qui, NR e TUNER, perché non sappiamo cosa c'è scritto sulla radio (nel codice sono `C11` e `C14`).

La pressione lunga scatta dopo un secondo e mezzo: tieni premuto il tasto per circa due secondi, di più se il computer è occupato. Se tieni premuto POWER per tre secondi il firmware salva le impostazioni e si ferma, ma qui nessuno toglie la corrente e l'immagine resta sullo schermo. Per riaccendere la radio riavvia l'emulatore. Ogni avvio riparte da zero: le impostazioni non vengono conservate.

Per stare al passo con l'orologio su un normale PC, il processore simulato va a 50 milioni di istruzioni al secondo (quello vero arriva a 400) e i blocchi audio arrivano a metà velocità. Quello che il firmware cronometra contando i blocchi audio dura quindi il doppio. Se il computer è occupato in altro, la radio rallenta tutta insieme e per il resto funziona come prima. I valori si cambiano in fondo a `pmr171.resc`.

## Controlli

- `python3 tools/emulator/check.py` avvia il firmware, gira la manopola nei due sensi, apre e chiude il menu MODE e preme i tasti a raffica. Ci mette circa un minuto.
- `tools/emulator/run.sh selftest.resc` prova il bus I2C, i tasti e la manopola senza firmware. Deve comparire `SELFTEST PASS`.

Se qualcosa non va, i messaggi di Renode sono in `build/emulator/emulator.log`.

L'elenco dei file, con quello che fa ciascuno, è nel [README in inglese](README.md#files).
