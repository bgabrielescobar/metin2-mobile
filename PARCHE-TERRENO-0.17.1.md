# Mini parche 0.17.1 — terreno más nítido

Instalado y probado en Samsung SM-S731B, ARM64/API 36, 2340 × 1080. Antes se
estiraba el minimapa de 256 × 256 sobre una celda de 25.600 unidades. Ahora el
suelo utiliza 17 texturas originales de tierra, hierba, piedras y caminos,
seleccionadas por `tile.raw` y repetidas con las escalas del TextureSet PC.

Se mantiene la geometría, altura y navegación. Hay nueve niveles mipmap,
filtrado trilineal y anisotropía hasta 4× cuando el dispositivo lo permite.
El Samsung utilizó 4×. Se mezclan cuatro identificadores vecinos para suavizar
transiciones, manteniendo la fase de textura entre celdas. La ventana sigue
limitada a nueve celdas y 64 MiB GPU; la prueba observó 8.900.302 bytes de
texturas y 6.562.080 de geometría. El estado GLES de las tres unidades de
textura se restaura para conservar el dibujo de personajes y ventanas.

Los tres mapas iniciales usan los mismos 17 materiales originales, verificados
contra `Terrain.pck`. Se añaden **744.728 bytes de DDS**, sin modificar los
paquetes originales. El APK pasa de 319.589.686 a **320.329.566 bytes**. El ZIP
del mini parche contiene fuentes modificadas y esta dependencia pequeña sobre
la entrega del hito 17; el APK completo se conserva por separado.

La prueba real confirmó materiales, cámara/zoom, caminata, tiendas y reentrada
en Shinsoo, junto con el inventario/equipo de prueba. Las dos cuentas,
personajes, objetos, índices y cachés temporales y la marca QA quedaron
retirados. Se revisaron seis capturas. Pasaron 124 comprobaciones Python,
incluidas diez nuevas, y la auditoría de ambas arquitecturas/116 ELF y doce
PCK. Los 30 contratos del núcleo de la base anterior se conservan; este parche
no cambia ese núcleo. Se corrigió la inyección del toque del verificador para
la pantalla física 0 del Samsung.

Para construir, extraer primero los fuentes y seis dependencias del hito 17.
Superponer el ZIP del mini parche desde `metin2-local`, manteniendo sus rutas.
`PATCH-MANIFEST.json` identifica hashes anteriores y nuevos de los archivos.
Después, desde `metin2-local`:

```powershell
python -B proyecto-multiplataforma/herramientas/build.py android --apk
python -B proyecto-multiplataforma/herramientas/android_smoke.py --install --exercise
python -B proyecto-multiplataforma/herramientas/terrain_live_smoke.py
```

Las texturas son originales, no imágenes ampliadas por IA. Los bordes usan una
mezcla móvil aproximada: todavía no se reproduce el splat multipaso de PC.
Los identificadores sin material declarado mantienen el minimapa como respaldo
local —tres ceros en bordes de A1 y 870 posiciones con ID 19 en B1—. Solo
Shinsoo recibió prueba física; los tres catálogos pasan las verificaciones.
Edificios, vegetación, agua y sombras completas siguen pendientes. No se
cambian ni se reinician el servidor o el cliente PC instalado.
