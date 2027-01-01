# Android 0.52.0 — Juramento Blanco y jefes de Jayang

Jayang incorpora siete modelos, 16 identificadores y 49 animaciones originales. Tres modelos cubren al soldado, la arquera, el general y el comandante del Juramento Blanco y sus variantes. Los otros cuatro son Mahon, Bo, Goo-Pae y Chuong. Mahon y Goo-Pae conservan su tercera variante de ataque. La arquera usa su ataque original.

Android añade las nuevas animaciones al catálogo que carga por cercanía. El cliente decodifica un modelo a la vez. El archivo de instalación incorpora los datos de los nuevos enemigos y aplica el mismo presupuesto gráfico de 64 MiB a los actores residentes.

La prueba LAN anunció al soldado 301 y a la arquera 302. Al seleccionar a la arquera, el servidor confirmó su vida. El personaje temporal, su cuenta y sus cachés se retiraron al terminar.

Falta verificar el combate, los jefes y la carga de modelos en el Samsung. Las piedras Metin y la continuación automática de rutas de misión al cruzar un portal siguen pendientes.

## Comandos

Desde `proyecto-multiplataforma`.

```powershell
python -B herramientas/build.py core
python -B herramientas/build.py pc
python -B herramientas/build.py android --apk
python -B herramientas/verify_python_artifacts.py
python -B herramientas/verificar_recursos_mobs.py
python -B -m unittest discover -s herramientas -p 'test*_*.py'
python -B herramientas/black_wind_live_smoke.py --white-oath --timeout 45
```

Los recursos convertidos están en `dependencias/actores-combate`. Para regenerarlos usando el exportador de Granny del proyecto, ejecuta `python -B herramientas/actor_converter10/export_actors.py --combat --expanded --city2-npcs --black-wind --savages --white-oath --output build/hito52/actores`. Valida la salida con `actor_models.actor_files`, copia las entradas a la dependencia y ejecuta `python -B herramientas/target_labels.py` para actualizar los nombres.

Compilaron PC y Android ARM64/x86_64. Pasaron 70 pruebas del núcleo y 415 de Python, con una omitida. Se auditaron la firma del APK, 116 bibliotecas Android, 557 recursos de los paquetes originales y los límites binarios de 178 animaciones.
