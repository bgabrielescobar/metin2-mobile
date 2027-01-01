# Android 0.51.0 — Salvajes y bestiales de Jayang

La segunda ciudad de Shinsoo incorpora cinco modelos originales, 15 identificadores y 29 animaciones. Incluye la infantería, el siervo, el arquero y el general salvajes, sus variantes bestiales y el Capitán Bestial. Cada modelo usa los clips disponibles en los recursos de PC, con las variantes de ataque, la reacción al daño y la muerte cuando el servidor anuncia esos eventos.

El catálogo de Jayang contiene 40 modelos. Android lee sus límites, duraciones y tamaños al entrar. Al necesitar uno de los modelos cercanos, lee y comprueba sus archivos, decodifica sus animaciones, las sube al renderer y libera los datos temporales de CPU. El cuerpo y la sombra usan la misma residencia de modelos, con el presupuesto gráfico de 64 MiB aplicado antes de subir cada modelo.

La prueba LAN confirmó cuatro modelos salvajes y recibió la vida del objetivo seleccionado. La cuenta temporal, el personaje y sus cachés se retiraron al terminar. Se compararon los límites y duraciones de los 129 clips con los archivos binarios. El modelo más grande requiere 9.227.787 bytes de archivos de animación antes de decodificar.

Queda pendiente la prueba visual y de rendimiento en el Samsung. Todavía faltan el Juramento Blanco, las piedras Metin y la navegación automática de misiones al cruzar un portal.

## Comandos

Desde `proyecto-multiplataforma`.

```powershell
python -B herramientas/build.py core
python -B herramientas/build.py pc
python -B herramientas/build.py android --apk
python -B herramientas/verify_python_artifacts.py
python -B herramientas/verificar_recursos_mobs.py
python -B -m unittest discover -s herramientas -p 'test*_*.py'
python -B herramientas/black_wind_live_smoke.py --savages --timeout 45
```

Los recursos convertidos se guardan en `dependencias/actores-combate`. Para regenerarlos desde los recursos de PC con el exportador local de Granny, usa `python -B herramientas/actor_converter10/export_actors.py --combat --expanded --city2-npcs --black-wind --savages --output build/hito51/actores`. Valida y copia las entradas de `actor_models.actor_files` a la dependencia y ejecuta `python -B herramientas/target_labels.py` para actualizar las etiquetas.

Compilaron PC y Android ARM64/x86_64. Pasaron 70 pruebas del núcleo y 414 de Python, con una omitida. Se auditó la firma del APK, 116 bibliotecas y 429 recursos de los paquetes originales.
