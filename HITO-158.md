# Hito 158 · Animaciones de habilidades de otros guerreros

Android reutiliza los clips de PC ya incluidos en el APK para **Giro de espada**, **Pulso espiritual**, **Golpe** y **Tocón**. Se aplican al cuerpo y a la armadura visible de ambos modelos del Guerrero. El arma usa el fotograma correspondiente de la mano y el pase de sombras usa el mismo tiempo de animación que el modelo.

El movimiento de habilidad recibido del servidor inicia la animación, los efectos visuales y el audio. Durante el lanzamiento se conserva su orientación. Las poses de combate se cargan dentro del presupuesto de equipo remoto. Si no caben o falta un clip, el actor conserva las animaciones de movimiento. La prueba reconstruyó las cuatro habilidades con las 16 mallas de guerrero incluidas en el APK y verificó la coincidencia de los fotogramas de cuerpo y mano.

Queda pendiente la prueba audiovisual con dos jugadores en el Samsung.

[APK de Android 1.0.58](entregas/Metin2-Base-Android.apk)
