# StreamDeck — app de Windows

App de bandeja en C# / WPF (.NET 11) que habla con la placa por el canal HID vendor. El contrato está en
[`docs/protocolo-usb.md`](../docs/protocolo-usb.md).

## Qué hace (por ahora)

- Busca la placa (VID `303A`, PID `1001`, página de uso `FF00`) y **se reconecta sola** cuando se reinicia o
  se graba el firmware.
- Manda **HELLO cada 2 s**: la placa enciende el chip "APP" de su franja.
- Al conectarse lee `/deck.json` y ejecuta las acciones que le tocan:
  - **`launch`**: programas, documentos y URLs.
  - **`text`**: escribe Unicode carácter a carácter.
- Si la configuración cambia desde otra herramienta (`deckctl.py`), la vuelve a leer al notar el cambio de
  número de páginas; si no, con **Releer configuración**.
- Icono en la bandeja con el estado. Cerrar la ventana la oculta. **Salir** cierra la app.
- **Iniciar con Windows**: un valor en `HKCU\...\Run` que la arranca oculta (`--oculta`).
- Una sola instancia: abrirla otra vez muestra la ventana de la que ya corre.

Sustituye a `python tools/deckctl.py listen --run`. No hace falta cerrar la app para usar `deckctl.py`: los
dos pueden tener la placa abierta a la vez.

## Instalar

```
powershell -ExecutionPolicy Bypass -File app\install.ps1              # instalar o actualizar
powershell -ExecutionPolicy Bypass -File app\install.ps1 -AutoStart   # y arrancar con Windows
powershell -ExecutionPolicy Bypass -File app\install.ps1 -Uninstall   # quitarla
```

- **Qué hace:**
  - Compila en Release, autocontenida: lleva .NET dentro y funciona en un PC sin el runtime; unos 160 MB.
  - La instala en `%LOCALAPPDATA%\Programs\StreamDeck`, sin permisos de administrador.
  - Crea el acceso directo **StreamDeck** en el menú Inicio.
  - Si el arranque con Windows ya estaba activado, lo apunta al exe instalado.
  - Arranca la app.
- **Actualizar** es volver a ejecutarlo: cierra la app abierta y sustituye la carpeta entera.
- **No va en un solo archivo:** con `PublishSingleFile`, WPF revienta al arrancar
  (`BadImageFormatException` en `DirectWriteForwarder.dll`, que es C++/CLI y no se carga desde el paquete).
- **Lo que no toca:** la configuración de la Deck y los iconos viven en la placa. Desinstalar no los toca.

## Compilar

Requisitos: Visual Studio 2026 (carga de trabajo «Desarrollo de escritorio de .NET») o el SDK de .NET 11.

```
cd app
dotnet build
dotnet run --project StreamDeckApp
```

En Visual Studio basta con abrir `StreamDeck.slnx`. `nuget.config` añade nuget.org (una instalación limpia
solo trae la fuente de paquetes sin conexión de Visual Studio).

Dependencias: [HidSharp](https://www.nuget.org/packages/HidSharp) (HID) y `System.IO.Hashing` (CRC-32).

## Estructura

| Carpeta | Contenido |
|---|---|
| `Protocol/` | `Proto` (constantes), `DeckDevice` (tramas y órdenes), `DeckLink` (conexión, reconexión, HELLO) |
| `Actions/` | `ActionRunner` (cola de launch/text) y `TextTyper` (SendInput Unicode) |
| `Shell/` | Icono de bandeja, registro de actividad y arranque con Windows |

## Editor de la Deck

Botón **Editar la Deck…** (o en el menú de la bandeja). Al abrirse lee `/deck.json` y los iconos de la placa;
si la placa usa la configuración embebida, abre esa (la lee de `firmware/src/deck/DeckDefault.h`, que va
incrustado en el exe).

- **Páginas:** añadir, duplicar, eliminar, subir y bajar. Los saltos «ir a la página N» se corrigen solos
  al mover o borrar.
- **Teclas:** rótulo, segunda línea, color e icono, y la acción con su editor propio:
  - Atajo de teclado: se captura pulsándolo, por posición física (teclado US, como lo manda la placa).
    Mientras el cuadro de captura tiene el foco, un gancho de teclado se queda las teclas antes que Windows,
    así que también se capturan las del sistema (Win+Mayús+S, Win+E…). No se pueden capturar
    Ctrl+Alt+Supr ni Win+L.
  - Abrir:
    - **Elegir app…** lista las apps del menú Inicio (shell:AppsFolder), incluidas las de la Store,
      Office y los juegos de Steam. Pone la ruta `shell:AppsFolder\<AppID>`, el rótulo y el icono, y no
      depende de ningún acceso directo.
    - Un **acceso directo** (`.lnk` o `.url`) soltado o elegido se lee y se guarda su **destino**, así que
      borrarlo del escritorio no rompe la tecla. Los que no apuntan a un archivo normal (Store, algunos de
      Office) se guardan tal cual, con un aviso.
  - Multimedia, página, MQTT o escribir texto.
- **Encoders:** las 3 entradas de cada uno, por página. «Por defecto» deja la acción del firmware.
- **Iconos:**
  - Se importan de una imagen (PNG, JPG, ICO…) o del icono de un programa, acceso directo o
    documento.
  - **Soltar un archivo sobre una tecla** le pone su icono. Si es un programa y la tecla no tenía
    acción, también la acción de abrirlo.
- **Arrastrar** una tecla sobre otra las intercambia. También Copiar, Pegar y Vaciar (Ctrl+C, Ctrl+V, Supr).
- **Validación** en vivo con las mismas reglas que el firmware: longitudes, nombres de teclas y páginas.
- **Guardar en la placa:**
  1. Sube los iconos nuevos.
  2. Sube `/deck.json`.
  3. Manda RELOAD. Si la placa la rechaza, muestra el motivo y la placa sigue con la anterior.
  4. Borra los iconos que ya no usa ninguna tecla.
- **Importar y exportar JSON:** para copias de seguridad. Los iconos se quedan en la placa.
