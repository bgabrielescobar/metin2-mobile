# Hito 246 · Interfaz y combos con pulsación mantenida

[APK 1.0.206, código 308](build/qa246/1.0.206.apk). SHA-256 `43cee68fbc8fedac56f32196fcdddc4dcd50e31f90554f7578eb41811a5b4e0f`. Pasaron la verificación de las firmas v2 y v3 y la comprobación del ZIP, las dos bibliotecas, el catálogo y los iconos.

## Cambios

La interfaz del mundo reutiliza el programa, las matrices, el estado de dibujo y los atributos de vértices entre envíos compatibles. Cada dibujo conserva sus propias texturas y sus vértices, en el orden original. Se vuelve a configurar el dibujo si cambian el formato o tamaño de los vértices, la transformación, el área de dibujo o el estado de mezcla. La reutilización termina antes de volver al resto del motor.

El botón mantenido puede iniciar el siguiente movimiento entre el dibujo de la escena y la interfaz. Se usa la misma condición que en la actualización normal. Se necesitan todos los contactos del paso anterior y se comprueba si el botón sigue pulsado. Los plazos de entrada y de red se mantienen. La nueva opción `--hold-combo` del programa de prueba comprueba una pulsación mantenida durante al menos el segundo paso, su liberación y la ausencia de toques en espera.

## Comprobaciones

Pasaron [77 comprobaciones con OpenGL simulado](build/qa246/ui-test.log), [434 pruebas Python](build/qa246/final-python.log) y [cuatro pruebas nativas x86_64](build/qa246/native-android.json). Se usó el emulador Android 14 x86_64 con GPU del equipo, Vulkan desactivado y servidor local. No se probó esta APK en un teléfono físico ARM64.

## Rendimiento

La caminata con servidor local pasó [antes](build/qa246/before-world.json) y [después](build/qa246/after-world.json) a 800 × 450. Se descartaron los cuatro primeros fotogramas y el último sin intervalo posterior con android_frame_times.py.

| Mediana | [1.0.205, 73 intervalos](build/qa246/before.json) | [1.0.206, 76 intervalos](build/qa246/after.json) | Reducción observada |
| --- | ---: | ---: | ---: |
| Interfaz y efectos finales | 50,27 ms | 40,80 ms | 18,8 % |
| Fotograma completo | 148,35 ms | 124,07 ms | 16,4 % |

La referencia coincidió con trabajo de compilación y la segunda medición tuvo menos carga de fondo. También varían los actores visibles. No se puede atribuir toda la diferencia al cambio de dibujo. El nuevo intervalo mediano equivale a unos 8,1 FPS. Las sombras siguen ocupando 50,79 ms de mediana. Se conservan los registros [anterior](build/qa246/before.log) y [actual](build/qa246/after.log).

## Combate

La [prueba de pulsación mantenida](build/qa246/combo1.json) pasó con un solo toque, cero entradas en espera y los cuatro pasos sincronizados. Hubo cuatro ataques enviados, dos paquetes de daño al objetivo y una muerte. La reconexión conservó el equipo y no repitió ataques. [Tiempos](build/qa246/combo1.log) y [captura del resultado](build/qa246/combo1.png).

La [segunda pulsación mantenida](build/qa246/combo3.json) repitió los cuatro pasos, cuatro ataques y reconexión. Las dos pruebas con toques separados fallaron. En la [primera](build/qa246/combo2.json) hubo cuatro contactos de animación, tres ataques enviados, dos paquetes de daño y una muerte. El objetivo dejó de estar seleccionado antes del último contacto. La [segunda](build/qa246/combo4.json) perdió la primera ventana al saltar de 6,24 a 405,84 ms de animación. El [registro de dibujo](build/qa246/combo4-frames.log) mide 109,52 ms en la etapa de marcadores y comprobaciones de prueba, antes de la interfaz. Se conservan los [tiempos de las visitas](build/qa246/combat-times.json).

La limpieza del acceso temporal y las cuentas quedó confirmada en los cuatro intentos. El avance del port completo se mantiene en **61 %**, sin cambio respecto al hito 245. El botón mantenido superó dos pruebas y la modalidad por toques sigue pendiente.
