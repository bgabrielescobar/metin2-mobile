# Android 0.57.0 — Guardias y pescadores

Bokjung incorpora el modelo original del alguacil. Bakra incorpora el del guardián con lanza y el de su alguacil. Las tres capitales reciben el modelo original del Pescador, el del capitán y los modelos de los guardias que corresponden a cada ciudad. En conjunto son cinco modelos nuevos con sus texturas y animaciones principales de reposo de PC.

Los habitantes usan los identificadores que anuncia el servidor. En Bokjung y Bakra, el cliente tiene un modelo asignado a los 34 tipos de NPC registrados en el archivo de apariciones de cada mapa. Las dos ciudades cargan los modelos cerca del jugador con el presupuesto de 64 MiB para los actores.

## Compilación y pruebas

Desde `proyecto-multiplataforma`.

```powershell
python -B herramientas/build.py core
python -B herramientas/build.py pc
python -B herramientas/build.py android --apk
python -B herramientas/verify_python_artifacts.py
python -B herramientas/verificar_recursos_mobs.py
python -B -m unittest discover -s herramientas -p 'test*_*.py'
python -B herramientas/city2_npc_smoke.py --fixture bokjung --timeout 45
python -B herramientas/city2_npc_smoke.py --fixture bakra --timeout 45
python -B herramientas/city2_npc_smoke.py --fixture bakra-watch --timeout 45
python -B herramientas/city2_npc_smoke.py --fixture shinsoo-fishing --timeout 45
```

Las pruebas de LAN usan personajes temporales. Reciben los NPC reales y verifican que el catálogo de Android resuelve sus modelos. Las pruebas de tienda comprueban la apertura de las tres pestañas y el envío del cierre.

Para regenerar los modelos y conservar los catálogos anteriores, exporta con el conversor de Granny ya compilado. Comprueba la salida con `actor_models.actor_files`, copia las entradas que devuelve a `dependencias/actores-combate` y ejecuta `python -B herramientas/target_labels.py`.

```powershell
python -B herramientas/actor_converter10/export_actors.py --combat --expanded --city2-npcs --black-wind --savages --white-oath --metins --regional-npcs --output build/hito57/actores
```

## Verificación

El servidor confirmó la selección del alguacil de Bokjung, los dos guardias de Bakra y el Pescador de Shinsoo. En Bokjung y Bakra se abrieron las tres pestañas de la tienda premium y se envió el cierre. Se retiraron las cuatro cuentas y sus personajes temporales.

Compilaron PC, Android ARM64 y Android x86_64. Pasaron 70 pruebas del núcleo y 417 de Python, con una omitida. Se verificaron 116 bibliotecas Android y 599 entradas de paquetes originales. Queda por comprobar la apariencia en el Samsung. [Informe de verificación](verificacion/hito-57.json).
