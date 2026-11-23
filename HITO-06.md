# Hito 06 — entrada al mundo y terreno original

Base Android **0.6.0**. Continúa la selección de personajes del hito 05. La evidencia de esta fase se registra en `verificacion/hito-06.json`; los diagnósticos de desarrollo permanecen en `build/`.

**Verificado físicamente el 30 de octubre de 2026.** El mismo APK 0.6.0 se instaló y probó en SM-S731B, ARM64 y API 36. Entró al mundo y dibujó una celda de Shinsoo (`metin2_map_a1`, celda 1,2); Volver canceló la sesión y el personaje temporal quedó eliminado por el protocolo normal. Esta es la última versión comprobada físicamente.

## Alcance

El botón original **Entrar** envía la ranura elegida al canal de juego. El cliente recibe el personaje principal, su posición y sus 255 atributos. Espera a que se carguen los recursos del terreno antes de enviar `ENTERGAME`; después recibe la fase de mundo del servidor y mantiene la conexión cifrada.

La escena muestra una celda real de cualquiera de las tres ciudades iniciales. Se elige mediante las coordenadas del servidor y `atlasinfo.txt`, se leen sus alturas y se proyecta su minimapa original sobre la geometría. Un marcador del juego indica la posición de aparición. No se generan alturas ni imágenes de sustitución.

**Todavía no es el mundo completo del cliente PC.** La imagen del minimapa sirve como textura provisional: faltan los materiales por capas del terreno, edificios, vegetación, modelos y animaciones de personajes, movimiento y combate. Tampoco se ha conectado la lógica de inventario, habilidades o misiones a sus pantallas móviles. Los paquetes de esas funciones se reciben y se consumen de forma acotada, sin simular sus sistemas.

Solo se incluyen las ciudades iniciales de Shinsoo, Chunjo y Jinno. Si el personaje está en otro mapa, se muestra el fallo de carga y se puede regresar al acceso; esta base no cambia su posición en el servidor. Crear o borrar personajes sigue sin exponerse en la interfaz Android.

## Recursos y geometría

| Recurso | Uso |
|---|---|
| `root.pck/atlasinfo.txt` | Nombres, bases y dimensiones de los mapas |
| `OutdoorA1.pck`, `OutdoorB1.pck`, `OutdoorC1.pck` | Datos originales de las tres ciudades |
| `setting.txt` | Base, tamaño, escala horizontal y altura |
| `height.raw` | Cuadrícula de alturas con sus bordes originales |
| `attr.atr` y `tile.raw` | Atributos y datos de terreno, conservados para la siguiente integración |
| `minimap.dds` | Imagen original proyectada sobre las alturas |

Cada celda contiene **16.641 vértices y 98.304 índices**, correspondientes a 128×128 cuadriláteros. Se conserva la diagonal y la interpolación de altura utilizadas por el código PC. El atlas admite las rutas relativas seguras y los nombres repetidos en áreas distintas que aparecen en los archivos originales; se rechazan los datos incompatibles y las regiones conflictivas.

`TerrainView` utiliza GLES3 y restaura el estado gráfico que modifica para poder dibujar después los paneles y botones originales. Se destruyen sus recursos al perder el contexto y se preparan de nuevo cuando corresponde. Atrás y el botón Volver cancelan el canal; pasar a Inicio limpia la sesión y regresa al acceso.

## Protocolo y compatibilidad

`GameClient` incorpora los estados Selecting, Loading, Entering y World. La selección y la entrada son operaciones separadas: `SelectCharacter(slot)` y `EnterWorld()`. Este último requiere que estén completos el personaje principal y sus atributos. La UI lo llama después de cargar el terreno en CPU y GPU.

Se corrigieron dos diferencias encontradas con el servidor real:

- El mensaje de hora utiliza `time_t` de ocho bytes en el servidor actual; también se admite el formato histórico de cuatro.
- El emisor antiguo de información de misiones copia la cabecera antes de aumentar su longitud por los campos opcionales. El receptor calcula el tamaño por sus siete indicadores, igual que el cliente PC, y valida tanto ese formato como el que anuncia la longitud completa. Una misión truncada o con indicadores desconocidos se rechaza.

Los diagnósticos de red guardan estados, contadores y una secuencia limitada de encabezados/longitudes. No incluyen los contenidos de los paquetes ni las claves de sesión. `world-state.json` informa del mapa, celda, geometría y estado de carga, sin nombre ni identificador del personaje.

## Código principal

