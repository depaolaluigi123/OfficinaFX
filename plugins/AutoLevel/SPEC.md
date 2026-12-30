<details open>
<summary><b>EN English</b></summary>

# Officina Auto Level (`Orid`)

Automatic level control: it moves its own fader so that the RMS level follows a target, inside a minimum and maximum range, and holds the fader while the signal is below the sensitivity threshold (silence, breaths).

Detector: mono sum, 100 ms RMS (Bass mode: 150 Hz low-pass and a spill reject that never lets the fast level exceed the 500 ms level by more than 6 dB). Idle threshold (10 ms RMS detector) = -70 dB + 0.5 dB per sensitivity percent. Optional sidechain (music bus): target rises by `musicSensitivity` x (music level - target), at most 12 dB. Fader speed: time constant 1.5 s / 0.6 s / 0.2 s. With `write` on, the fader value is also written to the automatable `riderGain` parameter so the host can record it (the audio thread only publishes the value through an atomic; a 30 Hz message-thread timer writes it to the host inside begin/end change gestures, the gesture closing after about 0.2 s without changes).

Parameter ids are in `src/AutoLevelIds.h`; all plugins also have `mono` and the host `bypass`. Tests (`tests/`) run at 44.1 and 96 kHz. GUI texts are English/Italian. Licence: GPLv3, original code from public techniques.

Recording the fader: enable `write`, put the track in a write mode (Touch, Latch or Write) and play. While the transport runs the gesture stays open, so steady gains are recorded too. Some hosts record changes made by a plugin only while its window is open. The recorded curve documents the fader; it does not drive the gain on playback.

</details>

<details>
<summary><b>IT Italiano</b></summary>

# Officina Auto Level (`Orid`)

Controllo automatico di livello: muove un proprio fader in modo che il livello RMS segua un obiettivo, entro un intervallo minimo e massimo, e tiene fermo il fader mentre il segnale è sotto la soglia di sensibilità (silenzio, respiri).

Rivelatore: somma mono, RMS a 100 ms (modo Basso: passa-basso a 150 Hz e reiezione dei picchi brevi, che impedisce al livello veloce di superare di oltre 6 dB quello a 500 ms). Soglia di inattività (rivelatore RMS a 10 ms) = -70 dB + 0,5 dB per ogni punto percentuale di sensibilità. Sidechain opzionale (bus musica): l'obiettivo sale di `musicSensitivity` x (livello musica - obiettivo), al massimo 12 dB. Velocità del fader: costante di tempo 1,5 s / 0,6 s / 0,2 s. Con `write` attivo il valore del fader viene scritto anche nel parametro automatizzabile `riderGain`, così l'host può registrarlo (il thread audio pubblica solo il valore in un atomico; un timer a 30 Hz sul thread messaggi lo scrive all'host dentro gesti di modifica begin/end, con il gesto che si chiude dopo circa 0,2 s senza variazioni).

Gli id dei parametri sono in `src/AutoLevelIds.h`; tutti i plugin hanno anche `mono` e il `bypass` dell'host. I test (`tests/`) girano a 44,1 e 96 kHz. I testi della GUI sono in inglese/italiano. Licenza: GPLv3, codice originale da tecniche pubbliche.

Registrare il fader: attivare `write`, mettere la traccia in una modalità di scrittura (Touch, Latch o Write) e avviare la riproduzione. Finché il trasporto è in marcia il gesto resta aperto, quindi vengono registrati anche i guadagni stabili. Alcuni host registrano le modifiche fatte da un plugin solo mentre la sua finestra è aperta. La curva registrata documenta il fader: in riproduzione non comanda il guadagno.

</details>
