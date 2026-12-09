# My Click Between Frames (Android)

Mod de Geode para Geometry Dash 2.2091 (Android 32 y 64 bits) que aplica cada toque
en su instante real dentro del frame.

## Instalar
1. Ve a **Releases** y descarga el archivo `.geode`.
2. Cópialo a la carpeta de mods de Geode en tu teléfono (desde el launcher: *Abrir carpeta de mods*, o `Android/data/com.geode.launcher/files/game/geode/mods`).
3. Reinicia el juego.

## Compilar
```
./build_dex.sh                      # genera resources/cbf.dex (hay que subirlo al repo)
geode build --platform android64
geode build --platform android32
```
