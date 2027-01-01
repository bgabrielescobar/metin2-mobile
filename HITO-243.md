# Hito 243 · Transición entre golpes en Android

[APK 1.0.203, código 305](build/qa243/1.0.203.apk) para ARM64 y x86_64. SHA-256 `4fec79f30020b94a16f03d6e78cd740b39e60ff0979d14a38c0a1b5191eabd8a`. Se verificaron las firmas v2 y v3, el ZIP, las bibliotecas, el catálogo de objetos y el paquete de iconos.

## Cambio

El primer paso del combo del guerrero puede admitir el siguiente movimiento en un intervalo de unos 85 ms de reloj real a velocidad 1,42. La [prueba anterior](HITO-242.md) se saltó el intervalo completo entre dos actualizaciones. Ahora, después del dibujo 3D y antes de los controles, el cliente vuelve a comprobar si corresponde avanzar al siguiente paso. Solo lo hace si ya hay un toque aceptado y todos los contactos del paso anterior se resolvieron. La decisión final sigue pasando por los controles habituales de elegibilidad y tiempo del cliente de red.

Se mantienen las ventanas de contacto, el tiempo de recuperación y los requisitos del servidor. El registro M2Strike distingue la solicitud de continuar (next) de un rechazo del siguiente movimiento (motion_rejected).

## Validación

Pasaron [429 pruebas de Python](build/qa243/python.log) y [cuatro pruebas nativas x86_64](build/qa243/native-android.json). El caso nuevo recorre el salto de tiempo observado entre los fotogramas y verifica que no se adelante el paso sin entrada pendiente, antes del momento permitido o entre los dos contactos de las dagas.

### Primer intento en Android 14 x86_64 a 800 × 450

La [prueba de combo](build/qa243/combo.json) aceptó tres toques en espera. El primer enlace se produjo a los 589,09 ms. Se dibujaron los cuatro movimientos con el arma sincronizada. Se enviaron cuatro movimientos y tres ataques. El servidor notificó dos paquetes de daño al objetivo y una muerte. El cuarto movimiento pasó de 631,54 a 909,15 ms de animación y quedó fuera del intervalo de contacto de 659,32 a 859,32 ms. El resultado fue COMBO_LINKED_DAMAGE_NOT_OBSERVED porque la prueba exige tantos ataques como movimientos. [Registro del intento](build/qa243/combo.log).

Se retiraron ambas cuentas temporales y el acceso de pruebas. Los datos de daño y de animación son independientes. Un movimiento reproducido no confirma que el servidor haya aplicado daño.

### Repetición

La [segunda sesión](build/qa243/combo2.json) produjo tres movimientos sincronizados, dos ataques enviados, dos paquetes de daño al objetivo y una muerte. El [registro](build/qa243/combo2.log) muestra que el tercer movimiento pasó de 125,07 a 429,65 ms y perdió su ventana de 180,51 a 380,51 ms. Se confirmó la limpieza de ambas cuentas, del acceso temporal y del programa de toques.

En ambas sesiones funcionó el enlace que fallaba en el hito 242. Ninguna completó la prueba de combo. Falta comprobar el contacto con mayor frecuencia en dispositivos lentos sin duplicar el avance de posición, sin dar por válido un ataque fuera de plazo y sin suponer que sigue vivo el objetivo. Queda pendiente medir en un dispositivo ARM64 físico. Las pruebas se realizaron con el emulador del proyecto en `build/qa-sdk`, GPU del equipo y Vulkan desactivado.

### Acceso

En la APK 1.0.203 a 1280 × 720 pasaron la [prueba de arranque, controles, Atrás y reanudación](build/qa243/smoke.json) y la [medición del teclado](build/qa243/pan.json). El panel y el teclado quedaron separados por 56 píxeles en la [captura](build/qa243/teclado.png).
