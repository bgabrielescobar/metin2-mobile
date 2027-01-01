# Hito 233 · Rugido del Dragón del Chamán

Android 1.0.193 incorpora Rugido del Dragón (93). El Chamán puede lanzarlo sin seleccionar enemigo. El servidor resuelve el daño de área y la probabilidad de fuego duradero.

## Combate

La habilidad ocupa el tercer espacio de la doctrina de dragón. Su recarga base es de 20 segundos y su coste es 50 + 160 × potencia de habilidad. La tabla de PC indica un radio de 500 y hasta 15 objetivos. Android envía el movimiento y una petición de uso con objetivo cero. El servidor rechaza los golpes individuales de PAERYONG. Los eventos de contacto del movimiento se conservan como referencias de tiempo.

## Presentación

Ambos modelos usan byeorak.gr2 durante 1,666667 s. Los ocho guiones paeryong de sonido llaman al mismo archivo de voz. Los efectos quedan en el punto de lanzamiento y comienzan a los 0,559611 s en los tres primeros grados y a los 0,555556 s en el último.

Las nueve texturas y las ocho pistas a 60 fotogramas por segundo representan las 60 capas de partículas de los cuatro grados. El último separa sus capas en tres pasadas para respetar el límite de 160 partículas por pasada. El pico medido entre las ocho pistas es de 116.

## Verificación

- Desde herramientas, ejecutar python -m unittest tests_dragon_roar tests_dragon_shot tests_class_skill_audio tests_poison_arrow tests_arrow_impact.
- En Windows, ejecutar m2_offensive_client_test.exe --dragon-roar para comprobar los cuatro grados, el rechazo de objetivos explícitos, el uso sin arma, el maná y la ausencia de golpes y proyectiles locales. También comprueba las dos áreas del Sura.
- En un teléfono con servidor real queda por comparar la presentación local y remota con PC, el alcance efectivo, el fuego duradero y el rendimiento en grupos. La sacudida de cámara de los dos grados superiores queda pendiente.

Con esta entrega hay 44 de 46 habilidades del catálogo en Android. Quedan Llamada del relámpago y Garra del relámpago. Este recuento solo mide la cobertura de habilidades.
