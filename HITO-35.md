# Hito 35 — Iluminación original compartida, Android 0.35.0

La 0.35.0 está implementada en fuentes, compilada para PC y Android e instalada en el Samsung SM-S731B. La prueba física LAN pasó en ciudad, combate y orilla; se revisaron las tres capturas correspondientes. Los edificios, el protagonista, su arma, las armaduras y los NPC/enemigos compatibles utilizan ahora los parámetros direccionales originales del entorno.

## Lectura y cálculo originales

El generador `herramientas/terrain_shadow_assets.py` conserva los dos roles de luz definidos por los recursos originales: `DirectionalLight/Background` para edificios y objetos, y `DirectionalLight/Character` para protagonista, arma, armaduras, NPC y enemigos. El catálogo contiene 67 archivos: 60 DDS de sombras de terreno, seis luces de 84 bytes y un manifiesto. Los datos originales no se modifican.

El decodificador y `TerrainShadowLighting` permanecen en C++ compartido. Android reproduce el mismo cálculo en `plataformas/android/EnvironmentLightShader.h`; con la luz habilitada, cada canal se calcula como:

~~~text
clamp(emissive + materialAmbient × lightAmbient
      + materialDiffuse × lightDiffuse × max(dot(normal, -normalize(direction)), 0), 0, 1)
~~~

El material MSENV es común a ambos roles. En `a1.msenv`, la dirección compartida es `(0,350156; 0,562609; -0,748907)`, diffuse `(1; 0,972549; 0,972549)`, material ambient `(0,882353; 0,854902; 0,784314)` y emissive `(0,321569; 0,321569; 0,411765)`. Background usa ambient `(0; 0; 0)` y Character `(0,15; 0,15; 0,15)`. Material diffuse es blanco en ambos.

La iluminación se integra en los pases existentes de objetos, cuerpo, arma y actores; se mantiene el orden del tinte por sombra, la luz direccional y la niebla. Los árboles no reciben otra multiplicación porque sus recursos ya contienen iluminación estática. PC conserva su renderer nativo y comparte los recursos y el cálculo C++; no fue sustituido por el renderer GLES de Android.

## Corrección encontrada durante la validación

La primera entrada física detectó una guarda invertida en `ObjectView.cpp`: se rechazaba la inicialización cuando sí existía un contexto EGL. Se corrigió la comparación para rechazar únicamente `EGL_NO_CONTEXT`. También se separó el diagnóstico de creación del shader del de validez de la luz, para que un error de contexto no quedara enmascarado como `Luz Background original inválida`.

Después de esas correcciones se recompiló el APK, se instalaron sus bytes finales y se repitieron los contratos y la prueba LAN completa.

## Verificación automática observada

- 66 contratos CTest aprobados, incluidos los contratos de los dos roles y del cálculo compartido.
- 334 pruebas Python aprobadas mediante descubrimiento completo; `tests_original_lighting.py` contiene ocho casos, incluidas las regresiones de la guarda EGL y del diagnóstico.
- Cliente PC completo, PackMaker y adaptador de paquetes compilados; adaptador verificado.
- Android ARM64 y x86_64 compilados; APK firmado y su firma verificada.
- 116 bibliotecas ELF del APK auditadas: 58 ARM64 y 58 x86_64, con dependencias, alineación de segmentos a 16 KiB y bytes del APK comprobados.
- 18 contratos nativos ejecutados en el Samsung, con limpieza correcta de luces, sombras y demás estados temporales.

APK instalado y validado: `entregas/Metin2-Base-Android.apk`, 343.909.684 bytes, versión 0.35.0 (`versionCode` 37), SHA-256 `371a576d79769804c889f6ae9ab0a51ea4d4b2f77c81dce6435d5682a354d6f4`. Los resultados de compilación se conservan en `build/resultado-pc.json`, `build/resultado-android.json` y `verificacion/hito-35-compilacion.json`; la auditoría ELF está en `verificacion/hito-35-elf.json`.

### Validación física en Samsung SM-S731B

