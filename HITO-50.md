# Hito 50 — Viento Negro en Android

La versión 0.50.0 incorpora a Jayang los modelos del Soldado, el Maníaco y el Arquero Viento Negro, junto con Jak-To, To-Su y Gu-Ryung. Sus 18 identificadores incluyen las variantes de Tormenta Negra. El catálogo contiene 43 animaciones nuevas de los paquetes originales, con reposo, movimiento, ataques, reacciones y muerte según cada modelo. El cliente reproduce las variantes de ataque en secuencia cuando recibe los eventos del servidor. Tres modelos tienen un tercer ataque original.

Jayang conserva sus modelos de NPC y mascotas. El catálogo completo de la zona supera 64 MiB si se carga de una vez. Android selecciona los modelos cercanos según el objetivo, la cámara y la distancia. Carga como máximo un modelo nuevo por fotograma. Si necesita espacio, libera modelos fuera de esa selección. El cuerpo y la sombra usan los mismos modelos residentes. El paquete conserva las 57 animaciones previas byte por byte.

La prueba LAN usó un personaje temporal cerca de grupos del mapa original. Recibió los identificadores 401, 402, 403 y 454, asociados a cuatro modelos, y confirmó 100 % de vida para el enemigo seleccionado. Al terminar se retiraron la cuenta, el personaje, los índices y las cachés de prueba. Los contratos del núcleo cubren el tercer ataque, el uso de un ataque original disponible cuando falta una variante, la reacción de daño, la muerte y la selección de modelos dentro del presupuesto.

Queda por comprobar en el Samsung el combate visual y la carga de modelos al cambiar de zona. Las demás familias de Ciudad 2 y la navegación de misiones por portal siguen pendientes.

## Comandos

Desde `proyecto-multiplataforma`.

```powershell
python -B herramientas/build.py core
python -B herramientas/build.py pc
python -B herramientas/build.py android --apk
python -B herramientas/verify_python_artifacts.py
python -B herramientas/verificar_recursos_mobs.py
python -B -m unittest discover -s herramientas -p 'test*_*.py'
python -B herramientas/black_wind_live_smoke.py --timeout 45
```

Los recursos convertidos ya están en `dependencias/actores-combate`. Si necesitas regenerarlos con el exportador de Granny, compila el exportador local y genera primero en una carpeta de trabajo.

```powershell
cmake --build build/model-export7 --config Release --parallel 2
python -B herramientas/actor_converter10/export_actors.py --combat --expanded --city2-npcs --black-wind --output build/hito50/actores
```

Valida la salida con `actor_models.actor_files`, copia las entradas que devuelve al directorio de la dependencia y actualiza las etiquetas con `python -B herramientas/target_labels.py`.

Pasaron 70 pruebas del núcleo y 413 de Python, con una omitida. Compilaron PC y Android ARM64/x86_64. Se verificaron la firma del APK, 116 bibliotecas Android y 350 recursos de los paquetes originales. El total del catálogo de Jayang es de 105.249.796 bytes, repartidos en modelos que el cliente selecciona dentro del límite de 67.108.864 bytes.
