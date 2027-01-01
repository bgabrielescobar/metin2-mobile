# Hito 40 — Retoma de Kimi y catálogos portables, Android 0.40.0

Se retoma la base 0.39.0 de Kimi y se conservan las mejoras de los hitos 34–39: sombras sobre objetos, iluminación, LOD y viento de árboles, oclusión, continuidad de enemigos y modelos de objetos del suelo. La APK original 0.39.0 queda conservada en `entregas/hito-39/Metin2-Android-0.39.0.apk`.

## Cambio de los catálogos

El catálogo anterior de armas registraba una versión antigua de `playersettingmodule.py`. El archivo actual contiene las habilidades Sura 82/83. Sus registros de huesos de manos siguen siendo los mismos.

El exportador obtiene ahora esos registros del script del cliente mediante análisis estático de Python. No ejecuta el script. Rechaza registros duplicados, condicionales, incompletos o con nombres calculados. Se reexportaron las ocho razas y las 24 trayectorias de manos con el SDK original.

- Los 168 archivos de armas, trayectorias y texturas coinciden byte por byte con los anteriores.
- Se conservan 131 modelos y 1.307 referencias de armas.
- Los 41 archivos del catálogo de drops también coinciden byte por byte; se conservan sus 154 modelos y 2.128 referencias.
- Los dos manifiestos registran los archivos fuente actuales y los exportadores usados realmente.
- Las armas convertidas se incluyen en `dependencias/armas-android`. El exportador de drops puede trabajar con esta dependencia, sin necesitar una caché anterior en `build/`.

Los informes de comparación están en `build/retoma40/comparacion-armas.json` y `comparacion-drops.json`. `verificar_retoma_assets.py` contrasta todos los recursos empaquetados con la APK conservada de Kimi; solo permite cambiar los dos manifiestos regenerados.

## Construcción y prueba

Desde esta carpeta:

```powershell
python -B herramientas/build.py core
python -B -m unittest discover -s herramientas -p 'test*_*.py'
python -B herramientas/build.py pc
python -B herramientas/build.py android --apk
python -B herramientas/verify_python_artifacts.py
python -B herramientas/verificar_retoma_assets.py
```

En el Samsung conectado por USB, con el servidor LAN activo:

```powershell
python -B herramientas/android_smoke.py --serial R5CY93RPZVD --install --exercise
python -B herramientas/world_actions_live_smoke.py --serial R5CY93RPZVD
python -B herramientas/dynamic_shadow_native_smoke.py
python -B herramientas/activity_recreate_smoke.py --serial R5CY93RPZVD
```

La prueba LAN usa dos cuentas desechables y comprueba combate, drops naturales realmente dibujados, recogida, muerte, reanudación y persistencia. Su informe confirma la eliminación de cuentas, personajes, índices, cachés y puerta QA. Si falla la limpieza, se debe recuperar esa ejecución antes de repetirla.

Tras revisar las capturas de esta ejecución:

```powershell
python -B herramientas/verificar_hito40.py --capturas-revisadas
python -B herramientas/entregar_hito40.py
```

El resultado verificable es `verificacion/hito-40.json`. La entrega incluye la APK congelada, fuentes actuales, contenido actual y un recibo con los SHA-256 y las cuatro dependencias históricas necesarias. Se extraen primero esas dependencias y después el contenido y las fuentes actuales. Las armas antiguas del hito 15 ya están sustituidas por la dependencia actual incluida en las fuentes.

## Alcance

El cliente PC se compila sin desplegarlo. Se conservan los cambios de PC, las habilidades Sura y los datos existentes del servidor. Se corrigió el registro local de PID desactualizado comprobando las rutas y puertos de los seis procesos activos; no hizo falta reiniciar los canales.

La paridad completa de Android con PC sigue en desarrollo. Faltan más familias de NPC y enemigos, clases y animaciones con prueba física, monturas y contenido del mundo. La transición concreta de acercamiento enemigo `FUNC_ATTACK`/`FUNC_COMBO` del hito 39 conserva sus contratos CPU; una prueba ordinaria de combate no acredita por sí sola esa ruta exacta. La prueba física corresponde a ARM64 en un Samsung; x86_64 se compila y audita.

## Resultado observado

Pasaron 68 contratos CTest, 399 pruebas Python, 18 contratos nativos y tres recreaciones de actividad. Se auditaron 116 bibliotecas ELF. PC completo y Android ARM64/x86_64 compilaron correctamente. La APK 0.40.0, versionCode 42, pesa 345.224.994 bytes y tiene SHA-256 77a0e726db8f24192fd912a5c9e0cc9959099320407077f3ca2cc015f613df3f.

La prueba LAN confirmó un drop natural dibujado y recogido: visibles 2 a 1 e inventario 43 a 44 al recoger. Confirmó muerte, rechazo de reanudación prematura, resurrección con 50 HP, curación, reequipado y persistencia al reingresar. Las dos cuentas QA, personajes, índices, cachés y puerta temporal quedaron retirados. Se revisaron seis capturas y se conservaron en verificacion/evidencia-hito-40/.

Los 1.505 recursos del APK anteriores se conservaron exactamente; solo cambiaron los dos manifiestos regenerados. El cliente PC se compiló sin desplegarlo.

