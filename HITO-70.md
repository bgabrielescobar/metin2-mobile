# Android 0.70.0 — Golpe de espada

El guerrero de doctrina mental puede aprender Golpe de espada en **Habilidades**. Una vez aprendida, aparece con su icono original en el arco del ataque. Usa espada o arma de dos manos y requiere un enemigo confirmado por el servidor. Al pulsarla, el personaje se acerca si hace falta.

La animación original dura 1,4 segundos para el guerrero y la guerrera. Android envía el disparo al llegar a los 0,677859 segundos de la animación. El servidor controla el daño, el área y el derribo. El cliente omite el disparo si al soltarlo el objetivo ya no está disponible o quedó fuera de alcance.

## Comandos

Desde `proyecto-multiplataforma`.

```powershell
python -B herramientas/sword_shot_assets.py
python -B herramientas/build.py core
python -B herramientas/build.py pc
python -B herramientas/build.py android --apk
python -B herramientas/verify_python_artifacts.py
python -B -m unittest discover -s herramientas -p 'test*_*.py'
```

## Verificación

La prueba local cubre el aprendizaje, el alcance de 1.200 unidades, la orden de disparo, el consumo de maná, la recarga y la desaparición del objetivo durante la animación. También se verificó el quinto acceso táctil y el anclaje del arma en las 16 apariencias de guerrero incluidas.

Quedan la representación visual del proyectil, sus efectos y su sonido, además de la prueba del combate contra el servidor LAN en el Samsung. [Informe de verificación](verificacion/hito-70.json).
