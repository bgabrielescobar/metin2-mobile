# Hito 198 · Carga del cielo por turnos

Android 1.0.158 construye las mallas del cielo y las nubes y lee la configuración de sombras dinámicas en el trabajo que prepara el mapa. Al entrar, el hilo gráfico prepara el programa y la geometría, sube la textura de nubes y genera sus mipmaps en tres turnos. El cielo se habilita y la niebla del mapa se publica al terminar el último turno. Se conservan las texturas, los colores, el movimiento de nubes y la configuración de sombras del port de PC.

Una entrada cancelada descarta la carga parcial del cielo. La recuperación de un mapa activo tras perder el contexto gráfico usa las mismas etapas de forma síncrona. La compilación y la prueba en Samsung quedan pendientes. La última entrega firmada documentada es la 1.0.136.
