# Hito 137 · Mantener pulsado para atacar

Con el Ninja, el Sura o el Chamán, mantén pulsado **Atacar** después del primer golpe para repetir el ataque básico. El intervalo se calcula con la velocidad de ataque del personaje.

La repetición termina al soltar el botón, cambiar de objetivo o arma, o si el siguiente intento queda bloqueado o fuera de alcance. Cada solicitud corresponde al objetivo seleccionado con el que empezó la pulsación. El servidor sigue confirmando el daño.

La prueba local verificó el intervalo, la liberación del control, el cambio de arma, la pérdida de alcance y la cancelación ante el rechazo del siguiente ataque. Pasaron las pruebas de combate y combos y 421 pruebas de Python. Una quedó omitida. Se verificaron la firma, el SHA-256 y las bibliotecas de ambas arquitecturas. La prueba en el Samsung queda pendiente.

[APK de Android 1.0.37](entregas/Metin2-Base-Android.apk)
