# Skywave FT8

**Skywave FT8** es una versión **no oficial** de [WSJT-X](https://wsjt.sourceforge.io/wsjtx.html) 3.0.1 con interfaz moderna en español: tema oscuro, todo en una sola ventana con paneles acoplables, mapa en vivo con banderas y ayudas para hacer tus primeros contactos en FT8.

> ⚠️ **Skywave FT8 no es el WSJT-X oficial ni está afiliado a su equipo.** El decodificador, la transmisión y el control del radio son los de WSJT-X, sin cambios. Lo que cambia es la interfaz. Si buscas el programa oficial, descárgalo de <https://wsjt.sourceforge.io>.

## Qué trae

**Una sola ventana, con paneles que se acoplan y desacoplan**
- Cabecera tipo tablero: frecuencia en grande, banda, modo, barra del ciclo de 15 s, hora UTC y estado (Recibiendo · Armado · Al aire).
- **Actividad de la banda**: tabla con columnas (UTC, señal con barrita de color, DT, Hz, estación con bandera, mensaje, país, distancia). Doble clic contesta; clic derecho abre un menú (contestar, copiar indicativo o mensaje, buscar en QRZ.com).
- **Transmisión**: botones de banda, un letrero grande que dice si **va a transmitir o no** (NO ARMADO · EN ESPERA · ARMADO · AL AIRE), botón **Desarmar** y los mensajes Tx1 a Tx6.
- **Mi QSO**: lo que mandas y lo que te contestan en tu frecuencia RX, con colores legibles.
- **Cascada** con paleta nueva "XE" (oscura).
- Los **controles clásicos** de WSJT-X siguen disponibles en un panel aparte.

Arrastra el título de un panel para sacarlo como ventana; doble clic en el título lo regresa. El acomodo se guarda al salir.

**Mapa en vivo** (View → Mapa en vivo, `Ctrl+Shift+M`)
- Cuatro proyecciones: **centrado en tu estación** (azimutal: distancia y rumbo reales), **plano** (cilíndrica de Miller), **cónica** y **globo 3D** que se gira arrastrando.
- Las estaciones "laten" al llegar y se desvanecen con el tiempo; color por banda, tamaño por señal, borde blanco si llaman CQ.
- **Línea gris** y sombra de la noche, actualizadas cada minuto.
- **¿A quién le contesto?**: lista de quienes llaman CQ ahorita, ordenada por probabilidad de contacto.
- **¿Quién me oye?**: muestra en el mapa a quienes reportaron tu señal en PSK Reporter (solo consulta, no publica nada).
- **Avisos**: notificación de macOS cuando aparece un país nuevo o alguien te contesta.
- **Medidor de bandas**: abierta, regular, floja o cerrada, según lo oído en los últimos 15 minutos.

## Compilar en macOS (Apple Silicon)

Probado en macOS 15+ con Homebrew.

```sh
brew install qt@5 boost gcc fftw libusb cmake autoconf automake libtool pkg-config

# Hamlib 4.7.1, compilado aparte
git clone --depth 1 --branch 4.7.1 https://github.com/Hamlib/Hamlib.git hamlib-src
cd hamlib-src && ./bootstrap && ./configure --prefix="$PWD/../hamlib-prefix" \
  --disable-shared --enable-static --without-cxx-binding
make -j"$(sysctl -n hw.ncpu)" && make install && cd ..

# Skywave FT8
cmake -S skywave-ft8 -B build -DCMAKE_BUILD_TYPE=Release \
  -DCMAKE_OSX_DEPLOYMENT_TARGET=14.0 \
  -DCMAKE_Fortran_COMPILER="$(brew --prefix gcc)/bin/gfortran" \
  -DCMAKE_PREFIX_PATH="$PWD/hamlib-prefix;$(brew --prefix qt@5);$(brew --prefix libusb);$(brew --prefix fftw);$(brew --prefix boost)"
cmake --build build -j"$(sysctl -n hw.ncpu)"
cmake --install build --prefix instalado
codesign --force --deep -s - instalado/wsjtx.app
```

- `CMAKE_OSX_DEPLOYMENT_TARGET=14.0` es necesario: el valor original (10.12) ya no compila con el libc++ actual.
- `cmake --install` puede mostrar errores de `fixup_bundle`; la app funciona igual.

**Recomendación:** ábrela con su propio perfil para no mezclar su configuración con la del WSJT-X oficial:

```sh
open -n instalado/wsjtx.app --args --rig-name=XE
```

(`XE` es solo el nombre del perfil; puedes usar el que quieras.)

La primera vez copia tu configuración de radio, audio e indicativo del perfil normal.

## Créditos y licencia

WSJT-X es obra de Joe Taylor, K1JT, Steve Franke, K9AN, Bill Somerville, G4WJS, y el equipo de desarrollo de WSJT. Ver [README-WSJT-X.md](README-WSJT-X.md) y [AUTHORS](AUTHORS).

Skywave FT8 se distribuye bajo la misma licencia, **GNU GPL v3** (ver [COPYING](COPYING)). El historial de git empieza con el código original de WSJT-X 3.0.1 sin cambios (etiqueta `upstream-3.0.1`), así que puedes ver exactamente qué se modificó con:

```sh
git diff upstream-3.0.1 HEAD
```

Los contornos de los continentes del mapa son de dominio público (Natural Earth).
