# MASHINA SYNTH — Manual de usuario

**Vista previa validada en navegador. No hay instalador para el FM1 físico.** Abre el [emulador](https://mishamashinamm.github.io/mashina-synth/emu/) y pulsa Switch on. Los nombres de pantalla se mantienen en inglés. No utilices los instaladores ni las instrucciones de MASHINA, DRUMS, SEQUENCER o JIANT anteriores.

## Primer sonido y navegación

ALGORITHM selecciona T1–T4 (arrastra verticalmente el mando o usa ←/→). SELECT cambia de página (↑/↓); cada sección recuerda su última página durante la sesión. PRESETS elige el oscilador/PATCH en EDIT, la ruta en LFO o la muestra en SEQ. K1–K4 editan los parámetros indicados. En el emulador, Shift+clic mantiene pulsado un botón.

Solo T1 tiene una asignación inicial. Selecciona T2, abre SEL 1/2 y gira K1 desde OFF hasta S01 u otra muestra. K2–K4 asignan los demás osciladores. Ajusta el sonido en EDIT, ENV y LFO. En GLO 1/8 selecciona el canal MIDI y el volumen. Para superponer pistas, usa el mismo canal y zonas compatibles; para un teclado dividido, limita MIN/MAX de cada pista. KEYS=ALL/SEL en GLO 6/8 define las teclas locales; MIDI=CH/SEL define la recepción externa.

## Síntesis y controles

- HOME 1/2: LEVEL, CUTOFF, ATTACK, RELEASE; 2/2: nivel de los cuatro osciladores.
- SEL 1/2: cuatro fuentes OFF/S01–S64. 2/2: SYNTH o DIRECT, muestra directa. DIRECT conserva el PATCH editable.
- EDIT: PRESETS elige OSC 1–4 o PATCH. MODE/LEVEL/COARSE/FINE; PCM (inicio, fin, bucle, dirección), TABLE (inicio, tamaño, ciclos, barrido), GRAIN (tamaño, posición, dispersión, barrido, densidad, variación de tono, reversa, ventana). PATCH incluye filtro resonante, interacción ADD/RING/AM/DIFF/XFADE, mezcla y wavefolding.
- ENV: ADSR de amplitud y cuatro envolventes de modulación ATTACK/HOLD/DECAY/END. LFO: cuatro LFO y 16 rutas SOURCE/DEST/UNIT/AMOUNT. FX: efectos de pista y compartidos.
- ARP 1/2: MODE/RATE/OCT/GATE; 2/2: SWING/PROB/HOLD/ORDER. BPM compartido en GLO 6/8.
- REC: 32 asignaciones CC por proyecto. SELECT elige fila; OCT+ aprende CC y luego el mando del destino. ALGORITHM activa/desactiva; K1 RANGE/TOGGLE, K2/K3 extremos, K4 inversión; OCT− elimina con confirmación.

## GLO y proyectos

GLO 1/8: K1 MIDI, K2 VOL, K3 PAN, K4 STATE (izquierda MUTE, derecha ON). ACT es indicador de actividad independiente, de solo lectura. Silenciar conserva el volumen y el PATCH, detiene solo esa pista. Mantén GLO y pulsa una de las cuatro primeras teclas negras para alternar T1–T4; GLO+OCT−: PANIC.

GLO 2/8 ZONES: MIN/MAX/VMN/VMX; 3/8 TUNING: TRN/FINE/DLY/VEL; 4/8 SENDS: DIST/CHOR/DLY/REV; 5/8 EQ: LOW/MID/HIGH/ON; 6/8 PERFORMANCE: BPM/TUNE/KEYS/MIDI; 7/8 SYSTEM: LOAD/AUDIO OUT/SPEEDUP/TRACKS (4 fijas); 8/8 BLUETOOTH (simulado).

SAVE 1/2: K1 A–D, K2 LOAD, K3 ERASE, K4 SAVE; OCT+ confirma, OCT− cancela. SAVE 2/2: INIT TRACK/INIT PATCH/INIT PROJECT/COPY TRACK. Copiar no duplica muestras. Mantén REC (~700 ms), luego FX/SEL/ENV/LFO para recuperar A/B/C/D. RESTORE LAST siempre activo; los cambios no guardados no se conservan al reiniciar. Mantén HOME para ajustes de controles, audio y sistema.

## Muestras, renderizado y copias

SEQ muestra las muestras pobladas: PRESETS selecciona, SELECT alterna lista/detalles, K1 filtro ALL/USED/UNUSED/USE, K2 orden SLOT/NAME/SIZE/USAGE, K3 número de usos; OCT+ escucha, OCT− detiene. PLAY renderiza el PATCH a una muestra seca C4: K1 DEST, K2 LENGTH, K3 RATE, K4 LOOP; página 2 LOOP START/XFADE/FORMAT PCM16 o PCM8. OCT+ confirma, OCT− cancela. Protege fuentes usadas por proyectos; no cambia el PATCH ni activa DIRECT.

En Web Library: 64 slots compartidos, 304 KiB, PCM8/16 mono, 8–44,1 kHz; máximo continuo 268 KiB, redondeo a 16 bytes. Importa WAV y elige tasa/formato. .SMP combina las muestras indicadas; .PATCH sustituye síntesis de una pista; .PROJECT importa a un slot guardado (LOAD separado); .SYNTH sustituye todo, incluidas posiciones vacías, proyecto en edición y preferencias opcionales. Exporta .SYNTH antes de cambios o actualizaciones. Importación completa se verifica aisladamente antes de sustituir. Guarda el proyecto de trabajo para conservar cambios tras reiniciar. Cambiar/borrar muestras detiene notas globalmente; referencias incompatibles quedan suspendidas. El almacenamiento es local al navegador.

Para detalles adicionales consulta el [manual completo en inglés](SYNTH_MANUAL.md). Todavía no hay transferencia física ni instalación autorizada; falta validar el hardware y preparar el banco y proyecto A definitivos.
