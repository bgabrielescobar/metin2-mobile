# Hito 356 · Portales, cámara y sonido en el POCO M5

**98 % estimado (+1)**. Chat y audio llega a 4/4. Renderizado del entorno y estabilidad permanecen en 3/4 cada uno.

## Jade 1.0.308

[APK LAN para 192.168.0.6](entregas/Jade-1.0.308-LAN-PC/Metin2-Base-Android.apk) · [SHA-256](entregas/Jade-1.0.308-LAN-PC/Metin2-Base-Android.apk.sha256). ARM64 y x86-64 compilados. Firma y bibliotecas verificadas y 13 005 recursos conservados. Instalación sobre la 1.0.307 con datos preservados. Arranque en frío de la actividad en 1,754 s a 2408 × 1080. Las mediciones físicas corresponden a ARM64.

## Portales y cámara

[Comparación PC, 1.0.306 y 1.0.308](build/qa356/review.html) · [Vista conjunta](build/qa356/preview.png)

El sombreado aditivo móvil usa ocho ubicaciones de los archivos de PC en cuatro mapas. Las capturas confirman el resplandor rojo bajo el arco en Cabo Dragón, Bosque de la Niebla y Monte Trueno. El centro es más luminoso que en PC. Falta verificar las demás ubicaciones, incluida Bahía Arena Negra. Los identificadores de ruta no corresponden al número del mapa de destino.

La cámara muestrea el relieve entre el personaje y el ojo, sube al encontrar un obstáculo y baja progresivamente al despejarlo. En la vista baja la elevación adicional fue de 604,55 unidades en Cabo, 0 en Bosque y 821,53 en Monte. Persiste una franja de terreno en primer plano en Monte. La [prueba nativa](herramientas/android_camera_clearance_check.cpp) incluye terreno plano, loma, desnivel extremo, altura inválida y recuperación a 30 y 60 FPS.

## Duelo

El POCO pasó de 760 a 570 puntos de vida. El rival cayó de 760 a 0. Se verificaron seis ataques, la revancha y el bloqueo de ataques posteriores. [Registro de audio](build/qa356/duel.log) del proceso del duelo con 200 efectos disponibles, cero errores de carga y el impacto 8 durante el combate. El usuario confirmó que los golpes se oían sin cortes. La comprobación auditiva corresponde al duelo observado.

## Monte Trueno

[Primer intento](build/qa356d/route-302-10104/estabilidad.html) · [Eventos de reaparición](build/qa356d/route-302-10104/session-events.jsonl)

En reposo se midieron 59,43 FPS y con movimiento 59,60. La primera sesión registró 17 muestras en 509,66 s. El personaje revivió con 50 puntos de vida y volvió a 0. El monitor detectó el cuadro de muerte antes de la confirmación del servidor y detuvo la prueba con la sesión segura y el mundo activos. El monitor ahora espera hasta cinco segundos y vuelve a verificar proceso, mapa y sesión antes de intentar la recuperación. Pasaron las ocho pruebas de [regresión](herramientas/tests_soak_world_guard.py). Este cambio solo afecta al monitor de pruebas.

[Segundo intento](build/qa356e/route-302-10104/estabilidad.html) · [Registro de muertes y reapariciones](build/qa356e/route-302-10104/session-events.jsonl)

Se registraron 23 muestras durante 689,77 s. En los 73,44 s de fotogramas muestreados se midieron 59,38 FPS, con una ventana mínima de 58,61 FPS, un intervalo máximo de 33,59 ms y ninguno superior a 100 ms. La memoria PSS osciló entre 400,26 y 428,54 MiB, de 413,59 al inicio a 414,61 al final. La temperatura máxima de batería fue de 33 °C.

Se confirmaron tres reapariciones. La cuarta muerte activó el límite del monitor, SOAK_RECOVERY_LIMIT. En ese momento seguían activos la sesión segura, el terreno y el personaje. La prueba terminó con error y no certifica estabilidad prolongada. El siguiente recorrido debe alejar al personaje de los enemigos antes de la medición sostenida y mantener aparte la prueba de reaparición. Los 30 minutos autorizados se compartieron entre el duelo, los mapas y los dos intentos.

Se retiró la regla privada temporal del POCO. Las dos ejecuciones terminaron con cero cuentas y cero personajes en la base temporal.

