# Hito 129 · Acercamiento a objetivos en movimiento

**Acercarse** actualiza la ruta cuando el enemigo o Metin se desplaza al menos 1,2 m desde la última posición usada para trazarla. El cliente espera medio segundo entre intentos mientras la ruta sigue activa. Al terminar una ruta fuera de alcance, busca una nueva desde la posición que ya alcanzaste.

El acercamiento dura hasta 10 segundos desde que empieza. Se detiene al quedar a alcance de espada o al perder el objetivo. Puedes interrumpirlo con **Detener** o el joystick y sigues controlando cuándo atacar.

La prueba local verificó el umbral de desplazamiento, el intervalo entre cálculos, la conservación de una ruta activa si falla el recálculo, la llegada y el límite total. Pasaron 421 pruebas de Python y una quedó omitida. Se verificaron la versión, la firma, el SHA-256 y las bibliotecas ARM64 y x86-64 del APK. La prueba en el Samsung queda pendiente.

[APK de Android 1.0.29](entregas/Metin2-Base-Android.apk)
