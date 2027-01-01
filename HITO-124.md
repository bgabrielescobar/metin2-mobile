# Hito 124 · Aviso de ataque sin contacto

Con un enemigo seleccionado y confirmado, el panel muestra «Sin contacto» si el barrido de la espada queda vacío. El aviso se desvanece en 950 ms. Un ataque que encuentre un enemigo o un cambio de objetivo retira el aviso.

«Falló» y «Bloqueado» siguen indicando el resultado que envía el servidor. «Objetivo derrotado» tiene prioridad en el panel.

La prueba del HUD comprobó la duración, los intentos consecutivos, el cambio de objetivo y la prioridad del aviso de derrota. La prueba de combos verificó que un barrido vacío no envía un golpe. Pasaron 421 pruebas de Python y una quedó omitida. Se verificaron la versión, la firma, el SHA-256 y las bibliotecas ARM64 y x86-64 del APK. La prueba en el Samsung queda pendiente.

[APK de Android 1.0.24](entregas/Metin2-Base-Android.apk)
