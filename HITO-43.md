# Hito 43 — HUD original, Android 0.43.0

La 0.43.0, código 45, incorpora el nivel, vida, maná, resistencia y las cuatro esferas de experiencia del arte original. Está instalada y probada en el Samsung SM-S731B. Compilan el núcleo compartido, PC y Android ARM64/x86_64.

## Interfaz y datos

`compartido/PlayerHud.cmake` añade un módulo C++ independiente de plataforma. Recibe los puntos reales del servidor a través de `GameClient`: nivel, EXP/siguiente EXP, HP, SP y resistencia con sus máximos. Los paquetes completos y las actualizaciones del personaje propio alimentan ese estado. Los números no se deducen de los efectos ni de los paquetes visuales de daño.

El estado tiene una revisión que cambia únicamente si cambia alguno de esos puntos. Android recompone sus textos al cambiar esa revisión y anima las texturas originales. Al salir o cambiar de personaje se borran datos, textos y contadores. El tratamiento de EXP como entero sin signo de 32 bits y los cuartos enteros de las cuatro esferas siguen `uitaskbar.py` del cliente PC.

Se reutilizan `gauge.sub`, `exp_gauge.sub`, `exp_gauge_point.sub`, `TaskBar.tga` y las siete texturas animadas de cada barra HP/SP/ST del paquete original `ETC.pck`. No se generaron imágenes nuevas. Los 1.549 recursos del APK 0.42.0 permanecen idénticos; el único recurso añadido es `player-hud-es.json`, con cuatro etiquetas.

El panel sustituye al cuadro provisional de estado de la esquina superior izquierda. El botón de habilidades queda debajo. Tocar el HUD no manda al personaje a caminar. Los mensajes de movimiento continúan en un aviso con el marco original.

## Margen del Samsung

La primera captura mostró que el rectángulo de contenido de NativeActivity no excluía el reloj de Android. Ahora Java comunica por JNI los márgenes de las barras del sistema y del recorte de pantalla. Se combinan con el rectángulo de contenido antes de colocar el HUD; el mundo sigue ocupando toda la superficie. El teclado no se utiliza como margen de este panel.

La ruta API 30+ usa `WindowInsets`; API 26–29 dispone de los márgenes estables y, desde API 28, del recorte. Sólo se procesan los cambios efectivos. Los contratos cubren seis geometrías, incluidos formatos estrechos, anchos y con márgenes; la prueba física es en el Samsung ARM64.

## Pruebas realizadas

- 70 contratos CTest aprobados, incluido el módulo del HUD y su integración con mensajes cifrados de puntos.
- 411 pruebas Python: 410 aprobadas y una omitida por junctions de Windows.
- PC completo y Android ARM64/x86_64 compilados; 116 bibliotecas ELF auditadas.
- 22 contratos ejecutados en ARM64, incluidos HUD, cliente de juego y combate cifrado.
- Arranque, teclado, navegación, reanudación y recursos originales comprobados en el teléfono.
- Tres recreaciones de actividad en el mismo proceso, con Python preparado en cada una.
- Curación real: un personaje QA nuevo empieza con HP/SP 1, abre su baúl normal y consume una poción roja y una azul desde el inventario. El HUD refleja la recuperación hasta HP 760/SP 260. Se verifica el consumo y su persistencia con una conexión independiente.
- Combate con un personaje ordinario de nivel 1: EXP 0 → 60, HP 0 al morir, reaparición confirmada con HP 50 y conservación tras reentrada. Pasan también combo, drops naturales dibujados, recogida y retirada visual, recompensa recibida y rechazo de reaparición prematura.
- Catorce capturas revisadas en `verificacion/evidencia-hito-43/`. Se comprueba que el HUD quede dentro del área segura y no provoque movimiento al pulsarlo.

Ambos perfiles usan exclusivamente cuentas temporales con marcadores de propiedad. Las cuatro cuentas, personajes, índices y cachés quedaron retirados por el procedimiento existente; también la puerta temporal de pruebas. No se desplegó código del servidor ni del cliente PC instalado.

Se guardaron dos intentos fallidos previos, ambos con limpieza completa: el primero falló al seleccionar mediante un punto muy pequeño sobre un enemigo móvil; el segundo probaba además una poción de velocidad y su condición de aumento no se cumplió. El perfil final del HUD se centra en HP/SP y usa el botón normal de objetivo para su comprobación adicional del enemigo. El perfil de combate conserva sus pulsaciones y ciclo completo. Estos intentos no se presentan como pruebas aprobadas.

Durante la instalación se activó temporalmente la permanencia de pantalla encendida por USB y se restauró su valor original 0. La entrega verifica también ese valor final.

## Comandos

Desde esta carpeta, con compiladores y dependencias locales instalados:

```powershell
python -B herramientas/build.py core
python -B herramientas/build.py pc
python -B herramientas/build.py android --apk
python -B -m unittest discover -s herramientas -p 'test*_*.py'
python -B herramientas/verify_python_artifacts.py
python -B herramientas/verificar_recursos_mobs.py
```

Con el Samsung propio conectado y desbloqueado:

```powershell
python -B herramientas/android_smoke.py --serial R5CY93RPZVD --exercise
python -B herramientas/hud_native_smoke.py
python -B herramientas/hud_live_smoke.py --potions --serial R5CY93RPZVD
python -B herramientas/hud_live_smoke.py --serial R5CY93RPZVD
python -B herramientas/activity_recreate_smoke.py --serial R5CY93RPZVD
python -B herramientas/verificar_hito43.py --capturas-revisadas
python -B herramientas/entregar_hito43.py
```

Para instalar en un teléfono que aún no tenga esta APK, agregar `--install` al comando `android_smoke.py`. La comprobación de recursos espera su carga real, con límite de veinte segundos y fallo inmediato si existe un error de carga.

Los perfiles guardan `build/hito43-hud-potions.json` y `build/hito43-hud-combat.json`. Si se interrumpe uno, repetir el mismo comando con `--recover <ruta-del-informe>` retira sólo sus recursos propios. Después hay que repetir el perfil completo: la recuperación no demuestra el funcionamiento del HUD.

## Entrega y siguiente paso

`entregas/hito-43/` contiene el APK probado, las fuentes actuales, recibo y hashes. Reutiliza las cinco dependencias de la entrega 42: cuatro paquetes históricos y contenido original del hito 40. La lectura del ZIP de fuentes se contrasta con los hashes de la verificación.

No es la versión 1.0. Queda por trasladar la ventana de personaje y la mejora de atributos, además de otras clases, mapas y sistemas del juego. El nivel 1000 y EXP sin signo están cubiertos por contratos de CPU; esta prueba física no demuestra una subida de nivel. La resistencia usa puntos reales, pero no se realizó una prueba física dedicada de su agotamiento. x86_64 compila y se audita; la prueba en dispositivo es ARM64.
