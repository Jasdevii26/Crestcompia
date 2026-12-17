<p align="center">
  <img src="launcher/icon/eshmel-weave.png" alt="Eshmel Weave" width="160">
</p>

<h1 align="center">Eshmel Weave</h1>

<p align="center">
  <b>Una recompilación estática de <i>Fire Emblem: Fortune's Weave</i> (Nintendo Switch 2) a un juego nativo de Windows, con Linux y Steam Deck a través de Proton. Código nativo, no emulación.</b>
</p>

<p align="center">
  <i>Un fork de <a href="https://github.com/Dittobyte/Crest">Crest</a> (a su vez fork de <a href="https://github.com/xinthefreefallxai/ObeliskChamber">ObeliskChamber</a>) con un launcher nuevo, atajos de botones, partidas compartidas entre PCs y mods propios.</i><br>
  <a href="README.md">English</a> · <b>Español</b>
</p>

<p align="center">
  <a href="../../releases/latest"><img src="https://img.shields.io/badge/%E2%AC%87_Descargar-Windows-d9ac3f?style=for-the-badge&labelColor=14161c" alt="Descargar para Windows"></a>
  <a href="../../releases/latest"><img src="https://img.shields.io/badge/%E2%AC%87_Descargar-Linux-e95420?style=for-the-badge&labelColor=14161c" alt="Descargar para Linux"></a>
  <a href="../../releases/tag/mods-v0.2.1"><img src="https://img.shields.io/badge/%E2%AC%87_Descargar-mods-5fb3a1?style=for-the-badge&labelColor=14161c" alt="Descargar los mods de Eshmel Weave"></a>
</p>

> [!IMPORTANT]
> **Aquí no se incluye ni se puede descargar ningún archivo del juego.** Este proyecto solo contiene sus propias herramientas y su
> runtime. Para jugar necesitas tu propia copia del juego, volcada legalmente; todo lo que lee el juego ocurre en tu PC. Ver
> [LEGAL.md](LEGAL.md).
>
> El juego se construye en tu máquina a partir de tus archivos, así que el resultado contiene el juego. Es para tu uso personal: no lo
> compartas.

> [!NOTE]
> **Hecho con IA, supervisado por personas.** La mayor parte del código y la documentación la escriben agentes de IA bajo la dirección
> de los mantenedores, que prueban cada versión y deciden qué se integra. [CLAUDE.md](CLAUDE.md) recoge las reglas de esos agentes.

## Qué es

