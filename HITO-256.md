# Hito 256 · Atlas completo del servidor local y pruebas de portales

[Android 1.0.215 de prueba, código 317](build/qa256/1.0.215.apk) · 605.5 MiB · ARM64 y x86_64. SHA-256 `b6c4aee6ec5eda789d734f5ec4c3fe1b8bd3aab5377b292029f6e74321ea64d4`. [Firmas](build/qa256/apk-verify.log) y [verificación de archivos](build/qa256/package.txt).

**Avance funcional estimado del port al 64 %**. [Atlas y portales](AVANCE-PORT.md) pasa de 2 a 3 por los cruces en Android con el servidor local. Falta validar con un teléfono físico. El recuento de regiones mide la cobertura del índice de esta instalación y no acredita todas las variantes de PC ni todas las misiones.

## Conversión y límites

El [conversor](herramientas/region_assets.py) se ejecuta al generar el APK. Conserva las seis ciudades anteriores, incorpora 60 regiones con 703 celdas y genera el atlas, materiales, agua, sombras, ambiente, modelos, árboles y colisiones. Para las nuevas escenas se registraron 11 396 instancias de objetos y 7394 árboles. Las capas grandes compatibles usan niveles mip originales para reducir el uso de memoria.

El [lector nativo](compartido/tests/region_probe.cpp) abrió las 811 celdas declaradas en las 66 regiones, sin errores de lectura ni escenas de objetos por encima de la estimación de 48 MiB. La medida se limita a los recursos que revisa la prueba y no equivale al consumo total de la GPU. [Resultados](build/regions/verification.json) y [registro de carga](build/regions/decode.log).

- **72 y 73**. Se cotejaron los atributos de las dos plantas de Skipia con el servidor. La actualización de PC `season3_eu` corrigió el acceso al portal 10078 de la primera planta. En la segunda se empleó la variante de PC que coincide en 35 celdas y se corrigieron 374 indicadores de bloqueo en la celda 000000. Se conservaron los demás atributos.
- **101**. Reconstrucción provisional. Faltaba la distribución del mapa de PC. Se usó su modelo, la máscara de paso del servidor y una base plana con posición estimada, minimapa derivado y sin agua. Falta contrastar geometría y colocación.
- **216**. El servidor reserva 8 × 8 celdas. PC aporta 7 × 7. Se usan esas 49 y se derivan los minimapas ausentes de la máscara de paso. Queda por confirmar el uso de la franja exterior.
- **Fidelidad visual**. Quedan nueve referencias de modelos sin convertir, entre ellas `skipia_collision.gr2`. Hay materiales pendientes o sustituidos en 105 y 352 y ajustes ambientales alternativos en 68, 103 y 301 a 304. [Detalle de recursos, mapas y excepciones](build/regions/report.json).

## Pruebas de portales

Se localizaron 60 rutas fijas. Las 60 salidas y las 57 llegadas indexadas tienen terreno transitable. Las pruebas en vivo colocan un personaje temporal en la zona de activación y comprueban el traslado. El recorrido a pie desde otra parte del mapa, los accesos mediante misiones, las instancias privadas y las restricciones por nivel requieren otras pruebas.

**Cliente nativo y servidor local**. Pasaron 57 de 57 cruces. Se comprobaron la transferencia, el puerto y las coordenadas. En las rutas con puerto de destino explícito también se verificó la posición al reconectar. [Resultados por ruta](build/qa256/portals.json).

**Emulador Android 14 x86_64**. Pasaron 5 de 5 pruebas del APK indicado. Cada prueba verificó el destino, la carga del terreno y los contadores de dibujo del personaje. Las capturas muestran dos aspectos por revisar. En el portal 10080 el personaje apenas se distingue sobre el piso de Skipia y en el 10016 quedan zonas negras junto a la escalera de la mazmorra de arañas. Ambos cuentan como transferencias correctas y quedan pendientes de validación visual.

| Portal | Origen → destino | Coordenadas | Captura |
| --- | --- | --- | --- |
| 10020 | 3 → 4 | 135600, 4300 | [metin2_map_guild_01](build/qa256/phone/warp-10020.png) |
| 10016 | 63 → 104 | 60000, 496000 | [metin2_map_spiderdungeon](build/qa256/phone/warp-10016.png) |
| 10028 | 67 → 68 | 1119900, 70800 | [metin2_map_trent02](build/qa256/phone/warp-10028.png) |
| 10080 | 72 → 73 | 241300, 1275500 | [metin2_map_skipia_dungeon_02](build/qa256/phone/route-72-10080.png) |
| 10078 | 72 → 64 | 284200, 810600 | [map_n_threeway](build/qa256/phone/route-72-10078.png) |

Los portales **10061, 10065 y 10066** apuntan a `season2/metin2_map_n_flame_02`, `season2/metin2_map_trent_a` y `season2/metin2_map_trent02_a`. Figuran en el atlas de PC y carecen de mapa registrado en este servidor. Quedan fuera de las pruebas en vivo. Se mantuvieron las coordenadas originales y la configuración de producción.

## Reproducción

Con las dependencias locales del proyecto, el SDK de Android, CMake, Ninja y Visual Studio disponibles, ejecutar desde la raíz del proyecto. Para las pruebas en vivo se necesita el servidor local iniciado. Usar una carpeta nueva para cada tanda y el identificador del emulador con el APK instalado.

