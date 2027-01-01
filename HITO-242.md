# Hito 242 · Diagnóstico del contacto en Android

[APK 1.0.202, código 304](build/qa242/1.0.202.apk). SHA-256 `599a15ad11fdfc01e18e46021ee1c341d48f92190404dc483b5cfbd55edeea54`. Se verificaron las firmas v2 y v3, el ZIP, el catálogo, los iconos y la coincidencia de las bibliotecas ARM64 y x86_64 con las compiladas localmente.

## Cambios

El cliente registra el paso del combo, tiempo de animación en milisegundos, multiplicador de velocidad, elegibilidad y resultado de cada actualización de un ataque de prueba. La etiqueta M2Strike se activa con los controles de prueba de mundo. Para consultarla durante la sesión, usar `adb -s emulator-5584 logcat -d -s M2Strike:I` y separar procesos si hay varias visitas. Un evento de contacto solo autoriza a evaluar el golpe. Para verificar daño hacen falta la respuesta del servidor y el cambio de vida del objetivo.

| Resultado | Significado |
| --- | --- |
| waiting | La animación continúa sin un nuevo contacto. |
| impact | La animación alcanzó una ventana de contacto válida. |
| next | Se inicia el siguiente paso del combo. |
| ineligible | Ya no se cumplen las condiciones para atacar. |
| clock | El reloj no es válido o retrocedió. |
| duration | Acabó la animación. |
| late | Se excedió la ventana de contacto. |

Se conservan las ventanas de contacto originales. Los personajes, el agua y los objetos transparentes reutilizan la lectura de estado de OpenGL del inicio de la escena 3D. Las vistas independientes mantienen su propia lectura. El estado se restaura antes de dibujar marcadores e interfaz.

## Pruebas

[427 pruebas de Python](build/qa242/python.log) superadas. El caso nativo de espada verifica el contacto a 390 ms y el rechazo a 393 ms para el primer golpe del guerrero. También comprueba la pérdida de elegibilidad, el fin de la animación y el retroceso del reloj.

Pasaron las [cuatro pruebas nativas x86_64](build/qa242/native-android.json) de combos, habilidades de apoyo y habilidades ofensivas. El compilador conserva tres avisos de inicialización de campos en OffensiveUi.inc y AmbushEffects.inc.

### Golpe individual

[Prueba completa](build/qa242/battle.json) en Android 14 x86_64 emulado a 800 × 450, GPU del equipo y servidor local. La tienda mostró los 26 iconos. Un toque produjo un ataque enviado y un paquete de daño al objetivo. La vida del enemigo bajó del 100 % al 10 %. Hubo cinco dibujos del ataque y se verificó la sincronización de cuerpo y arma. Al reconectar se conservaron los dos objetos equipados y se reiniciaron los contadores. Se retiraron las cuentas y el acceso temporal. [Datos del combate](build/qa242/battle-enemy.json) y [captura del daño](build/qa242/npc-combate-golpe.png).

El [registro de la visita](build/qa242/enemy.log) muestra el contacto a 242,48 ms de animación con multiplicador 1,42. El fin de duración llegó después del contacto. La [mediana de 142 intervalos](build/qa242/enemy.json) fue de 140,8 ms frente a [276,7 ms en la sesión anterior](build/qa241/enemy.json). Son dos visitas distintas en la misma configuración de prueba. La carga del equipo y los actores visibles pueden variar. Este resultado sigue lejos de 30 FPS y no mide el rendimiento de un teléfono ARM64.

### Segundo toque

La [prueba de combo](build/qa242/combo.json) aceptó un toque en espera y registró un ataque con daño, pero no enlazó el segundo movimiento. El [registro](build/qa242/combo.log) pasó de 467,13 a 683,20 ms de animación. El cliente de red acepta el siguiente movimiento desde 533,33 ms con 2 ms de tolerancia inicial hasta 652,56 ms. La animación pidió avanzar al segundo golpe cuando ese plazo ya había vencido.

Se actualizó la prueba para esperar a que el inventario esté abierto y confirmar de nuevo el enemigo más cercano después de equiparse. El programa auxiliar de toques se retira del mismo dispositivo en el que se instaló.