El código ARM64 del juego se traduce a C++ y se compila como un programa normal de Windows, sobre un pequeño runtime que sustituye al
software de sistema de la consola y dibuja con Vulkan. Tiene 60 o 120 FPS con correcciones de velocidad, DLSS / FSR 3 / XeSS,
ultrapanorámico, HDR, presets gráficos, soporte de mods (RomFS, `.ips` / `.pchtxt` y mods DLL) y un launcher que lo prepara todo a
partir de tu volcado. La lista completa está en el [README en inglés](README.md#features).

## Qué añade Eshmel Weave

Todo lo que tiene Crest, más:

- **Un launcher con aspecto nuevo**: barra lateral, pestañas arriba (Home, What's New, Mods, Game settings, Settings), una página de
  inicio con un gran botón Play o Set up y tu propia imagen de fondo, y traducción parcial al español (el inglés sigue por defecto).
- **Mods > Switches**: un interruptor por cada mod instalado, agrupados en Gameplay, Interfaz y Rendimiento.
- **Ajustes del juego > Perfil**: **Ultra** (Turbo en Armoury Crate), **Alta** (Rendimiento) y **Media** (Silencioso), ajustados y
  medidos en la ROG Ally X, o **Personalizado**, tus propios valores. Cada ajuste del perfil se puede cambiar, y tus valores
  personalizados se guardan al elegir un perfil.
- **Partidas compartidas entre PCs** (Settings > Launcher, apagado por defecto): guarda la carpeta de partidas en OneDrive o Google
  Drive y juega en sobremesa, portátil y consola portátil. Play se bloquea mientras otro PC está jugando y se hace una copia de
  seguridad antes de cada Play.
- **Atajos y botones traseros** (F1 > Controls): avance rápido (mantener o alternar, de 2x a sin límite), el menú, el contador de FPS
  y captura de pantalla, cada uno en una tecla o un botón libre del mando. Nada viene asignado. En la ROG Ally, asigna M1/M2 a teclas
  en Armoury Crate SE primero.
- **Perfil de batería automático** (Ajustes del juego > Perfil, apagado por defecto; activado en Alta): en un PC portátil como la ROG Ally X el juego sigue al
  cargador mientras corre. Desconectado, el juego baja a 40 fps (una de cada tres actualizaciones de una pantalla de 120 Hz) y baja la
  escala de render; conectado, vuelven tus ajustes normales. El resto de tus valores en EshmelWeave.ini no cambia.
- **Tarjetas informativas en pantalla para mods de código** (`crest.hud`).
- **Los mods de Eshmel Weave**, como descarga aparte (ver abajo).

El buscador de actualizaciones del launcher sigue las versiones de este repositorio. Los archivos llevan el nombre de Eshmel Weave
(`EshmelWeave-launcher.exe`, `EshmelWeave.exe`, `EshmelWeave.ini`, `EshmelWeave.log`). `save\`, `mods\` y `Crest.ini` de una instalación
de Crest sirven: cópialos y el launcher (o el juego) convierte `Crest.ini` en `EshmelWeave.ini` con tus ajustes, carpeta de partidas incluida.

## Requisitos

- Windows 10 u 11 de 64 bits (o Linux / Steam Deck con Proton)
- Una CPU de 64 bits con SSE4.2 y POPCNT, y una GPU con Vulkan 1.3 y drivers al día
- 16 GB de RAM y unos 30 GB libres en disco
- Tu propio volcado descifrado del juego con la actualización **131072**: una carpeta con `exefs\` y `romfs\`, una carpeta con
  `base\` y `updates\<versión>\`, o un paquete [`.nup`](https://github.com/a55uka/nup)

## Instalación

1. Descarga `EshmelWeave-<versión>-win64.zip` de [Releases](../../releases) y extráelo en su propia carpeta
   (en Linux: `EshmelWeave-<versión>-linux-x64.tar.gz` y `EshmelWeave-launcher.AppImage`).
2. Ejecuta `EshmelWeave-launcher.exe`.
3. Elige tu carpeta de volcado (o archivo **.nup**) y pulsa **Set up**. El launcher comprueba tus archivos, construye el juego en tu
   PC y prepara los shaders. La primera vez tarda; puedes pausarlo y seguir después.
4. Pulsa **Play**.

Para actualizar: extrae la nueva versión en otra carpeta, copia `save\` (y `mods\`) y vuelve a pulsar **Set up**.

## Mods de Eshmel Weave

Descarga `EshmelWeave-mods-<versión>.zip` de la [versión de mods](../../releases/tag/mods-v0.2.1) y extráelo en la carpeta de
`EshmelWeave-launcher.exe`. No contiene archivos del juego; el parche de reclutamiento se genera en tu PC desde tu propio archivo.

| Mod | Qué hace | Después de instalar |
|---|---|---|
| `levelup_min_stats` | Al menos 5 estadísticas suben en cada subida de nivel | Set up |
| `exam_no_level_penalty` | Los exámenes de clase ignoran el nivel de la unidad | Set up |
| `gift-info` | Regalos favoritos y apoyo ganado del personaje con el que hablas, en una tarjeta en pantalla | Reiniciar el juego |
| `growth-info` | Ritmo de mejora de la unidad en su clase y en la clase del cursor, en las pantallas de cambio de clase y examen, y estadísticas coloreadas por la clase (verde sube, rojo baja el crecimiento) en la ventana del personaje | Set up (para los colores) |
| `scout_requirements_80` | Requisitos de reclutamiento (apoyo, fama, oro, objetos) -80% | Ejecutar `make_ips.cmd` una vez en su carpeta |

Cada mod se activa o desactiva en la página Mods del launcher o en el menú **DLC / Mods** del juego. Cómo hacer mods propios:
[docs/MODDING.md](docs/MODDING.md).

## Problemas

Abre un [issue](../../issues) con `EshmelWeave.log`, tu GPU, driver y versión de Windows. No adjuntes archivos del juego ni nada hecho a
partir de ellos. Soluciones comunes: [Troubleshooting](README.md#troubleshooting).

## Compilar desde el código

Ver [docs/BUILDING.md](docs/BUILDING.md) y [docs/PGO.md](docs/PGO.md).

## Créditos

Eshmel Weave es un fork de **[Crest](https://github.com/Dittobyte/Crest)** de Dittobyte y sus colaboradores, que a su vez es un fork
de **[ObeliskChamber](https://github.com/xinthefreefallxai/ObeliskChamber)** de xinthefreefallxai. Casi todo este proyecto es trabajo
suyo. La lista completa de proyectos, herramientas y bibliotecas en las que se basa está en los [créditos del README en
inglés](README.md#credits).

## Licencia

GPL-3.0 ([LICENSE](LICENSE)), igual que Crest y ObeliskChamber. El código de cada versión es la etiqueta (tag) desde la que se
construyó. El código de terceros mantiene su propia licencia. La licencia no concede nada sobre el juego de Nintendo.

Eshmel Weave, como Crest, es un proyecto de fans independiente y sin ánimo de lucro, sin relación con Nintendo ni Intelligent Systems
ni respaldado por ellos. *Fire Emblem* y *Nintendo Switch* son marcas de Nintendo.
