# Hito 122 · Prioridad del objetivo seleccionado

Si el giro asistido apunta al enemigo seleccionado, el ataque le da prioridad cuando sigue dentro del barrido de la espada al impactar. Si ese enemigo sale del barrido, el golpe puede alcanzar al enemigo válido más cercano. Los ataques dirigidos con el joystick también eligen al más cercano dentro del barrido.

El servidor sigue confirmando el daño.

La prueba de combos con el servidor local verificó el golpe asistido al objetivo más lejano, la selección por cercanía y la elección de otro enemigo cuando el seleccionado quedó fuera del barrido. También pasaron la prueba local de orientación, la prueba de combate y 421 pruebas de Python. Una quedó omitida. Se verificaron la versión, la firma, el SHA-256 y las bibliotecas ARM64 y x86-64 del APK. La prueba en el Samsung queda pendiente.

[APK de Android 1.0.22](entregas/Metin2-Base-Android.apk)
