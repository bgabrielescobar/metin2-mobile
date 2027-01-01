# Hito 297 · Monturas, mascotas y fabricación tras reconectar

[Avance estimado](AVANCE-PORT.md) **85 %** · [Resultados verificados](build/qa297/summary.json) · [Comprobador](build/qa297/check.py)

Se reutilizó la APK 1.0.253 del hito 296 en Android x86-64 con 1 GB de RAM y servidor local aislado. Los cambios corresponden a la automatización y la validación. Las pruebas del Samsung siguen separadas.

## Tres sesiones con personajes temporales

- [Montura y mascotas](build/qa297/companions/resultado-world-live-android.json). Se dibujaron el jinete y la montura 20101. Tras desmontar se invocaron los cinco compañeros, del 36001 al 36005. Al salir con el quinto activo y volver a entrar, el personaje siguió a pie. El panel no conservó una mascota activa ni dibujos de la sesión anterior. La [nueva invocación](build/qa297/companions/party-companion-resummoned.png) registró 117 dibujos de la mascota 36001.
- [Entrenamiento](build/qa297/training3/resultado-world-live-android.json). Se comprobaron la cancelación, el cambio de selección y el bloqueo por saldo insuficiente. Al volver a entrar, la pasiva y la primera habilidad permanecieron en rango 2. Quedaban seis puntos, tres esencias y 500.000 Yang.
- [Fabricación](build/qa297/recipe50816/resultado-world-live-android.json). El taller consumió dos pilas de 40 y 60 unidades de 50804 y una unidad de 50726. Tras reconectar había [100 unidades de 50816](build/qa297/recipe50816/party-bench-success.png) y 100.000 Yang. La tarifa fue cero.

El [validador del taller](herramientas/workshop_live_smoke.py) admite las recetas 50813 a 50816 mediante el argumento `--batch-recipe`. Las cuatro se contrastaron con [cube.txt](../server/share/locale/english/cube.txt). Esta ronda ejecutó la 50816 en Android. Pasaron las [530 pruebas de Python](build/qa297/regression.log).

## Estabilidad y límites

La primera consulta de Docker agotó el plazo. El acceso a la base temporal comprueba el identificador del contenedor y su almacenamiento en memoria antes de reutilizarlo. Las consultas ordinarias conservan su ruta original.

En otro intento Windows informó de falta de memoria y ADB perdió el emulador. Se reinició el emulador y se [recuperó la sesión](build/qa297/recovery.log) antes de repetir el entrenamiento. Los intentos interrumpidos se excluyeron del resumen. [Cierre y recuentos](build/qa297/cleanup.txt).

El área conserva tres de cuatro puntos. Faltan pruebas físicas y contraste del flujo completo con PC. La incidencia de memoria del equipo no permite atribuir una fuga al juego ni considerar resuelta la estabilidad prolongada.
