# CYBER PAINTER — Plugin VST3 Creativo de Línea de Tiempo (Windows x64 / REAPER)

**CYBER PAINTER** te permite capturar audio directamente desde una pista de REAPER, pintar 14 efectos creativos sobre la forma de onda, dibujar una curva de automatización de volumen, editar los parámetros específicos de cada bloque en el panel inferior contextual y arrastrar el resultado (`.wav`) de vuelta a tu pista de REAPER.

## Características principales
* **Ventana amplia y redimensionable:** Tamaño inicial cómodo (`1280x760`, escalable hasta `1920x1150`) pensado para dibujar bloques y curvas con precisión en REAPER.
* **14 efectos integrados:** `SWELL`, `STUTTER`, `REVERSE`, `TAPE`, `DELAY`, `REVERB`, `PAN`, `FILTER`, `PHONE`, `CRUSH`, `PITCH`, `GATE`, `DOUBLER` y `HARMONY` (armonizador vocal de hasta 3 voces).
* **Automatización de volumen dibujable (`VOL`):** Activa `VOL` en la barra derecha para crear/mover nodos con clic izquierdo y borrar con clic derecho.
* **Panel inferior 100% contextual:** Haz clic en cualquier bloque pintado para desplegar y editar sus controles y gráfico propios.
* **Flujo directo con REAPER:** `CAPTURE`, `NEW TAKE`, `PLAY`, `ORIGINAL` (A/B), `LIVE` (tiempo real), `DRAG TO DAW` y `DRAG FX ONLY` (arrastra directamente a una pista de REAPER).

---

## Cómo compilarlo automáticamente en GitHub (sin instalar compiladores)

1. **Descomprime** el archivo `CYBER_PAINTER_PROYECTO.zip` en tu PC.
2. **Crea un repositorio nuevo** en GitHub (por ejemplo `CYBER-PAINTER`).
3. **Sube TODOS los archivos** que están dentro de la carpeta `CYBER_PAINTER/` al repositorio.
   * **IMPORTANTE EN WINDOWS:** La carpeta `.github` puede estar oculta en el Explorador de Windows. Activa *Ver > Mostrar > Elementos ocultos* antes de arrastrar los archivos a GitHub, o crea manualmente el archivo `.github/workflows/build-windows.yml` desde la web de GitHub.
4. Ve a la pestaña **Actions** de tu repositorio en GitHub.
5. Verás ejecutarse el flujo **Build CYBER PAINTER VST3 (Windows x64)**. Espera unos minutos hasta que aparezca la marca verde (✓).
6. Haz clic en la compilación completada, baja hasta la sección **Artifacts** y descarga **`CYBER_PAINTER_VST3_Windows_x64`**.
7. Descomprime el archivo descargado y copia la carpeta **`CYBER PAINTER.vst3`** dentro de:
   ```
   C:\Program Files\Common Files\VST3\
   ```
8. Abre **REAPER** → *Options > Preferences > Plug-ins > VST* → haz clic en **Re-scan** y busca **CYBER PAINTER**.
