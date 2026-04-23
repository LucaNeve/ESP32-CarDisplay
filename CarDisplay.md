# Specifica Progetto – Display Scadenze Auto (ESP32 + OLED)

## 1. Obiettivo del sistema

Il progetto nasce con l’idea di costruire un dispositivo embedded semplice, autonomo e dedicato esclusivamente alla gestione delle scadenze di un’auto. L’obiettivo non è creare un sistema complesso o connesso, ma uno strumento locale, sempre disponibile e immediato da consultare. Il dispositivo deve essere in grado di mostrare informazioni come la data corrente, la scadenza dell’assicurazione, del bollo, della revisione e altri interventi periodici come il tagliando o la manutenzione delle gomme.

Un aspetto fondamentale è la semplicità d’uso: l’interfaccia deve essere chiara anche con pochissima interazione e senza richiedere apprendimento. Allo stesso tempo, il sistema deve essere energeticamente efficiente, dato che verrà alimentato a batteria e utilizzato solo occasionalmente.

---

## 2. Architettura hardware

Il cuore del sistema è una scheda ESP32 DevKit V1, scelta non tanto per la connettività quanto per la flessibilità, la disponibilità di GPIO e soprattutto il supporto nativo al deep sleep, che permette di contenere i consumi in modo significativo.

La visualizzazione è affidata a un SSD1306 OLED Display da 128x64 pixel con interfaccia I2C. Questo componente introduce un vincolo progettuale importante: lo spazio a disposizione è estremamente limitato, e questo influenza direttamente tutte le scelte di interfaccia. Non è possibile pensare a una visualizzazione “completa” di tutte le informazioni contemporaneamente; diventa necessario progettare una UI compatta e dinamica.

Per la gestione del tempo viene utilizzato un modulo RTC, idealmente un DS3231 RTC Module, anche se in fase di simulazione può essere sostituito da un DS1307 RTC Module. Questo componente garantisce che la data e l’ora rimangano corrette anche quando il microcontrollore è spento.

L’interazione utente è basata su tre pulsanti fisici collegati in modalità pull-up interna. Questa scelta impone una progettazione molto rigorosa dell’interfaccia, perché tutte le operazioni devono essere eseguibili con un input estremamente limitato. È presente anche un LED opzionale, utile principalmente in fase di debug o come indicatore dello stato di accensione.

L’alimentazione è pensata tramite batteria esterna, con accensione manuale e spegnimento gestito via software. Questo elimina la dipendenza dall’auto e rende il dispositivo completamente indipendente.

---

## 3. Architettura software

Il sistema è sviluppato in C++ utilizzando il framework Arduino per ESP32. Questa scelta è coerente con la natura del progetto: consente uno sviluppo rapido e l’utilizzo di librerie consolidate senza entrare nella complessità dell’ESP-IDF.

La gestione del display è affidata alle librerie Adafruit SSD1306 e Adafruit GFX Library, che offrono un livello di astrazione sufficiente per disegnare testo e interfacce semplici. Per il modulo RTC viene utilizzata RTClib, che semplifica l’accesso alla data e all’ora.

Dal punto di vista logico, il sistema è organizzato come una macchina a stati. Questo è un punto centrale del progetto: invece di avere un flusso lineare, il comportamento del dispositivo dipende dallo stato corrente, che può essere visualizzazione della lista, modifica di un valore o stato di sleep. Questa scelta rende il sistema più prevedibile e più facile da estendere in futuro.

---

## 4. Modello dei dati

Le informazioni gestite dal sistema non sono trattate come semplici stringhe, ma come entità strutturate. Ogni voce rappresenta una scadenza e contiene un nome, un tipo e un valore. Il tipo è fondamentale perché distingue tra dati temporali, come una data, e dati numerici, come i chilometri per un tagliando.

Questa distinzione, anche se inizialmente può sembrare superflua, diventa cruciale quando si introduce la modifica dei valori. Una data richiede una logica diversa rispetto a un contatore di chilometri, e anticipare questa differenza evita refactoring complessi in seguito.

