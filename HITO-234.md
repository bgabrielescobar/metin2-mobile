# Hito 234 · Llamada del relámpago

Android 1.0.194 incorpora Llamada del relámpago (107) a la segunda doctrina del Chamán. El efecto aparece en la posición del objetivo y permanece allí aunque el enemigo se mueva.

## Combate

La tabla de PC fija un alcance base de 1500 unidades, un radio de 400, hasta 15 objetivos, una recarga de 15 segundos y un coste de 50 + 150 × potencia de habilidad. El cliente envía el movimiento, el apuntado y una solicitud de uso. La rama SKILL_BYEURAK del servidor calcula el daño y el posible desmayo. El cliente observa los avisos de daño durante la habilidad sin atribuirse su autoría.

## Imagen y sonido

Los dos modelos comparten la animación byeorak de 1,666667 segundos con Rugido del Dragón. El evento de tipo 10 fija el efecto en el centro del objetivo a los 0,326034 segundos en el grado inicial y a los 0,321979 segundos en los demás. Si el objetivo desaparece o se reutiliza su identificador, se conservan las coordenadas recibidas.

Las 47 capas de partículas de los cuatro grados se distribuyen en siete pistas a 60 fotogramas por segundo y usan 14 texturas. El máximo medido fue de 115 partículas en una pasada. Los ocho guiones MSS conservan los tiempos de sonido propios de cada modelo y grado.

## Pruebas

- En herramientas, ejecutar python -m unittest tests_lightning_call tests_dragon_roar tests_dragon_shot tests_class_skill_audio tests_poison_arrow tests_arrow_impact.
- En Windows, ejecutar m2_offensive_client_test.exe --lightning-call para probar los cuatro grados, la selección obligatoria, el límite de alcance, la bonificación, el consumo de maná, el daño recibido y los dos órdenes de llegada del movimiento y el apuntado remotos.
- Falta comparar imagen, sonido y desmayo con un teléfono y el servidor real. La sacudida de cámara de los dos grados superiores sigue pendiente.

El catálogo alcanza 45 de 46 habilidades y 11 de 12 del Chamán. Queda Garra del relámpago. Esta cifra solo describe las habilidades.
