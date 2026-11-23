# Hito 11 — selección de NPC y enemigos

Versión **0.11.0 instalada y verificada el 31 de octubre de 2026**, en SM-S731B, ARM64/API 36. Se comprobó tocar un comerciante y un enemigo, mostrar sus nombres con recursos originales, recibir la vida real del enemigo, quitar ambos objetivos con la X y regresar con la sesión limpia. Las dos capturas fueron revisadas. ARM64 y x86_64 están compilados y auditados; la observación física corresponde a ese teléfono ARM64.

## Selección e interfaz

El toque se comprueba primero contra los controles de la interfaz. En el mundo se proyectan los límites de los modelos originales dibujados en ese frame, con un margen pequeño para facilitar el toque. Si varias cajas coinciden, se prioriza la más cercana a la cámara y después la proximidad al centro del toque. Una caja que cruza el plano cercano o queda fuera de la pantalla se descarta para evitar zonas de selección gigantes.

Solo participan los NPC y enemigos vivos del catálogo residente. El área de un actor consume el toque incluso si una solicitud duplicada o demasiado rápida es rechazada; así ese toque no se convierte en una orden de caminar al suelo. Al aceptar una selección se detiene la ruta del protagonista. Tocar el terreno quita el objetivo y puede iniciar una ruta; la X del panel quita únicamente la selección.

El panel usa ThinBoard, el botón de cerrar y el indicador rojo de vida de los paquetes originales. Se integra en el espacio lógico y el escalado existentes. Su posición respeta el margen superior seguro comunicado por Android, con un mínimo de 72 unidades lógicas y separación del área reservada al sistema. El nombre procede de la información de actor recibida; si no existe, utiliza el catálogo español de nombres y niveles. **Los comerciantes no muestran barra de vida**, igual que el cliente PC original. La barra del enemigo aparece únicamente cuando llega una respuesta válida del servidor; no se dibuja una vida calculada o fijada al 100%.

La selección usa una caja proyectada, no los triángulos exactos del modelo. Tampoco resuelve oclusión por terreno, edificios u otros objetos. No incorpora conversaciones, tiendas, ataques ni acercamiento automático para interactuar.

## Protocolo y estado

| Mensaje original | Cabecera | Tamaño | Contenido usado |
|---|---|---|---|
| CG_TARGET | `0x0A01` | 8 bytes | Cabecera, longitud y VID; cero quita el objetivo |
| GC_TARGET | `0x0A10` | 9 bytes | Cabecera, longitud, VID y porcentaje HP |

`GameClient::SendTarget()` solo acepta actores anunciados de tipo enemigo/NPC que sigan vivos. Rechaza duplicados y limita los cambios a una solicitud cada 100 ms; quitar el objetivo no espera ese intervalo. El HUD actualiza su contenido mediante revisiones de selección y metadatos de actor.

El estado distingue `requestedVid` de `vid`: encolar una selección no acredita que el servidor la haya aceptado. La respuesta debe coincidir con la identidad solicitada. Las respuestas para otros actores se cuentan e ignoran. Un porcentaje de cero es una respuesta válida, diferente de no conocer la vida. El protocolo no proporciona HP absolutos ni el nombre del objetivo.

DEL, muerte, reemplazo de la identidad mediante ADD y GC_TARGET cero quitan la selección. Cancelar, reiniciar o salir de la sesión elimina también los contadores y solicitudes pendientes. Los diagnósticos distinguen solicitudes encoladas y realmente escritas en el socket, incluida la deselección. La visibilidad y la distancia se comprueban en el controlador del mundo; `SendTarget()` no inventa una aceptación del servidor.

## Nombres originales en español

`datos/target-labels-es.json` contiene **23 etiquetas** derivadas de `server/share/conf/mob_names_es.txt` y `mob_proto.txt`. Conserva sus hashes y el hash del manifiesto de actores. El validador rechaza aliases ajenos, duplicados, nombres vacíos o excesivos, niveles fuera de rango y procedencia incompatible. Normalmente se empaqueta esta copia pequeña y versionada; no hace falta regenerar el proto para cada APK.