---

## 5. Interfaccia utente

La scelta dell’interfaccia è stata guidata principalmente dalle limitazioni del display. La soluzione più efficace è una lista scrollabile verticale, che mostra un sottoinsieme degli elementi disponibili e permette di navigare tra di essi.

La schermata principale presenta una serie di voci con un indicatore visivo della selezione corrente. L’utente può muoversi tra gli elementi utilizzando i pulsanti su e giù, mentre il pulsante di conferma consente di entrare nella modalità di modifica. La presenza di un offset di scroll separato dall’indice selezionato è una scelta tecnica importante: permette di gestire liste più lunghe senza complicare il rendering.

Un aspetto cruciale è la leggibilità. I nomi devono essere abbreviati e i valori allineati in modo coerente, perché anche piccoli disallineamenti diventano evidenti su uno schermo così piccolo.

---

## 6. Modalità di modifica

Quando l’utente seleziona una voce, il sistema passa a una schermata dedicata alla modifica. Questa scelta è intenzionale: evitare la modifica inline nella lista migliora la chiarezza e riduce il rischio di errori.

La schermata di modifica mostra il nome della voce e il valore associato. Il valore viene evidenziato tramite lampeggio, senza introdurre un cursore esplicito. Questa soluzione mantiene l’interfaccia pulita, ma richiede che il contesto sia chiaro, altrimenti l’utente potrebbe non capire cosa sta succedendo.

Il lampeggio è gestito in modo non bloccante, tipicamente tramite un timer basato su millis, alternando la visibilità del valore. Durante questa fase, i pulsanti permettono di modificare il valore e confermarlo.

Va sottolineato un limite: senza una gestione per campo, la modifica di valori complessi come una data è semplificata e meno precisa. Questo è accettabile in una prima versione, ma rappresenta un possibile punto di evoluzione.

---

## 7. Gestione energetica

Il dispositivo è progettato per consumare energia solo quando necessario. Dopo un periodo di inattività, entra automaticamente in deep sleep. Questo comportamento è fondamentale per l’uso a batteria.

Il risveglio avviene tramite i pulsanti, configurati come sorgenti di wake-up. Inoltre, è previsto uno spegnimento manuale tramite pressione prolungata del pulsante di conferma. Questa doppia modalità garantisce sia efficienza che controllo da parte dell’utente.

---

## 8. Vincoli e compromessi

Il progetto è fortemente influenzato dai vincoli hardware, in particolare dalle dimensioni del display e dal numero limitato di input. Questo obbliga a fare scelte precise e a rinunciare a funzionalità che sarebbero naturali in contesti più ricchi.

Il compromesso principale è tra semplicità e precisione. Un’interfaccia minimale è più veloce da usare, ma meno flessibile. Allo stesso modo, la gestione semplificata dei dati riduce la complessità iniziale ma limita alcune operazioni avanzate.

---

## 9. Strategia di sviluppo

Lo sviluppo deve procedere per incrementi, validando ogni componente prima di passare al successivo. È importante partire dalla visualizzazione, poi integrare il tempo reale, quindi l’input e solo successivamente costruire la logica della UI.

Questo approccio evita di accumulare complessità e rende più facile individuare eventuali problemi. In un sistema embedded, dove il debugging è più difficile rispetto al software tradizionale, questa disciplina è essenziale.

---

## 10. Considerazioni finali

Il progetto, nella sua semplicità apparente, è in realtà un buon esercizio di progettazione embedded. Il punto critico non è la tecnologia utilizzata, ma la capacità di costruire un’interfaccia efficace con risorse limitate.

La scelta della lista scrollabile e della separazione tra visualizzazione e modifica fornisce una base solida. Da qui è possibile evolvere il sistema aggiungendo funzionalità, migliorando la gestione dei dati o raffinando l’esperienza utente, senza dover ripensare completamente l’architettura.
