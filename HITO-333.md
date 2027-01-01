# Hito 333 · Jade 1.0.287 · Misiones y atributos

**Avance estimado del port del 95 % al 96 %.** El área de progresión, atributos y misiones pasa de 3 a 4 por el contraste con el código de PC y tres recorridos completos en el Samsung SM-S731B. La puntuación cubre los flujos principales. Quedan variantes de misión por comprobar.

[Capturas del Samsung](build/qa333/galeria.html) · [APK instalada](entregas/Jade-1.0.287-LAN-PC/Metin2-Base-Android.apk) · [SHA-256](entregas/Jade-1.0.287-LAN-PC/Metin2-Base-Android.apk.sha256) · [Desglose](AVANCE-PORT.md)

## Cómo responder

- **Texto.** Toca el campo de la misión y escribe la respuesta. Al cerrar el teclado puedes revisarla. Solo se envía al tocar **Enviar respuesta**. El límite del protocolo es de 64 bytes en UTF-8. Algunas letras ocupan más de un byte.
- **Objetos.** Cuando el guion solicita un objeto, elige una de las cuatro filas por página y confirma la casilla. Si cambia el inventario o cambias de página, vuelve a elegir. La primera casilla visible se reserva porque PC usa el índice cero para cancelar. Mueve su objeto a otra casilla antes de iniciar la conversación. El servidor decide si lo acepta.
- **Cancelar.** La X permite abandonar la pregunta dentro del mapa. Al volver a abrirla el borrador queda vacío. El cliente bloquea los envíos repetidos y descarta respuestas de una página de diálogo anterior.

## Pruebas en el teléfono

Se usó el servidor local de pruebas con cuentas y posiciones temporales, conexión por USB y controles de Android. Se verificó el resultado de cada prueba antes de retirar sus datos.

| Prueba | Evidencia |
| --- | --- |
| [Yu-Hwan, NPC 20017](build/qa333a/reply/result.json) | En A3, el personaje eligió la lucha de entrenamiento. Al ocultar el teclado conservó los nueve bytes de «JadeProbe» sin enviar. Al confirmar se registró una sola respuesta. El NPC repitió el nombre y comunicó que el rival estaba desconectado. La segunda apertura empezó vacía y se canceló dentro del mundo. |
| [Diario](build/qa333a/journal/result.json) | En A1 había cuatro misiones activas. Se probaron tres filtros, se fijó una misión y se abrió su objetivo desde la pantalla de juego. Al volver, la misma misión siguió fijada. |
| [Atributos](build/qa333a/attributes/result.json) | Se aumentaron Vitalidad, Inteligencia, Fuerza y Destreza desde el teléfono. El intento adicional al llegar a 250 de Vitalidad conservó un punto. Un cliente de comprobación en PC volvió a entrar y leyó 250, 4, 7 y 4, con el punto disponible. |

Los tres informes confirman la retirada de las autorizaciones temporales y los personajes. La base aislada terminó con cero cuentas y cero personajes. Se retiraron ambos reenvíos USB, se detuvo el servidor temporal y se restauró la configuración previa.

## Contraste con PC y pruebas locales

La [comprobación reproducible](herramientas/quest_pc_check.py) contrasta el código de ambas plataformas. Ejecuta `python -B herramientas/quest_pc_check.py` desde el proyecto. [Resultado](build/qa333/pc-check.json).

- [Personaje de PC](../client/assets/root/uicharacter.py) y [navegación](../client/assets/root/uiquestnavigation.py). Coinciden las cuatro órdenes de atributo y el bit 31 que distingue los detalles de la misión.
- [Paquetes de PC](../client-src/src/UserInterface/Packet.h) y [recepción del diario](../client-src/src/UserInterface/PythonNetworkStreamPhaseGame.cpp). Coinciden los siete campos opcionales, seis identificadores de paquete y el límite del texto.
- [Selección de PC](../client/assets/root/uiselectitem.py) y [fundición](../server/share/locale/english/quest/guild_building_melt.quest). El índice interno cero tiene significado de cancelación. La prueba física de texto usa la [misión de la arena](../server/share/locale/english/quest/arena_manager.quest).

[Dos pruebas nativas de Windows](build/qa333/tests.log) y [tres pruebas del diario](build/qa333/journal-tests.log) aprobadas. El servidor simulado comprobó los bytes enviados, una selección válida, cambios del objeto, casillas inválidas, reenvíos y cancelación. **Falta probar la selección de objetos en el teléfono** durante una misión de fundición. Siguen pendientes otras rutas completas y diálogos especiales. El recorrido de Yu-Hwan cubrió la respuesta a un rival ausente, sin disputar un duelo.

## Instalación y red

Versión 1.0.287, código 389, ARM64 y x86-64, [firma de depuración v2 y v3](build/qa333x/package.log). Las [tres variantes](build/qa333x/comparison.json) comparten el mismo SHA-256 de bibliotecas, DEX y manifiesto, con 12.988 entradas comunes equivalentes en tamaño, CRC y compresión.

Se instaló la variante LAN con actualización en el Samsung y se comprobó el SHA-256 del paquete instalado. Apunta al PC actual en `192.168.0.6`. El servidor habitual quedó detenido con su configuración anterior `192.168.0.8`. También está disponible la [APK para esa dirección](entregas/Jade-1.0.287/Metin2-Base-Android.apk). Para jugar por Wi-Fi deben coincidir la dirección del PC, la anunciada por el servidor y la del cliente. Esta ronda usó USB y no validó una sesión directa por Wi-Fi.

Queda un punto en cada área de gráficos del entorno, chat y audio, PvP y guerras, y rendimiento, estabilidad y distribución.