Este catálogo solo aporta texto, nivel y rango de presentación. No contiene vida, daño ni atributos que sustituyan al servidor. Los NPC personalizados pueden aportar su nombre mediante la información adicional recibida, que tiene prioridad sobre la etiqueta.

Para actualizar las etiquetas después de cambiar las tablas originales:

```powershell
python -B proyecto-multiplataforma/herramientas/target_labels.py
```

El catálogo de modelos se conserva: cinco cuerpos, nueve clips y 26 aliases del hito 10. Las dependencias de actores, modelos de jugadores y CPython se reutilizan sin reconversión.

## Código

| Ruta relativa al proyecto | Función |
|---|---|
| `compartido/include/m2/world/ActorPicking.h` y `compartido/src/ActorPicking.cpp` | Proyección de límites y selección por toque |
| `compartido/include/m2/net/GameClient.h` y `compartido/src/GameClient.cpp` | Solicitud, confirmación, HP real y ciclo de vida del objetivo |
| `compartido/tests/game_client_test.cpp` | Peer cifrado de referencia y casos de selección/red |
| `plataformas/android/GameResources.cpp` | Toques, panel original, nombres, barra de vida y diagnósticos |
| `herramientas/target_labels.py` y `datos/target-labels-es.json` | Etiquetas en español y empaquetado validado |
| `herramientas/world_live_smoke.py` | Selección, captura, X, Volver y limpieza con personajes propios |
| `herramientas/export_android_assets.py` | Exportación de los recursos del APK físicamente verificado |

## Comprobaciones aprobadas

El contrato aislado completo de red pasó **1/1 en 9,74 segundos**, incluidos los casos anteriores y cuatro escenarios nuevos de objetivos. Comprueba el marco cifrado real, un NPC confirmado sin HP visible, un enemigo con 37% y con 0% recibidos, respuestas tardías o desconocidas, duplicados, cadencia, deselección y contadores de escritura. También verifica retirada, muerte, reutilización/reemplazo de VID, cancelación, reinicio, longitud inválida, HP superior a 100 y truncado.

La compilación final ARM64/x86_64 y las comprobaciones offline pasaron:

- **21 contratos CTest** del núcleo compartido, incluida selección sobre los límites originales de los modelos.
- **61 guardas QA**, seis pruebas de etiquetas y seis pruebas del helper de modelos de actores.
- **Dos contratos del renderer** con GL simulado, incluida la regresión de proyección/viewport.
- **116 bibliotecas ELF** del APK, 58 por arquitectura.
- **Doce PCK**, 33 clips originales —24 de jugadores y nueve de actores—, 41 recursos fuente y siete texturas de actores.

El APK final se instaló y pasó `android_smoke.py --install --exercise`: arranque, Python/diseños originales, botones, teclado, Atrás y reanudación. Después pasó `--verify-target` en las dos escenas del mundo. Cada una confirmó un toque seleccionado, una solicitud CG_TARGET escrita y una respuesta GC_TARGET coincidente, seguidas de una deselección CG_TARGET cero y Volver. El protagonista no envió MOVE, STOP ni ataques.

El exportador reconoce `original-target-selection` y exige la evidencia de las dos escenas del mismo APK: selección por toque, respuesta del servidor, nombre visible, HP real solo para enemigo, X que envía CG_TARGET cero, Volver que limpia la sesión y borrado de ambas cuentas temporales. Conserva doce PCK y once muestras originales, 23 recursos. Sus contratos offline aceptaron dos evidencias válidas, rechazaron 57 inválidas y recorrieron la exportación completa con APK, archivos y lector simulados.

## Resultado físico

| Escena observada | Actores visibles | Objetivo seleccionado | Vida mostrada |
|---|---|---|---|
| Comerciantes de Shinsoo | 3 NPC | Tienda General | Oculta, comportamiento original de NPC |
| Zona de perros de Shinsoo | 25 enemigos | Lv. 1 Perro Callejero Hambr. | Barra roja al 100%, recibida del servidor |

Ambas escenas comprobaron nombre visible y respuesta del servidor. Cada una registró un pick válido, una solicitud de selección, una confirmación coincidente y una solicitud de quitar el objetivo. Las capturas conservan el estado seleccionado; la comprobación posterior de la X y de Volver se registra por separado para no sustituir esa evidencia visual.

