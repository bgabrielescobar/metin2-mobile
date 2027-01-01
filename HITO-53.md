# Android 0.53.0 — Piedras Metin de Jayang

| Piedra | Nivel | VNUM |
| --- | ---: | ---: |
| Metin Negro | 25 | 8005 |
| Metin de Oscuridad | 30 | 8006 |
| Metin de Celos | 35 | 8007 |

En Jayang se pueden seleccionar las piedras con un toque y usar el ataque normal o Giro de espada. La barra de vida toma el porcentaje del servidor. Cada piedra usa su textura original, la pose en reposo y la animación de destrucción de 3,5 segundos. La animación se activa cuando el servidor confirma la muerte.

La prueba LAN cifrada encontró el Metin Negro en una aparición natural y confirmó el 100 % de vida al seleccionarlo. La cuenta y el personaje temporales se retiraron al terminar. Las pruebas del núcleo cubren el ataque, el daño, los cambios de vida y la muerte de un Metin, además de su inclusión como objetivo secundario de Giro de espada.

Queda comprobar la destrucción en el Samsung. El humo y la animación de caída al aparecer, los Metin de otros mapas y las rutas de misión a través de portales siguen pendientes.

## Comandos

Desde la carpeta `proyecto-multiplataforma`.

```powershell
python -B herramientas/build.py core
python -B herramientas/build.py pc
python -B herramientas/build.py android --apk
python -B herramientas/verify_python_artifacts.py
python -B herramientas/verificar_recursos_mobs.py
python -B -m unittest discover -s herramientas -p 'test*_*.py'
python -B herramientas/black_wind_live_smoke.py --metins --timeout 45
```

Para regenerar los modelos con el conversor local, ejecuta `python -B herramientas/actor_converter10/export_actors.py --combat --expanded --city2-npcs --black-wind --savages --white-oath --metins --output build/hito53/actores`. Valida la salida con `actor_models.actor_files`, copia las entradas a `dependencias/actores-combate` y actualiza los nombres con `python -B herramientas/target_labels.py`.

La [APK vigente](entregas/Metin2-Base-Android.apk) y el [informe de verificación](verificacion/hito-53.json) contienen la compilación y las comprobaciones de este hito.

Compilaron PC y Android para ARM64 y x86_64. Pasaron 70 pruebas del núcleo y 416 de Python, con una omitida. Se verificaron la firma de la APK, 116 bibliotecas de Android, 569 recursos de los paquetes originales y los límites de 184 animaciones. En el Samsung quedó instalada la 0.53.0 y pasaron tres pruebas nativas de combate, habilidades y animación. En la partida de prueba se dibujó el Metin Negro y se comprobó su selección táctil y la barra de vida.
