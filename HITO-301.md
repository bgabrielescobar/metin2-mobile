# Hito 301 · Dos canales LAN y pruebas de mundo

[APK 1.0.258, código 360](build/qa301/Metin2-Base-Android.apk) · [Firma](build/qa301/apk-verify.log) · [Instalación](build/qa301/installed.sha256) · [Resultados](build/qa301/summary.json)

## Cambio de canal

Con el servidor detenido, [Iniciar dos canales](../Iniciar%20dos%20canales.cmd) prepara los tres núcleos adicionales. El arranque habitual permanece en un solo canal. El selector se incluye al compilar con \`--second-channel\`. La dirección LAN de la APK es la del proyecto. Si el servidor solo ofrece el primer canal, usa el canal 1.

En el [acceso](build/qa301/channel-samples/login-0.png) se puede cambiar de canal antes de conectar. En el [menú de partida](build/qa301/channel-samples/menu-0.png), el botón inferior sale del mundo y selecciona el otro canal. El jugador vuelve a autenticarse. El cliente vacía la contraseña y consulta el acceso guardado para el destino. Se conserva la lista de puertos de mapas de cada canal y el puerto compartido 11991.

Se verificó en el emulador de 1 GB la secuencia 11011 → 11021 → 11011 con una cuenta temporal de un personaje. El ensayo usó tres núcleos temporales por canal. El nuevo lanzador se comprobó preparando dos veces las carpetas sin iniciar la base persistente. Quedan pendientes los recorridos por todos los núcleos y la prueba física.

## Estabilidad

En el [canal 2](build/qa301/channel-samples/visit-2.json) se tomaron 13 muestras en 180.39 segundos. La memoria proporcional del proceso estuvo entre 210.9 y 241.5 MiB. Los contadores avanzaron en 3033 paquetes y 10771 dibujados del personaje. [Entrada](build/qa301/channel-samples/visit-1.json) y [regreso](build/qa301/channel-samples/visit-3.json).

La versión 1.0.257 completó el intervalo de 20 minutos entre la [apertura del taller](build/qa301/soak/party-bench-smith.png) y la [cotización final](build/qa301/soak/party-bench-quote.png). La prueba integral falló al recibir el herrero común 20016 en lugar del joyero 20076. El verificador anterior no guardó las muestras parciales. Ahora comprueba la primera cotización y escribe las muestras durante la prueba. Falta repetir con el joyero correcto y realizar sesiones de varias horas.

## Controles y grupo en 1.0.257

- Se validaron la [cámara con la palanca activa](build/qa301/assisted/npc-touch-mover.png), el gesto de pinza, la parada al soltar, la cancelación al abrir un panel y la posición al reconectar.
- El ataque libre no registró daño. En el [modo asistido](build/qa301/assisted/npc-touch-combate.png) se mantuvo el dedo sobre la palanca centrada y se atacó con el segundo dedo. Se verificaron 3 ataques enviados, 2 paquetes de daño al objetivo y reentrada. Sigue pendiente la selección automática al atacar sin objetivo.
- El emulador y el cliente nativo completaron invitación, [chat de grupo](build/qa301/party/party-chat.png), disolución, reingreso y salida. El segundo participante fue el cliente de pruebas de PC.

[Verificador](build/qa301/check.py) · [542 pruebas de herramientas](build/qa301/regression.log) · [Seis pruebas nativas](build/qa301/ctest.log) · [Cierre del entorno temporal](build/qa301/cleanup.log)

[Avance estimado](AVANCE-PORT.md) **85 %** (+0). La rúbrica exige validar en teléfono físico y contrastar el alcance principal con PC para adjudicar el último punto de cada área.
