Eshmel Weave mods
=================
(Espanol abajo)

Mods for Fire Emblem: Fortune's Weave (update 131072) running on Eshmel Weave or Crest.
They contain no game files: code patches are addresses plus our own instructions, and the
recruitment patch is built on your PC from your own game file.

Install
-------
1. Extract this zip into the folder that has EshmelWeave-launcher.exe, so the mods land in its
   mods\ folder (Play > Open mods folder; if you set another game folder, use that one).
   If you installed these mods before under other folder names (for example "Exam No Level
   Penalty"), delete those old folders so no mod is loaded twice.
2. Recruitment -80%: open mods\scout_requirements_80 and double-click make_ips.cmd once
   (or drag your romfs\GameData\Reliance.bin onto it). It finds the file the game reads
   (EshmelWeave.ini, [fs] romfs) and writes the patch next to itself.
   Linux / Steam Deck: tools/python/bin/python3 mods/scout_requirements_80/build_patch.py
3. Press Set up in the launcher (the two code patches and growth-info's hook sites are applied
   when the game is built).
4. Turn any mod on or off on the launcher's Mods page (Switches tab) or in the game's
   DLC / Mods menu.

What is included
----------------
- levelup_min_stats       At least 5 stats rise on every level-up.        Needs Set up.
- exam_no_level_penalty   Class exams ignore the unit's level.            Needs Set up.
- gift-info               Favourite gifts and support gain for the character you talk to,
                          on an on-screen card. Needs the Eshmel Weave runtime (0.2.0 or
                          newer); on plain Crest it only shows in the F8 Mods panel.
- growth-info             Growth rates in the unit's class and in the class under the cursor,
                          on the class change and class exam screens, on an on-screen card
                          (same runtime note as gift-info), and stat colours by class in the
                          character window (green raises, red lowers). Needs Set up.
- scout_requirements_80   Recruitment requirements (support, fame, gold, items) cut by 80%.
                          Built from your own file with make_ips.cmd. No Set up needed.

gift-info and growth-info follow the game's language (English or Spanish text).

Source code: https://github.com/Jasdevii26/Crestcompia (mods/ and patches/). GPL-3.0, see
EshmelWeave-mods-LICENSE.txt. A DLL mod runs with the same rights as the game: get it only from the link above.


Mods de Eshmel Weave
====================
Mods para Fire Emblem: Fortune's Weave (actualizacion 131072) con Eshmel Weave o Crest.
No contienen archivos del juego: los parches de codigo son direcciones e instrucciones
propias, y el parche de reclutamiento se genera en tu PC a partir de tu propio archivo.

Instalacion
-----------
1. Extrae este zip en la carpeta donde esta EshmelWeave-launcher.exe, para que los mods queden en
   su carpeta mods\ (Play > Open mods folder; si elegiste otra carpeta de juego, usa esa).
   Si ya tenias estos mods en carpetas con otro nombre (por ejemplo "Exam No Level Penalty"),
   borra esas carpetas viejas para que ningun mod se cargue dos veces.
2. Reclutamiento -80%: abre mods\scout_requirements_80 y haz doble clic en make_ips.cmd una
   vez (o arrastra tu romfs\GameData\Reliance.bin encima). Busca el archivo que lee el
   juego (EshmelWeave.ini, [fs] romfs) y crea el parche ahi mismo.
   Linux / Steam Deck: tools/python/bin/python3 mods/scout_requirements_80/build_patch.py
3. Pulsa Set up en el launcher (los dos parches de codigo y los puntos de enganche de growth-info
   se aplican al construir el juego).
4. Activa o desactiva cada mod en la pagina Mods del launcher (pestana Switches) o en el
   menu DLC / Mods del juego.

Que incluye
-----------
- levelup_min_stats       Al menos 5 estadisticas suben en cada subida de nivel. Requiere Set up.
- exam_no_level_penalty   Los examenes de clase ignoran el nivel de la unidad. Requiere Set up.
- gift-info               Regalos favoritos y apoyo ganado del personaje con el que hablas, en
                          una tarjeta en pantalla. Requiere el runtime de Eshmel Weave (0.2.0
                          o posterior); en Crest normal solo se ve en el panel Mods (F8).
- growth-info             Ritmo de mejora de la unidad en su clase y en la clase del cursor,
                          en las pantallas de cambio de clase y examen, en una tarjeta en
                          pantalla (igual que gift-info para el runtime), y colores de
                          estadisticas por clase en la ventana del personaje (verde sube,
                          rojo baja). Requiere Set up.
- scout_requirements_80   Requisitos de reclutamiento (apoyo, fama, oro, objetos) -80%. Se
                          genera desde tu propio archivo con make_ips.cmd. Sin Set up.

gift-info y growth-info siguen el idioma del juego (texto en ingles o espanol).

Codigo fuente: https://github.com/Jasdevii26/Crestcompia (mods/ y patches/). GPL-3.0, ver
EshmelWeave-mods-LICENSE.txt. Un mod DLL corre con los mismos permisos que el juego: descargalo solo de ese enlace.
