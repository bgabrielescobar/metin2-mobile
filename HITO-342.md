# Hito 342 · Jade 1.0.299 · Sonido de combate y memoria al entrar

[APK de la red local](entregas/Jade-1.0.299-LAN-PC/Metin2-Base-Android.apk) · [Simulador de sonido estéreo](build/qa342/estereo.html) · [Memoria de acceso](build/qa342/memory.json) · [Avance general](AVANCE-PORT.md)

## Controles y sonido

Los efectos de otros jugadores suenan a la izquierda o a la derecha según la posición del personaje y la orientación de la cámara. Al pasar por el centro, ambos canales se equilibran. Los sonidos propios y los avisos privados permanecen centrados. Se mantiene la distancia máxima de 1.800 unidades para las habilidades y los pasos de arquero que ya tenían audio. El impacto del Espíritu de la Llama conserva su alcance de 2.200 unidades.

[NearbyMix](plataformas/android/NearbyMix.h) proyecta la posición sobre el eje horizontal de la cámara. [NearbyBalance](plataformas/android/java/dev/metin2local/portable/NearbyBalance.java) conserva el nivel del oído más cercano y deja al menos el 25 % de ese nivel en el otro canal. Dos personajes que producen el mismo efecto desde lados opuestos pueden sonar a la vez. El máximo sigue siendo de ocho reproducciones simultáneas, con prioridad para los efectos propios.

En **Ajustes → Efectos**, bajar a cero libera las muestras. Subir el volumen dentro de la partida vuelve a cargarlas. **Música** conserva su propio nivel. El [administrador de audio](plataformas/android/java/dev/metin2local/portable/GameAudio.java) prepara las muestras al seleccionar personaje, en lotes de hasta seis con un máximo de doce decodificaciones pendientes. La carga se suspende al salir de primer plano. Las solicitudes muy tempranas se limitan a ocho y caducan en 120 ms para evitar que suenen tarde.

## Memoria de la pantalla de acceso

La mediana de memoria PSS bajó **9,96 MiB (6,86 %)** en la pantalla de acceso. Android reparte en esta métrica el coste de las páginas de memoria compartida entre los procesos que las usan.

| Cliente | Lecturas de PSS en KiB | Mediana en KiB |
| --- | --- | ---: |
| [1.0.298](build/qa342/login-old.json) | 149.097, 148.765 y 148.458 | 148.765 |
| [1.0.299](build/qa342/login-new.json) | 138.796, 138.561 y 138.185 | 138.561 |

Se usó el mismo emulador Android 14 x86-64 con SwiftShader a 1280 × 720. Tras detener la aplicación y arrancarla de nuevo, se esperaron 18 segundos y se tomaron tres lecturas de dumpsys meminfo en la página 2. Se informa la mediana por versión. Es una muestra breve de un arranque por versión. No mide la memoria después de entrar en el mundo.

[Los 199 efectos mono](build/qa342/assets.json) suman 15.185.162 bytes en la APK. Todos conservan sus hashes y su almacenamiento sin compresión. El tamaño de los archivos difiere de la memoria que Android utiliza durante la reproducción.

## Verificación

- La [instrumentación de Android](herramientas/android_qa/audio/AudioProbe.java) ejecutó la clase de sonido de la APK instalada. El [resultado](build/qa342/instrument.log) confirmó la ausencia de efectos precargados al acceder, la pausa sin carga en segundo plano, 199 muestras listas, el aviso privado y dos instancias simultáneas del mismo sonido en lados opuestos. Tras silenciar los efectos se liberó el reproductor y al reactivarlos se cargaron otra vez las 199 muestras. Se retiró la APK de prueba separada.
- [El simulador](build/qa342/estereo.html) permite mover una fuente o girar la cámara para comprobar los niveles calculados. Es una visualización silenciosa.
- El [portal de Bahía Arena Negra](build/qa342/portal.json) pasó una vez con la 1.0.298 y otra con la [1.0.299](build/android-qa342c-route-301-10101.png), ambas con SwiftShader. En la nueva versión se observaron 30,16 FPS de media y un intervalo máximo de 64,18 ms durante 22,12 segundos con la cámara quieta. Después se completaron los dos giros. El [registro de Android](build/qa342/world-audio.log) muestra la carga de 199 efectos sin errores, unos ocho segundos después de iniciarla. Los efectos aún no disponibles durante la carga pueden omitirse si superan la espera de 120 ms. El primer intento con la 1.0.299 se interrumpió al crear el personaje temporal antes de entrar en el juego. Se confirmó la limpieza y se repitió con éxito tras ampliar la espera del servidor. El PC estaba compilando durante la muestra de referencia, por lo que la diferencia de FPS no se puede atribuir al parche. Los cierres de SwiftShader de versiones anteriores no se reprodujeron esta vez. Su causa continúa pendiente.

- [Nueve pruebas nativas](build/qa342/ctest.log) y [293 de herramientas](build/qa342/suite-final.log) aprobadas. La [prueba de orientación](plataformas/android/tests/nearby_mix_test.cpp) recorre 360 orientaciones y 80 distancias. La [prueba de balance de Java](build/qa342/balance.log) cubre 301 posiciones y la separación entre canales.
- El [contraste con PC](build/qa342/audio-pc.json) comprueba canales, rutas de audio, volumen, aviso privado y espera del grito.
- Las dos APK de depuración tienen versión interna 401, firmas v2 y v3 y [13.008 entradas comunes](build/qa342/comparison.json). Se conserva la LAN en 192.168.0.6. El servidor habitual quedó detenido, se cerró el contenedor de pruebas y se retiró el emulador temporal.

**Avance total estimado del port · 96 % (+0).** La prueba del emulador se ejecutó sin salida física de sonido. Falta escuchar el resultado en el Samsung, contrastar el entorno gráfico y los efectos, comprobar el marcador de guerras y completar la estabilidad prolongada.
