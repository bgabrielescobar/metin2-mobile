# Hito 156 · Efectos de área de otros guerreros

Android reproduce los efectos de **Giro de espada**, **Pulso espiritual**, **Golpe** y **Tocón** cuando los lanza otro guerrero visible y cercano. Usa las secuencias visuales ya incluidas en el cliente, con el origen y la dirección que envía el servidor. Cada efecto comienza a contar su tiempo al recibir el movimiento de habilidad. Las cifras de daño y la vida siguen dependiendo de la respuesta del servidor.

La prueba de protocolo verifica los cuatro movimientos, conserva origen y dirección durante la espera e interrumpe la presentación al desplazarse, morir o enviar otro movimiento de habilidad. Queda pendiente la prueba visual con dos jugadores en el Samsung. La animación completa y el sonido del guerrero remoto quedan para otro hito.

[APK de Android 1.0.56](entregas/Metin2-Base-Android.apk)
