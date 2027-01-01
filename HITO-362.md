# Hito 362 · Salida desde Ajustes en Monte Trueno

**99 % estimado (+0)**. Prueba física de Jade 1.0.310 a 2408 × 1080 en POCO M5. Duración de acceso temporal de 55,72 s. La prueba de salida pasó. La 1.0.311 no formó parte de este recorrido.

Se corrigió una carrera en [el controlador de pruebas](herramientas/portal_live_smoke.py). El contador puede avanzar antes de que aparezca el menú. Ahora se acepta el menú de salida si ya se ha abierto y se evita repetir el toque en ese caso. Pasaron las nueve pruebas de [regresión](herramientas/tests_portal_phone.py). El fallo anterior no aportaba trazas suficientes para demostrar su causa exacta. No se modificó la APK.

El [registro de controles](build/qa362a/thunder-west/exit.jsonl) confirma un toque en Ajustes, uno en salir desde Ajustes y otro en la opción de salida del menú. Se confirmó la cancelación de la sesión y el regreso a la página 2 de acceso. El personaje conservó los 760 puntos de vida. En la [medición de giros](build/qa362a/thunder-west/motion.json) se registraron 60,06 FPS durante 10,09 s, con intervalo máximo de 33,57 ms. La última de las seis muestras de ángulo repitió el valor anterior, por lo que no se certifican seis giros distintos. La regla temporal se retiró y no quedaron cuentas ni personajes de prueba.

Queda la estabilidad prolongada. El recorrido rápido no la acredita.
