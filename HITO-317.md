# Hito 317 · Cambio de canal y creación en el Samsung

[Galería de 14 capturas](entregas/Jade-1.0.272/canales.html) · [Resultados verificados](build/qa317/summary.json) · [Avance](AVANCE-PORT.md) **92 %** (+2).

Las pruebas se ejecutaron por Wi-Fi en el [Samsung SM-S731B](build/qa317/device.json) con la [APK 1.0.272 para 192.168.0.3](build/qa314/Metin2-Base-Android.apk). Se utilizaron cuentas temporales y datos de prueba separados de las partidas del usuario. Esta entrega amplía las herramientas y la cobertura en el teléfono. La APK se mantuvo sin cambios.

## Canal, selección y acceso al mundo · 4 de 4

En el [recorrido físico](build/qa317/channel.json) se eligieron ambos canales desde el inicio de sesión. Luego se usó el menú de partida para salir de cada canal y volver a autenticarse. Antes de cada entrada se comprobó que el campo de contraseña estuviera vacío, que el destino correspondiera al canal y que la cuenta conservara un solo personaje.

| Visita | Puerto de juego | Posición global en Yongan | Captura |
| --- | ---: | --- | --- |
| [CH1](build/qa317/channel-samples/visit-1.json) | 11011 | 459618, 953882 | [Cambiar al 2](build/qa317/channel-samples/menu-0.png) |
| [CH2](build/qa317/channel-samples/visit-2.json) | 11021 | 459618, 953882 | [Cambiar al 1](build/qa317/channel-samples/menu-1.png) |
| [CH1 de regreso](build/qa317/channel-samples/visit-3.json) | 11011 | 459618, 953882 | [Regreso](build/qa317/channel-samples/world-2.png) |

Las tres entradas conservaron el modelo y la posición. El número de dibujos aumentó entre muestras. La visita a CH2 duró 25,45 segundos de observación. Se cotejó la selección de servidor con [el acceso de PC](../client/assets/root/intrologin.py) y se contrastaron los puertos de transferencia con los tres núcleos de mapas de ambos canales. El recorrido jugable se limitó al mapa inicial. Quedan los otros núcleos en partida.

El error de lista de personajes del [hito 316](HITO-316.md) no se reprodujo. Windows ya tenía reglas activas para los ejecutables de prueba. No se modificó el firewall ni se pudo atribuir el fallo previo a una causa única.

## Creación, imperio y gestión de personajes · 4 de 4

El [ensayo ampliado](herramientas/creation_live_smoke.py) creó una [ninja](build/qa317/creation-1/result.json) y un [sura](build/qa317/creation-2/result.json) desde el formulario de Android en dos cuentas independientes. En cada prueba se recorrieron las ocho variantes de clase y sexo, se probó la cancelación y se descartó el nombre vacío. Se recorrieron los tres reinos y se confirmó Shinsoo. Se verificaron la entrada en el mundo, la animación y la reaparición del personaje al volver a entrar.

En la cuenta ya ocupada, se abrió el segundo espacio y se intentó cambiar el reino. Se mantuvo Shinsoo y al cancelar siguió habiendo un solo personaje. Se contrastaron los ocho modelos, los atributos de las cuatro clases y los mensajes de elección, creación y selección con los archivos de PC. Quedan partidas iniciadas en otros reinos, cuentas llenas y más variantes de creación.

## Verificación y cierre

El [comparador](herramientas/check_channel_creation.py) utiliza los informes de ambas clases, la huella de la APK, los datos del servidor y el cliente de PC. Los [78 ensayos locales](build/qa317/tests.log) pasaron. El [cierre](build/qa317/cleanup.log) confirmó cero cuentas, personajes e índices temporales. Se apagaron los dos canales de prueba y se restauró la configuración original.
