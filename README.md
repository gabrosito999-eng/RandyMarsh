# RandyMarsh - Code Editor

Editor de código en C con ventana propia usando **SDL2** y **SDL2_ttf**, fondo negro y selector de archivos con navegación tipo GRUB.

## Características
- Ventana nativa titulada **RandyMarsh - Code Editor** (sin depender de correr dentro de una terminal).
- Selector de archivos y carpetas estilo GRUB con flechas `↑` / `↓`.
- Navegación por directorios (`Enter` para entrar, `Backspace` para subir a `..`, carpetas ordenadas primero).
- Crear archivos nuevos (`N`) y carpetas (`K`) desde el menú.
- Borrar archivos o carpetas vacías (`D`) con confirmación (`S` / `N`).
- Editor de texto con cursor, saltos de línea, guardado (`Ctrl+S`) y regreso al menú (`ESC`).
- Soporte para fuente `.ttf` retro (`Px437_IBM_VGA8.ttf` si está junto al ejecutable, con respaldo a `DejaVuSansMono.ttf`).

## Requisitos (Linux / WSL)
- `gcc`
- `libsdl2-dev`
- `libsdl2-ttf-dev`

Instalación en Ubuntu/Debian/WSL:
```bash
sudo apt update
sudo apt install -y build-essential libsdl2-dev libsdl2-ttf-dev
