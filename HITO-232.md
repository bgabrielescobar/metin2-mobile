# Hito 232 · Disparo del Dragón del Chamán

Android 1.0.192 incorpora Disparo del Dragón (92) a la doctrina de dragón. El Chamán prepara el efecto en la mano derecha y lanza una, dos o tres cabezas según el grado. Dos zonas de contacto sucesivas permiten alcanzar hasta diez enemigos diferentes.

## Mecánica

Los ocho movimientos yongpa de los dos modelos usan shoot.gr2. El efecto de preparación empieza a los 0,441606 s y el vuelo a los 1,069343 s. La recarga base es de ocho segundos. El coste de maná es 50 + 160 × potencia de habilidad. El cliente de PC omite el acercamiento cuando el alcance de selección es cero. Las zonas de contacto conservan sus dimensiones independientemente de la bonificación de alcance.

El cliente espera el consumo de maná y envía el apuntado y el disparo una vez. El servidor procesa por separado los golpes de la habilidad y calcula el daño y la posibilidad de fuego duradero. Las zonas usan un radio de 200 y una altura de 150. La primera aparece a los 1,193431 s y a 200 unidades hacia delante. La segunda aparece a los 1,445256 s y a 600 unidades. Cada zona admite cinco enemigos. El cliente descarta los repetidos entre ambas. La animación termina a los 1,5 s, por lo que conviene comprobar la segunda zona también en dispositivos con pocos fotogramas por segundo.

## Recursos y comprobaciones

Se empaquetan dos pistas de mano, dos mallas, cinco texturas y ocho pistas de partículas. Las curvas de transparencia de gatein con valores negativos se recortan en el cruce por cero. El vuelo conserva la dirección de lanzamiento y, para los grados superiores, el movimiento sinusoidal de las cabezas. Las trayectorias y tintes se basan en los archivos MSF y MSE. Los sonidos se leen de los ocho archivos MSS.

- En herramientas, python -m unittest tests_dragon_shot tests_class_skill_audio tests_poison_arrow tests_arrow_impact comprueba recursos, transparencia y sonido.
- En Windows, m2_offensive_client_test.exe --dragon-shot prueba la cancelación, el lanzamiento y las dos tandas de contactos con un servidor simulado. Se incluyen los modos --poison-arrow y --arrow-shower para las regresiones del arco.
- Los decodificadores nativos aceptaron los 17 archivos de efectos.

Queda pendiente la comparación en un teléfono con el servidor real. La presentación remota se temporiza a partir de la animación. No se incorporaron el destello secundario noegem_boom, el efecto de contacto pokroe_c ni la sacudida de cámara de los grados superiores.
