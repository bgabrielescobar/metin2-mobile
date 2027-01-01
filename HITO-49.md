# Hito 49 — Habitantes de Jayang en Android

Android 0.49.0 incorpora 19 modelos originales de NPC para la segunda ciudad de Shinsoo. Entre ellos están el almacenista, el teletransportador, guardias, vendedores y personajes de misión como Deokbae, Yu-Rang y Harang. El entrenador de compañeros, el maestro de progresión y el comandante de guerra usan el modelo original de Chagirap en los cuatro mapas disponibles.

Cada mapa activa su catálogo al entrar. Jayang usa 29 modelos y conserva los modelos de animales y mascotas que ya estaban disponibles. Los otros mapas cargan 11 modelos. Las nuevas animaciones de reposo se muestrean a 10 poses por segundo y se interpolan al dibujarlas. Esto conserva la duración original y permite que los modelos de Jayang entren en el presupuesto de 64 MiB de GPU para actores. Las 38 animaciones de la 0.48.0 conservan los mismos bytes.

El catálogo vincula los modelos con los identificadores que anuncia el servidor. Durante la prueba LAN se identificaron los NPC cercanos y se abrió y cerró la tienda premium de tres pestañas. La prueba usó un personaje temporal en una posición transitada de Jayang y retiró la cuenta, el personaje, sus índices y cachés al terminar. La prueba verifica los paquetes, los modelos asociados y la interacción con el servidor. Queda pendiente la revisión gráfica en el Samsung.

Esta fase cubre NPC y sus animaciones de reposo. Quedan pendientes otros actores, entre ellos el ayudante de eventos, las monturas, los enemigos de Jayang, las vetas y las piedras Metin. También queda pendiente la navegación automática de misiones a través del portal.

## Comandos

Desde `proyecto-multiplataforma`.

```powershell
python -B herramientas/build.py core
python -B herramientas/build.py pc
python -B herramientas/build.py android --apk
python -B herramientas/verify_python_artifacts.py
python -B herramientas/verificar_recursos_mobs.py
python -B -m unittest discover -s herramientas -p 'test*_*.py'
python -B herramientas/city2_npc_smoke.py --timeout 45
```

Los recursos convertidos ya están en `dependencias/actores-combate`. Para regenerarlos, compila el exportador de Granny y genera primero en una carpeta de trabajo.

```powershell
cmake --build build/model-export7 --config Release --parallel 2
python -B herramientas/actor_converter10/export_actors.py --combat --expanded --city2-npcs --output build/hito49/actores
```

Valida la salida con `actor_models.actor_files`, copia las entradas que devuelve al directorio de la dependencia y ejecuta `python -B herramientas/target_labels.py` para regenerar las etiquetas españolas del catálogo activo.

Pasaron 70 pruebas del núcleo y 412 de Python, con una omitida. Compilaron PC y Android ARM64/x86_64. Se verificaron la firma del APK, 116 bibliotecas Android y 238 recursos de los paquetes originales. El cálculo del presupuesto de actores para Jayang da 65.168.396 bytes.