`lighting_live_smoke.py --serial R5CY93RPZVD` terminó con `PASS mundo LAN` en ciudad, combate y orilla. El informe `verificacion/hito-35.json` registra `success: true`, `error_code: null`, `server_restarted: false` y el mismo hash del APK. En las tres escenas, ambos roles fueron válidos y los contadores de iluminación igualaron los draw calls reales de sus grupos:

| Escena | Objetos iluminados / dibujados | Cuerpo | Arma | Actores |
|---|---:|---:|---:|---:|
| Ciudad | 697.290 / 697.290 | 5.987 / 5.987 | 6.202 / 6.202 | 22.932 / 22.932 |
| Combate | 9.111 / 9.111 | 3.885 / 3.885 | 4.084 / 4.084 | 291.328 / 291.328 |
| Orilla | 38.136 / 38.136 | 2.677 / 2.677 | 0 / 0 | 31.889 / 31.889 |

La variante usada en la orilla no llevaba arma, por eso sus dos contadores son cero. Los parámetros observados de Background y Character coincidieron con `a1.msenv`. Se conservaron el tinte RGB565 bajo sombra, las sombras dinámicas y la niebla de los hitos anteriores.

`android_smoke.py --serial R5CY93RPZVD --exercise` pasó el arranque, CPython, diseños originales en español, igualdad de recursos PC/Android, botones, Atrás y reanudación. `activity_recreate_smoke.py --serial R5CY93RPZVD` completó tres recreaciones en el mismo proceso; CPython quedó listo con diez contratos en cada muestra. Estas recreaciones se comprobaron en las pantallas de arranque/acceso, no dentro del mundo. Los informes están en `verificacion/hito-35-device.json` y `verificacion/hito-35-activity.json`.

### Revisión visual

Se revisaron `verificacion/hito-35-iluminacion-ciudad.png`, `hito-35-iluminacion-combate.png` y `hito-35-iluminacion-orilla.png`. Las imágenes muestran materiales y luz direccional coherentes, y conservan tinte, niebla y sombras dinámicas. En la captura de combate un árbol tapa parcialmente al protagonista, por lo que esa imagen no constituye una revisión específica de su armadura; la cobertura automática de cuerpo, arma y actores sí quedó registrada por los contadores.

Las tres cuentas y personajes QA fueron retirados por protocolo. Las tres limpiezas finalizaron correctamente y `temporary_accounts_characters_indexes_removed` es `true`; la puerta temporal quedó retirada. No se desplegó ni reinició el servidor y no se cambió su balance.

## Comandos

Desde esta carpeta, con Python, JDK y las herramientas nativas ya instalados:

~~~powershell
python -B herramientas/terrain_shadow_assets.py
python -B herramientas/build.py core
python -B herramientas/build.py pc
python -B herramientas/build.py android --apk
python -B herramientas/verify_python_artifacts.py
python -B -m unittest discover -s herramientas -p "tests_*.py"
~~~

Si el JDK instalado no está en `PATH`, hay que añadir su carpeta `bin` antes de empaquetar. No se descargan dependencias automáticamente. Después de regenerar recursos hay que recompilar el APK y repetir las comprobaciones.

Para repetir la validación física con un teléfono propio conectado, autorizado y desbloqueado:

~~~powershell
python -B herramientas/dynamic_shadow_native_smoke.py
python -B herramientas/lighting_live_smoke.py --serial R5CY93RPZVD
python -B herramientas/android_smoke.py --serial R5CY93RPZVD --exercise
python -B herramientas/activity_recreate_smoke.py --serial R5CY93RPZVD
~~~

La prueba LAN crea y retira sus recursos QA según el flujo documentado. Si una ejecución falla después de crearlos, hay que usar su informe con `--recover` antes de reintentar.

## Alcance y pendientes

Se completa la iluminación direccional y de material original para los grupos incluidos, sin duplicar la iluminación ya presente en los árboles. Specular, luces puntuales y ciclo día/noche quedan fuera de este hito. Siguen pendientes otras clases y familias de enemigos, monturas, más mapas, LOD y balanceo de árboles, oclusión y colisiones entre actores. El port completo continúa en desarrollo.
