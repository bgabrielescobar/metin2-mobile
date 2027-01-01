# Android 0.68.0 — Tocón

Tocón se aprende con puntos de habilidad en la doctrina mental. Se puede lanzar en el sitio, con las manos vacías o con el arma equipada. El acceso táctil aparece después de aprenderlo.

El guerrero y la guerrera usan la animación original de PC. En Android, la petición al servidor se envía al pisotón de la animación, a los 1,240876 segundos. El servidor determina a qué enemigos cercanos daña y si los aturde. Abrir un menú que interrumpa el lanzamiento antes del impacto evita gastar maná o iniciar la recarga.

## Comandos

Desde `proyecto-multiplataforma`.

```powershell
python -B herramientas/stomp_assets.py
python -B herramientas/build.py core
python -B herramientas/build.py pc
python -B herramientas/build.py android --apk
python -B herramientas/verify_python_artifacts.py
python -B -m unittest discover -s herramientas -p 'test*_*.py'
```

## Verificación

La prueba de protocolo cubre el aprendizaje, el lanzamiento sin objetivo ni arma, la cancelación, el momento del impacto, el consumo de maná y la recarga. La prueba de controles comprueba el cuarto acceso en el arco. Se validó la animación y el anclaje del arma en las 16 apariencias de guerrero incluidas.

Quedan las partículas y el sonido originales de Tocón, además de probar el daño y el aturdimiento en una partida en la LAN con el Samsung. [Informe de verificación](verificacion/hito-68.json).
