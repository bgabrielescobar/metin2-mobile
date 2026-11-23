# Android 0.67.0 — Descarga de Golpe

Golpe muestra las tres ondas y las chispas del cliente de PC. El efecto empieza a los 0,943590 segundos de la animación. La segunda y la tercera onda aparecen 44 y 100 milisegundos después, más adelante en la dirección del ataque. La malla se reproduce con sus 31 fotogramas originales y las partículas usan las tres texturas DDS de PC. La textura JPEG de las ondas se empaqueta como TGA con los mismos píxeles RGB decodificados.

Los doce emisores se muestrean a 60 Hz con una semilla fija dentro de los rangos originales. En el guerrero las ondas siguen el hueso Bip01 Footsteps. En la guerrera se usa el origen del personaje, el mismo recurso que toma PC cuando ese hueso falta.

## Comandos

Desde `proyecto-multiplataforma`.

```powershell
python -B herramientas/strike_effect_assets.py
python -B herramientas/build.py core
python -B herramientas/build.py pc
python -B herramientas/build.py android --apk
python -B herramientas/verify_python_artifacts.py
python -B -m unittest discover -s herramientas -p 'test*_*.py'
```

## Verificación

El renderizador de Android dibujó la secuencia fuera de pantalla en PC con SwiftShader. Se comprobó el orden y la desaparición de las tres ondas, el dibujo de las partículas en ambos personajes y la recuperación del estado gráfico. Ocho recursos coinciden con sus entradas en los paquetes originales. La regeneración de Pulso produjo las mismas secuencias de partículas.

Queda revisar la descarga durante una partida en el Samsung. [Vista del renderizador](verificacion/hito-67-golpe.png) · [Informe de verificación](verificacion/hito-67.json).
