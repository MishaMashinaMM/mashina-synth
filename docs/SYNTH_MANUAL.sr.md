# MASHINA SYNTH — Uputstvo za korisnike

**Validirana razvojna verzija emulatora. Instalacija na fizički FM1 još nije omogućena.** Otvorite [emulator](https://mishamashinamm.github.io/mashina-synth/emu/) i pritisnite Switch on. Nazivi kontrola su na engleskom. Ne koristite instalere ni uputstva za starije MASHINA, DRUMS, SEQUENCER ili JIANT firmvere.

## Prvi zvuk i navigacija

ALGORITHM bira T1–T4 (povucite dugme naviše/naniže ili koristite ←/→). SELECT menja stranicu (↑/↓); svaki ekran pamti poslednju stranicu tokom sesije. PRESETS bira oscilator/PATCH na EDIT, MOD rutu na LFO i uzorak na SEQ. K1–K4 menjaju označene parametre. Shift+klik drži dugme u emulatoru.

Samo T1 ima početni zvuk. Izaberite T2, otvorite SEL 1/2 i okrenite K1 od OFF do S01 ili drugog uzorka. K2–K4 dodeljuju ostale oscilatore. EDIT, ENV i LFO služe za oblikovanje zvuka. Na GLO 1/8 podesite MIDI kanal i jačinu. Isti MIDI kanal i preklopljene zone daju slojeve, a MIN/MAX omogućavaju podelu klavijature. GLO 6/8 KEYS ALL/SEL određuje lokalne dirke; MIDI CH/SEL spoljašnji MIDI prijem.

## Sinteza

- HOME 1/2: LEVEL, CUTOFF, ATTACK, RELEASE; 2/2: jačine četiri oscilatora.
- SEL 1/2: četiri izvora OFF/S01–S64; 2/2: SYNTH ili DIRECT, direktni uzorak. DIRECT ne briše PATCH.
- EDIT: PRESETS bira OSC 1–4 ili PATCH. MODE/LEVEL/COARSE/FINE; PCM (početak, kraj, petlja, smer), TABLE (početak, veličina, ciklusi, skeniranje), GRAIN (veličina, položaj, rasipanje, skeniranje, gustina, varijacije visine, obrnuti smer, prozor). PATCH: rezonantni filter, ADD/RING/AM/DIFF/XFADE, miks parova i wavefolding.
- ENV: amplitudni ADSR i četiri modulacione envelope ATTACK/HOLD/DECAY/END. LFO: četiri LFO-a i 16 ruta SOURCE/DEST/UNIT/AMOUNT. FX: efekti trake i zajednički efekti.
- ARP 1/2: MODE/RATE/OCT/GATE; 2/2: SWING/PROB/HOLD/ORDER. Zajednički BPM na GLO 6/8.
- REC: 32 CC makroa po projektu. SELECT bira red, OCT+ uči CC pa okrenite dugme ciljnog parametra. ALGORITHM uključuje/isključuje; K1 RANGE/TOGGLE, K2/K3 granice, K4 obrnuti smer; OCT− briše uz potvrdu.

## Mikser i projekti

GLO 1/8: K1 MIDI, K2 VOL, K3 PAN, K4 STATE (ulevo MUTE, udesno ON). ACT je poseban indikator aktivnosti, samo za prikaz. Mute zaustavlja samo odabranu traku, čuva jačinu i PATCH. Držite GLO i pritisnite jednu od prve četiri crne dirke za T1–T4. GLO+OCT−: PANIC.

GLO 2/8 ZONES: MIN/MAX/VMN/VMX; 3/8 TUNING: TRN/FINE/DLY/VEL; 4/8 SENDS: DIST/CHOR/DLY/REV; 5/8 EQ: LOW/MID/HIGH/ON; 6/8 PERFORMANCE: BPM/TUNE/KEYS/MIDI; 7/8 SYSTEM: LOAD/AUDIO OUT/SPEEDUP/TRACKS (4 fiksno); 8/8 BLUETOOTH (simulacija).

SAVE 1/2: K1 A–D, K2 LOAD, K3 ERASE, K4 SAVE; OCT+ potvrđuje, OCT− otkazuje. SAVE 2/2: INIT TRACK/INIT PATCH/INIT PROJECT/COPY TRACK. Kopiranje ne umnožava PCM podatke. Dugo držite REC (~700 ms), zatim FX/SEL/ENV/LFO učitava A/B/C/D. RESTORE LAST je uvek uključen, ali nesačuvane izmene se ne snimaju automatski. Dugo HOME otvara podešavanja kontrola, zvuka i sistema.

## Uzorci, RENDER i rezervne kopije

SEQ: samo popunjeni slotovi; PRESETS bira, SELECT lista/detalji, K1 ALL/USED/UNUSED/USE, K2 SLOT/NAME/SIZE/USAGE, K3 tačan broj korišćenja. OCT+ preslušava, OCT− zaustavlja. PLAY renderuje PATCH kao suvi C4: K1 DEST, K2 LENGTH, K3 RATE, K4 LOOP; druga strana LOOP START/XFADE/FORMAT PCM16 ili PCM8. OCT+ potvrda, OCT− otkazivanje. Izvori korišćeni u projektima su zaštićeni; RENDER ne menja PATCH niti prebacuje na DIRECT.

Web Library: 64 zajednička slota, 304 KiB, mono PCM8/16, 8–44,1 kHz; najveći neprekinuti uzorak 268 KiB, alokacija u blokovima od 16 bajtova. Uvezite WAV, odaberite frekvenciju i format. .SMP spaja navedene uzorke, .PATCH menja sintezu jedne trake, .PROJECT uvozi u sačuvani slot (učitavanje odvojeno), .SYNTH zamenjuje sve, uključujući prazne slotove, radni projekat i opcionalne postavke uređaja. Izvezite .SYNTH pre izmena i nadogradnji. Potpuni uvoz se proverava u odvojenoj instanci pre zamene. Sačuvajte radni projekat ako želite izmene posle ponovnog pokretanja. Promena/brisanje uzorka zaustavlja sve note; nekompatibilni izvori se privremeno suspenduju. Podaci su lokalni u pregledaču.

Detaljno [uputstvo na engleskom](SYNTH_MANUAL.md). Fizički transfer, instalacija, testovi uređaja i konačni fabrički uzorci/projekat A još nisu završeni.
