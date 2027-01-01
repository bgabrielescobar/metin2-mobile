# Android 0.69.0 — Efectos y sonido de Tocón

El pisotón de Tocón reproduce los cuatro emisores del cliente de PC a partir de los 1,240876 segundos. Tres emisores siguen la animación y el cuarto conserva el punto en el que nació cada partícula. Se usa la secuencia de la animación básica.

El guerrero reproduce tres entradas de su guion de sonido y la guerrera dos. Los cuatro WAV son copias directas de los paquetes de PC. Android los precarga al abrir el cliente y detiene los sonidos al enviar el juego al fondo.

## Comandos

Desde `proyecto-multiplataforma`.

```powershell
python -B herramientas/stomp_effect_assets.py
python -B herramientas/build.py core
python -B herramientas/build.py pc
python -B herramientas/build.py android --apk
python -B herramientas/verify_python_artifacts.py
python -B -m unittest discover -s herramientas -p 'test*_*.py'
```

## Verificación

El renderizador GLES de Android dibujó y retiró las cuatro capas de Tocón para el guerrero y la guerrera en una prueba fuera de pantalla con SwiftShader. Los fotogramas muestran al guerrero en la fila superior y a la guerrera en la inferior, en los mismos tres momentos. Se cotejaron 17 recursos con los paquetes de PC y se verificaron los cuatro WAV dentro del APK firmado.

Queda comprobar la reproducción audible y el efecto junto a personajes y terreno durante una partida en el Samsung. [Fotogramas del efecto](verificacion/hito-69-tocon.png) · [Informe de verificación](verificacion/hito-69.json).
