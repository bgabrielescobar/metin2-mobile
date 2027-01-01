# Hito 229 · Partículas de Disparo repetido en vuelo

Android 1.0.189 muestra las partículas de cada flecha de Disparo repetido, tanto al lanzar la habilidad como al observar a otro Ninja. Las partículas adheridas siguen la flecha y las demás conservan la posición y la orientación que tenían al emitirse.

La conversión sigue AttachFile en los cuatro MSF del cliente de PC. Las variantes contienen 6, 6, 8 y 8 capas y comparten siete texturas DDS. Cada variante genera dos pistas a 60 Hz según AttachEnable. La animación de dos texturas alterna a partir de un fotograma inicial aleatorio. El modelo pc2 sigue usando la variante base en los cuatro grados, como en el hito 228.

La comprobación local cubrió 16 pruebas de Python, 10 de CTest sobre arco e impacto y la lectura de las ocho pistas y las siete texturas con los decodificadores del cliente. Se regeneraron las referencias de poses del arco con los conversores recompilados. Solo cambiaron las huellas de los archivos fuente de LocalPose.

Quedan pendientes los efectos de preparación y la comparación en el teléfono. Conviene revisar los dos modelos, los cuatro grados y un objetivo en movimiento, tanto desde el Ninja como desde un segundo cliente.
