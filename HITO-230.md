# Hito 230 · Lluvia de flechas del Ninja

Android 1.0.190 incorpora Lluvia de flechas (47) a la doctrina de arco. El Ninja dispara una sola vez a los 1,45 segundos. El objetivo seleccionado ocupa la primera posición del abanico y los demás se eligen por cercanía entre los enemigos visibles.

## Mecánica y presentación

La tabla de PC indica 2500 unidades de alcance base, 18 segundos de recarga y ocho impactos máximos. El número de flechas se calcula según el nivel aprendido, con un mínimo de dos y un tope de ocho. El semiángulo pasa de 40 grados a 20 durante las primeras 1000 unidades. Las posiciones sin enemigo reciben flechas sin destinatario.

Android conserva los objetivos desde el inicio de la animación. Al soltar la descarga verifica identidad, estado y alcance antes de enviar el apuntado y el disparo juntos. Así una cancelación no deja objetivos adicionales en la cola del servidor. El servidor resuelve consumo de flechas y daño.

Ambos modelos usan gwangyeok, con la salida desde equip_right y la variante de vuelo e impacto de cada grado. Se admiten los objetivos adicionales de jugadores remotos antes o después del inicio de la animación.

## Comprobación

- En Windows, ejecutar build/windows/compartido/Release/m2_offensive_client_test.exe --arrow-shower tras compilar el objetivo. El servidor simulado comprueba los paquetes, los objetivos del abanico, los dos órdenes de recepción, las posiciones vacías, la cancelación y la pérdida de alcance.
- En herramientas, ejecutar python -m unittest tests_arrow_impact. Incluye los ocho MSA del lanzamiento, las pistas de vuelo y las texturas.
- Queda pendiente probar en un teléfono con el servidor real y comparar los efectos de preparación con PC. No se incorporaron los dos eventos MSE previos a la salida.