```powershell
python herramientas/build.py android --jobs 3 --abi x86_64 --abi arm64-v8a --apk
cmake --build build/windows --config Release --target m2_game_probe m2_region_probe --parallel 3
python herramientas/check_regions.py
python herramientas/portal_matrix.py --output build/revision
python herramientas/portal_matrix.py --output build/revision/phone --serial emulator-5584 --route warp-10020 --route route-72-10078 --route route-72-10080 --route warp-10016 --route warp-10028
python herramientas/audit_portals.py build/revision
```

[456 pruebas de regresión](build/qa256/regression.log) y [cuatro pruebas nativas de terreno](build/qa256/ctest.log). Se confirmó la limpieza de las cuentas de prueba y del acceso de pruebas en Android. Un primer intento de creación de personaje no se confirmó al iniciar el servidor. La repetición pasó. La matriz detiene la ejecución si falla la retirada de las cuentas temporales.

## Inventario

| ID | Mapa del servidor | Celdas leídas | Procedencia |
| ---: | --- | ---: | --- |
| 1 | `metin2_map_a1` | 20 | Ciudad previa |
| 3 | `metin2_map_a3` | 16 | Ciudad previa |
| 4 | `metin2_map_guild_01` | 4 | PC |
| 5 | `metin2_map_monkey_dungeon_11` | 9 | PC |
| 6 | `metin2_guild_village_01` | 4 | PC |
| 21 | `metin2_map_b1` | 20 | Ciudad previa |
| 23 | `metin2_map_b3` | 16 | Ciudad previa |
| 24 | `metin2_map_guild_02` | 4 | PC |
| 25 | `metin2_map_monkey_dungeon_12` | 9 | PC |
| 26 | `metin2_guild_village_02` | 4 | PC |
| 41 | `metin2_map_c1` | 20 | Ciudad previa |
| 43 | `metin2_map_c3` | 16 | Ciudad previa |
| 44 | `metin2_map_guild_03` | 4 | PC |
| 45 | `metin2_map_monkey_dungeon_13` | 9 | PC |
| 46 | `metin2_guild_village_03` | 4 | PC |
| 61 | `map_n_snowm_01` | 36 | PC |
| 62 | `metin2_map_n_flame_01` | 36 | PC |
| 63 | `metin2_map_n_desert_01` | 36 | PC |
| 64 | `map_n_threeway` | 36 | PC |
| 65 | `metin2_map_milgyo` | 16 | PC |
| 66 | `metin2_map_deviltower1` | 9 | PC |
| 67 | `metin2_map_trent` | 4 | PC |
| 68 | `metin2_map_trent02` | 9 | PC |
| 69 | `metin2_map_WL_01` | 16 | PC |
| 70 | `metin2_map_nusluck01` | 4 | PC |
| 71 | `metin2_map_spiderdungeon_02` | 16 | PC |
| 72 | `metin2_map_skipia_dungeon_01` | 36 | PC con actualización |
| 73 | `metin2_map_skipia_dungeon_02` | 36 | PC con ajuste de paso |
| 81 | `metin2_map_wedding_01` | 1 | PC |
| 100 | `metin2_map_fielddungeon` | 4 | PC |
| 101 | `metin2_map_resources_zon` | 1 | Reconstrucción provisional |
| 103 | `metin2_map_t1` | 9 | PC |
| 104 | `metin2_map_spiderdungeon` | 9 | PC |
| 105 | `metin2_map_t2` | 1 | PC |
| 107 | `metin2_map_monkey_dungeon` | 9 | PC |
| 108 | `metin2_map_monkey_dungeon2` | 9 | PC |
| 109 | `metin2_map_monkey_dungeon3` | 9 | PC |
| 110 | `metin2_map_t3` | 1 | PC |
| 111 | `metin2_map_t4` | 1 | PC |
| 112 | `metin2_map_duel` | 1 | PC |
| 113 | `metin2_map_oxevent` | 4 | PC |
| 114 | `metin2_map_sungzi` | 4 | PC |
| 118 | `metin2_map_sungzi_flame_hill_01` | 8 | PC |
| 119 | `metin2_map_sungzi_flame_hill_02` | 8 | PC |
| 120 | `metin2_map_sungzi_flame_hill_03` | 8 | PC |
| 121 | `metin2_map_sungzi_snow` | 9 | PC |
| 122 | `metin2_map_sungzi_snow_pass01` | 8 | PC |
| 123 | `metin2_map_sungzi_snow_pass02` | 8 | PC |
| 124 | `metin2_map_sungzi_snow_pass03` | 8 | PC |
| 125 | `metin2_map_sungzi_desert_01` | 16 | PC |
| 126 | `metin2_map_sungzi_desert_hill_01` | 8 | PC |
| 127 | `metin2_map_sungzi_desert_hill_02` | 8 | PC |
| 128 | `metin2_map_sungzi_desert_hill_03` | 8 | PC |
| 181 | `metin2_map_empirewar01` | 4 | PC |
| 182 | `metin2_map_empirewar02` | 4 | PC |
| 183 | `metin2_map_empirewar03` | 4 | PC |
| 200 | `gm_guild_build` | 1 | PC |
| 208 | `metin2_map_skipia_dungeon_boss` | 4 | PC |
| 216 | `metin2_map_devilcatacomb` | 49 | PC 7 × 7 |
| 217 | `metin2_map_spiderdungeon_03` | 9 | PC |
| 301 | `Metin2_map_CapeDragonHead` | 36 | PC |
| 302 | `metin2_map_dawnmistwood` | 28 | PC |
| 303 | `metin2_map_BayBlackSand` | 18 | PC |
| 304 | `metin2_map_Mt_Thunder` | 24 | PC |
| 351 | `metin2_map_n_flame_dungeon_01` | 9 | PC |
| 352 | `metin2_map_n_snow_dungeon_01` | 12 | PC |