| Ruta relativa al proyecto | Función |
|---|---|
| `compartido/src/GameClient.cpp` | Selección, carga del personaje, entrada y recepción acotada del mundo |
| `compartido/include/m2/world/MapTerrain.h` | Modelo portable de una celda |
| `compartido/src/MapTerrain.cpp` | Atlas, ajustes, alturas, atributos, minimapa y malla |
| `plataformas/android/TerrainView.cpp` | Dibujo GLES3 del terreno original |
| `plataformas/android/GameResources.cpp` | Botón Entrar, carga, panel de estado y regreso |
| `herramientas/world_live_smoke.py` | Pruebas reales con personaje temporal y recuperación segura |

## Compilar y probar

Desde `metin2-local`, con los compiladores y el servidor local ya disponibles:

```powershell
python -B proyecto-multiplataforma/herramientas/build.py core
python -B -m unittest discover -s proyecto-multiplataforma/herramientas -p tests_world_live_smoke.py -v
python -B proyecto-multiplataforma/herramientas/world_live_smoke.py
python -B proyecto-multiplataforma/herramientas/build.py android --apk --server-host 192.168.0.7 --auth-port 11000 --game-port 11011
python -B proyecto-multiplataforma/herramientas/verify_python_artifacts.py
python -B proyecto-multiplataforma/herramientas/android_smoke.py --install --exercise
python -B proyecto-multiplataforma/herramientas/world_live_smoke.py --android-only
```

Para el teléfono se requiere USB autorizado, pantalla desbloqueada y nuestra app visible. Se admite `--sdk RUTA`. Continúan NDK r27d, Java 21, SDK android-34, build-tools 34.0.0 y D8 36.1.0. ARM64 y x86_64 se compilan; la ejecución física de referencia es ARM64.

La prueba crea una cuenta ordinaria con un marcador único y un personaje de nivel 1 por el protocolo normal del juego. **La limpieza usa la eliminación normal del personaje**, cuya respuesta confirma la retirada de sus cachés. Borrarlo directamente por SQL tras cerrar la conexión sería insuficiente: el servidor conserva esas cachés durante varios minutos. Después se comprueba la ausencia de sus objetos, misiones y otros datos; solo se retiran la copia archivada, índice y cuenta propios. Los registros normales de auditoría del servidor se conservan.

El archivo de diagnóstico contiene marcadores, identificadores temporales y huellas de propiedad; no guarda contraseñas, códigos de borrado ni hashes utilizables para autenticar. Si una ejecución se interrumpe, se puede recuperar exclusivamente su cuenta QA:

```powershell
python -B proyecto-multiplataforma/herramientas/world_live_smoke.py --recover proyecto-multiplataforma/build/resultado-world-live.json
```

La recuperación verifica la identidad completa antes de restablecer una contraseña temporal en memoria y borrar por el protocolo. Cualquier cambio de propiedad bloquea la eliminación. Para un informe Android se usa su ruta `resultado-world-live-android.json`, con el teléfono autorizado conectado.

## Verificación y siguiente fase

Las doce pruebas del núcleo cubren terreno sintético y original de los tres reinos, red, cifrado, fragmentación, selección/carga/entrada, mensajes de misiones, errores y cancelación. Diecinueve pruebas de la herramienta QA comprueban propiedad, recuperación, eliminación confirmada, transmisión de credenciales y uso exclusivo de la marca privada Android. Los resultados físicos y la comparación de los recursos con Windows quedan separados en `verificacion/hito-06.json`.

Se compararon los ocho paquetes del APK y las seis lecturas de la celda con el lector Windows: atlas, ajustes, alturas, atributos, tiles y minimapa. Las 116 bibliotecas nativas del APK coinciden con la auditoría. El teclado y Home/reanudación se comprobaron en las pantallas anteriores; en el mundo se probó Volver, sin una prueba física adicional de Inicio durante esa sesión. La captura revisada está en `verificacion/hito-06-mundo.png`. Solo una ciudad/celda se observó en el teléfono; las tres ciudades se comprobaron mediante los contratos del lector.

La entrega verificada reutiliza CPython del hito 03 y añade los tres paquetes de terreno a los cinco anteriores. `entregas/hito-06/LEEME.md` identifica fuentes, recursos y hashes. `hito-06-previa/` conserva la captura histórica anterior a la prueba física. La siguiente fase es portar modelos y animaciones, materiales y objetos del mapa, y conectar movimiento e interacción con el estado recibido.
