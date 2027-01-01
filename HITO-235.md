# Hito 235 · Garra del relámpago

Android 1.0.195 incorpora Garra del relámpago (108) del Chamán. Los saltos entre enemigos siguen los avisos del servidor. Con esta habilidad el catálogo móvil alcanza 46 de 46.

## Cobertura del catálogo

| Clase | Primera doctrina | Segunda doctrina | Total |
| --- | ---: | ---: | ---: |
| Guerrero | 5 | 5 | 10 |
| Ninja | 5 | 5 | 10 |
| Sura | 6 | 8 | 14 |
| Chamán | 6 | 6 | 12 |

El recuento abarca 28 habilidades ofensivas y 18 de apoyo o uso propio. Las 46 tienen identificadores únicos y una asignación de movimiento para cada grado. El recuento no mide la finalización del port ni garantiza paridad visual con PC.

## Combate y sincronización

La habilidad 108 ocupa el espacio de movimiento 18. El alcance base es de 2500 unidades, la recarga es de 10 segundos y el maná cuesta 40 + 180 × potencia de habilidad. El cliente envía el movimiento, el apuntado y el uso. Al llegar a 1,087591 segundos comprueba el objetivo, el alcance y el consumo de maná para enviar un solo disparo.

El servidor decide el daño, la cantidad de saltos según el nivel y el siguiente enemigo. Cada aviso GC_CREATE_FLY de tipo 14 enlaza al objetivo anterior con el siguiente. El cliente conserva la posición de salida y la generación del destinatario para evitar seguir a otro actor que reutilice su identificador. Los saltos usan la variante básica de pokroe.msf, como en el registro del cliente de PC.

## Recursos y pruebas

Los dos modelos usan shoot.gr2 y la pista de equip_right compartida con Disparo del Dragón. La preparación empieza a los 0,310219 segundos. El proyectil viaja en línea recta a 3000 unidades por segundo. Hay 31 archivos de textura, 23 pistas de partículas y ocho guiones de audio para los cuatro grados.

- Desde herramientas, ejecutar python -m unittest tests_lightning_claw tests_lightning_call tests_dragon_roar tests_dragon_shot tests_class_skill_audio tests_poison_arrow tests_arrow_impact.
- En Windows, ejecutar m2_offensive_client_test.exe --lightning-claw para probar cancelación, pérdida de alcance, orden de apuntado y movimiento, disparo único, saltos y rechazo de avisos sin actores válidos.
- Ejecutar m2_offensive_client_test.exe sin opciones para la batería completa de combate ofensivo.

## Pendiente en dispositivo

Comparar el momento de salida, las posiciones y el sonido de los saltos con PC en una sesión real. La altura inicial de los saltos usa una aproximación de 80 unidades sobre el terreno. Las partículas de preparación se dibujan con la mano durante la animación, incluidas las capas que PC deja atrás. Validar también el rendimiento con varios chamanes simultáneos.
