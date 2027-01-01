# Android 0.71.0 — Proyectil de Golpe de espada

En la animación básica, el proyectil del personaje local sale de la mano derecha después de enviar el disparo. Las tres mallas originales se reproducen a 50 fotogramas por segundo. El proyectil avanza con la velocidad y la aceleración de PC, sigue al objetivo y desaparece al llegar. El servidor sigue calculando el daño y el derribo.

Se incluyeron los cuatro WAV originales y los tiempos de los guiones del guerrero y la guerrera. El juego precarga los clips junto con los de Tocón y los detiene al pasar a segundo plano.

## Comandos

Desde `proyecto-multiplataforma`.

```powershell
python -B herramientas/sword_shot_effect_assets.py
python -B herramientas/build.py core
python -B herramientas/build.py pc
python -B herramientas/build.py android --apk
python -B herramientas/verify_python_artifacts.py
python -B -m unittest discover -s herramientas -p 'test*_*.py'
```

## Verificación

SwiftShader dibujó las tres capas del proyectil para ambos modelos. Se verificaron el punto de salida, el seguimiento de un objetivo móvil, la desaparición al llegar y la restauración del estado gráfico. Los fotogramas muestran el vuelo del guerrero arriba y el de la guerrera abajo. Se cotejaron 18 recursos con los paquetes originales y se verificaron los WAV dentro del APK firmado.

Quedan el brillo de carga, la estela, las partículas de impacto y la representación del proyectil de otros jugadores. El sonido y el efecto dentro de una partida quedan por comprobar en el Samsung. [Fotogramas del vuelo](verificacion/hito-71-golpe-de-espada.png) · [Informe de verificación](verificacion/hito-71.json).
