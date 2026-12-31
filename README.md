# Tenger – képernyőkímélő

Viharos, éjkék tengerfelszín izzó kék fényerekkel, végtelenített hullámzással. Windowsra, Linuxra és böngészőbe.

![A tenger működés közben](docs/tenger.jpg)

*Stormy night-sea screensaver for Windows, Linux (X11/XScreenSaver) and the browser, rendered with a single OpenGL fragment shader.*

## Telepítés Windowsra

1. Töltsd le a [tenger-windows.zip](https://github.com/DarkHeadShadow/tenger/raw/main/letoltes/tenger-windows.zip) fájlt, és csomagold ki egy állandó helyre.
2. Kattints jobb gombbal a `Tenger.scr` fájlra, és válaszd a **Telepítés** menüpontot.
3. Állítsd be a várakozási időt, majd kattints az OK gombra.

A fájl nincs digitálisan aláírva, ezért a SmartScreen első indításkor figyelmeztethet („További információ” → „Futtatás”).

A **Beállítások…** gombbal élő előnézet mellett állítható a sebesség, a hullámmagasság, a fényerek, a tajték, a fényerő, a nézet és a részletesség:

![Beállítások](docs/beallitasok.png)

## Telepítés Linuxra

Töltsd le és csomagold ki a [tenger-linux.tar.gz](https://github.com/DarkHeadShadow/tenger/raw/main/letoltes/tenger-linux.tar.gz) fájlt, majd a kibontott mappában:

```sh
sh install.sh
```

A program a `~/.local/bin/tenger` helyre kerül, és ha van `~/.xscreensaver` fájlod, az XScreenSaver listájára is. Ablakban így próbálható ki: `tenger --window`.

## Böngészőben

Nyisd meg a `web/index.html` fájlt. Kattintás vagy F: teljes képernyő, ↑/↓: sebesség, N: másik nézet.

## Fordítás forrásból

```sh
make linux      # gcc, libx11-dev, libgl-dev
make windows    # mingw-w64
```

Az eredmény a `build/` mappába kerül.

| Mappa | Tartalom |
|---|---|
| `common/` | a közös shader és OpenGL-renderelő |
| `windows/` | a `.scr` program és a beállítóablak |
| `linux/` | az X11-es program és a telepítő |
| `web/` | a WebGL-változat |
| `letoltes/` | a kész csomagok |

A hullámok fázisait a processzor dupla pontossággal számolja, és egy periódusra vágva adja át a shadernek, ezért a kép napokig tartó futás után is éles marad.

## Szerző

© 2026 [DarkHeadShadow](https://github.com/DarkHeadShadow)