Volver vació los actores y todos los indicadores/contadores del objetivo. Los personajes se eliminaron mediante el protocolo normal, retirando sus cachés antes de borrar las cuentas e índices temporales. Las dos comprobaciones de limpieza y la retirada de la marca QA pasaron; el informe final terminó con `success:true`.

Solo se observaron `goods/idle`, `arms/idle` y `stray_dog/idle`. Durante 20,266 segundos de observación de enemigos no se acreditaron dibujos walk/run de enemigos tipo 0, por lo que `physical_movement_verified` sigue false. La selección y la consulta de HP sí quedaron verificadas; no se envió daño para forzar una variación de la barra.

Evidencia: `verificacion/hito-11.json`; capturas revisadas: `verificacion/hito-11-npc.png` y `verificacion/hito-11-enemigos.png`. El SHA256 del APK probado es `bd84ed1a931a194ca592223eebfd6227657fb6015ee13cc79d2082eee6770be3`. La prueba física cubre estas dos ubicaciones de Shinsoo, un personaje base y un teléfono; no acredita otros modelos, clases, ciudades o dispositivos.

## Reconstruir y comprobar

Desde `metin2-local`, con las dependencias y compiladores ya preparados:

```powershell
python -B proyecto-multiplataforma/herramientas/build.py core
python -B proyecto-multiplataforma/herramientas/build.py android --apk --server-host 192.168.0.7 --auth-port 11000 --game-port 11011
python -B proyecto-multiplataforma/herramientas/verify_python_artifacts.py
python -B proyecto-multiplataforma/herramientas/android_smoke.py --install --exercise
python -B proyecto-multiplataforma/herramientas/world_live_smoke.py --android-only --verify-target --timeout 60
```

Usa la IPv4 LAN real del servidor. El modo `--verify-target` incluye las comprobaciones de personaje y actores, requiere `--android-only` y no se combina con las pruebas de movimiento o cruce de celdas. Las dos ubicaciones iniciales QA y sus guardas son las del hito 10: cada personaje es fresco, ordinario, propio y nunca seleccionado antes de preparar su posición. No se añaden NPC o enemigos, no se alteran regens ni se envían ataques o movimiento del protagonista para forzar el resultado.

`herramientas/Verificar Android 11.cmd` agrupa la instalación/prueba de la interfaz y la prueba de objetivos. El CMD conserva el informe si hay un fallo; no acredita por sí mismo que la prueba haya terminado ni solicita privilegios de administrador.

La prueba toca el área real de un actor visible, espera su confirmación, guarda la captura y pulsa la X original. Comprueba el envío de la deselección, vuelve a selección de personajes y exige que se borren los datos del objetivo. Después elimina personajes y cachés mediante el protocolo normal y retira cuentas, índices y marca QA. Los informes publican hechos acotados y contadores, no VID, nombres de personajes ni credenciales.

Si una prueba se interrumpe con limpieza pendiente, conserva su informe y recupera únicamente sus cuentas temporales:

```powershell
python -B proyecto-multiplataforma/herramientas/world_live_smoke.py --recover proyecto-multiplataforma/build/resultado-world-live-android.json
```

La entrega del hito 11 utiliza **cinco ZIP**: fuentes actualizados, recursos Android actualizados, actores del hito 10, jugadores del hito 08 y CPython del hito 03. Las etiquetas están en los fuentes y se incluyen en el APK. Extrae los cinco paquetes conservando sus rutas. Los nombres, tamaños y hashes exactos se identifican en `entregas/hito-11/LEEME.md`, `entrega.json` y `ENTREGA.sha256`; las dependencias reutilizadas conservan sus manifiestos anteriores.

## Límites

Seleccionar y consultar HP no añade combate. Siguen pendientes conversaciones, tiendas utilizables, ataques, habilidades, daño, equipo visible, otros jugadores/bots PC y el resto del catálogo. El terreno conserva el minimapa como textura provisional, sin edificios, vegetación ni materiales completos. La observación física de walk/run de enemigos, carrera del protagonista, otras clases, otras ciudades y otros teléfonos mantiene los límites indicados en el hito 10 hasta que haya nuevas pruebas específicas.
