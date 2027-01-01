# Android 0.63.0 — Partículas de Pulso espiritual

Pulso espiritual muestra la carga y las chispas desde el torso del guerrero o la guerrera. La descarga se orienta con el personaje al lanzar la habilidad. Se reutilizan las cuatro texturas DDS, las curvas de emisión y los tiempos originales de PC. La carga empieza a los 0,457421 s y la descarga a los 0,957016 s de la animación.

Para Android, los cinco emisores se muestrean a 60 Hz con una semilla fija dentro de los rangos originales. La carga usa la pista del hueso \`Bip01 Spine1\` de cada personaje al nacer cada partícula. El renderizador interpola entre muestras y agrupa las partículas por textura. La secuencia alcanza un máximo de 52 partículas simultáneas por personaje.

## Comandos

Desde \`proyecto-multiplataforma\`.

\`\`\`powershell
python -B herramientas/pulse_effect_assets.py
python -B herramientas/build.py core
python -B herramientas/build.py pc
python -B herramientas/build.py android --apk
python -B herramientas/verify_python_artifacts.py
python -B -m unittest discover -s herramientas -p 'test*_*.py'
\`\`\`

## Verificación

El renderizador de Android dibujó ambos personajes en una superficie GLES3 de prueba en PC con SwiftShader. La revisión comprobó las cuatro texturas de Pulso, las fases sin partículas antes y después, y los dos tipos de anillo de Giro. Queda ver el efecto con el personaje y el terreno en el Samsung. [Capturas de la prueba aislada](build/pulse-effects63/vista-gles.png).

Pasaron 71 pruebas de CTest y 421 de Python, con una omitida. Compilaron PC, ARM64 y x86_64. La APK firmada conserva los 2.222 recursos anteriores y añade siete para Pulso. [Informe de verificación](verificacion/hito-63.json).
