# Anvil VST3

Sintetizador de percusion Anvil (originalmente VST2 para Akai MPC) convertido a **VST3 de 64 bits para Windows**
(instrumento, salida estereo).

## Como compilarlo en GitHub
1. Crea un repositorio y sube **todo el contenido** de esta carpeta (incluida `.github`).
2. En la pestana **Actions** corre solo; al terminar baja el artefacto **Anvil-VST3-win64** (`Anvil.vst3`).
3. Copialo a `C:\Program Files\Common Files\VST3\` y reescanea plugins en tu DAW.

El workflow hace: prueba offline del motor (`tools/test_dsp.cpp`) -> compila con JUCE 7.0.12 -> comprueba
compatibilidad con Windows 10 1511 (`tools/check_imports.ps1`).

## Uso
- Arriba estan las 6 paginas: PANEL, SEQUENCER, PATCH 1-3, PATCH 4-6, SETUP, EFFECTS.
- **Perillas**: arrastrar (Shift = ajuste fino), rueda, doble clic = valor por defecto.
- **Palancas**: clic en la posicion que quieras (arriba / medio / abajo).
- **Selectores de cables y efectos**: clic abre la lista (tambien arrastre o rueda).
- **Presets**: en la barra de arriba, a la derecha de EFFECTS: flechas para pasar de preset y clic en el nombre para abrir el panel (49 de fabrica + 128 de usuario). Ahi: nombre, SAVE, LOAD, DELETE, IMPORT / EXPORT de bancos y presets en .json. Las memorias de usuario se guardan en %APPDATA%\Anvil\lib.json y tambien dentro del proyecto del DAW.
- **Zoom**: estira la ventana desde la esquina; el tamano queda guardado.
- **CLOCK = "HOST"** es **el tempo y transporte de tu DAW**.
  El secuenciador suena cuando el DAW esta en play. INT usa TEMPO propio; NOTE avanza un paso por nota MIDI.
- **MIDI** (SETUP > NOTES PLAY): *Play* toca a la altura de la nota (C3 = como esta); *Steps* toca los pasos 1-8 (C1 a G1).

## Que cambia respecto del original
- El motor y los efectos (`engine.h`, `fx.h`, `fx_blocks.h`) y los 49 programas son los del original, sin cambios.
- Los programas van por la lista de presets del VST3, no como parametro. TRIGGER y ADVANCE son solo botones de la
  ventana (no se automatizan).
- Algunos textos dibujados en las paginas siguen nombrando cosas de la MPC (ninguno por ahora).
- No estan los Q-Links ni el registro de diagnostico `trace.h`.

## Estructura
- `Source/Programs.h` parametros y programas | `Source/PluginProcessor.*` plugin | `Source/PluginEditor.*` interfaz
- `skins.zip` imagenes y `TUI.json` (diseno de las paginas; se descomprime al compilar y va dentro del .vst3)

## Diseno
- Placa negra de aluminio cepillado con brillos y sombras, modulos hundidos con bisel y titulos en negro claro (sin el gris claro de antes).
- Perillas realistas: faldon moleteado negro, tapa de aluminio cepillado con brillo y sombra de contacto, indicador blanco.
- Textos con relieve (luz arriba a la izquierda); las rayas y rotulos de cada perilla ya no chocan con las leyendas.
- Palancas cromadas, LED central ambar con bisel, botones TRIGGER / PLAY-STOP / ADVANCE con relieve y LED con resplandor.
- El valor de la perilla que mueves se ve arriba a la derecha, junto al preset (ya no aparece sobre la perilla).
- Pestana activa en gris oscuro. Logo "Semi-Modular Analog Percussion Synthesizer" en el pie de la ventana.
- Se quitaron las leyendas MIDI IN / MIDI OUT/THRU y el nombre del preset junto a la luz amarilla.
