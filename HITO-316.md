# Hito 316 · Gremios, selección y controles en el Samsung

[Galería de 11 capturas](entregas/Jade-1.0.272/samsung.html) · [Resumen de las pruebas](build/qa316/summary.json) · [Avance del port](AVANCE-PORT.md) **90 %** (+3).

Se actualizó el [Samsung SM-S731B](build/qa316/device.json) a la [APK 1.0.272 para 192.168.0.3](build/qa314/Metin2-Base-Android.apk). Los cambios de este hito están en las herramientas de pruebas y el configurador de LAN. La conexión de la instalación habitual del proyecto sigue configurada en 192.168.0.8. La sesión de pruebas utilizó la red Wi-Fi y personajes temporales en una base de datos aislada.

## Tres áreas pasan de 3 a 4

Se aplica el mismo criterio de los 25 apartados. Cada punto requiere comprobar el flujo principal en el teléfono y contrastarlo con las fuentes de PC.

| Área | Prueba física y comparación |
| --- | --- |
| Grupos, gremios y mensajería | [Líder de gremio](build/qa316/guild-result.json). El Samsung cambió el rango de un miembro de 15 a 14 y de vuelta a 15. El cliente de PC recibió ambos eventos y el servidor guardó cada valor. Pasaron los mensajes de gremio y los gritos. Se suman las pruebas de invitado, grupo en ambos roles, amigos y privados del [hito 296](HITO-296.md). Se cotejaron los mensajes de gestión y sus campos con [PC](build/qa316/pc.json). |
| NPC, enemigos y selección | [Prueba de selección](build/qa316/touch.json). El teléfono seleccionó por contacto al [comerciante](build/qa316/npc-seleccion.png) y al [enemigo](build/qa316/npc-combo-golpe-1.png). Mostró sus nombres y recibió la confirmación del servidor. El comerciante ocultó la vida y cargó los 14 iconos de la tienda. El enemigo se desplazó y mostró su vida actualizada. Se verificó la deselección y el cierre de sesión. Se contrastaron selección, interacción y actualización de vida con PC. Quedan variantes del catálogo y puertas especiales de PC. |
| HUD, cámara y controles táctiles | [Prueba de gestos](build/qa316/touch.json). Giro y zoom simultáneos con la palanca, 20 mensajes de movimiento y dos de parada. Soltar la palanca y abrir el inventario detuvieron el desplazamiento. La posición final (477575, 953357) coincidió al volver a consultar el servidor. En ataque libre se comprobó la selección automática por contacto, tres ataques, dos paquetes de daño, una baja y la reentrada. Se cotejaron los [ocho campos de los indicadores y cuatro tipos de mensajes](build/qa316/controls_pc.json) con el cliente de PC. Faltan otros tamaños de pantalla y sesiones largas. |

[Verificador de gremio, selección, controles y canales](herramientas/check_social_channels.py) · [Comprobación de indicadores y acciones](build/qa316/controls_pc.py) · [73 pruebas de canales y mundo](build/qa316/regression.log) · [18 pruebas de controles, etiquetas y canales](build/qa316/input-tests.log). Las dos ejecuciones comparten las pruebas de canales.

## Cambio de canal pendiente

[Informe del intento](build/qa316/channel.json). Se arrancaron tres núcleos por canal. En CH1 se cargó Yongan y se comprobó que el personaje seguía dibujándose. Al pasar a CH2 la autenticación llegó a la fase de selección, pero falló la obtención de la lista de personajes con `CHANNEL_ROSTER`. No se acreditó el regreso a CH1. El área se mantiene en 3 de 4.

La conexión desde el Samsung a 192.168.0.3 por TCP 11021 agotó el tiempo de espera. La regla de Metin2 en Windows apuntaba a 192.168.0.7 y el configurador original omitía los puertos de CH2. La causa no está confirmada. No se cambió el firewall. El [nuevo lanzador opcional](../Activar%20LAN%20dos%20canales.cmd) permite configurar también 11021, 11022 y 11023 para la subred local en el perfil privado. El [configurador](../Activar-LAN.ps1) conserva la lista anterior en el modo normal. Se validaron la sintaxis y las dos listas de puertos sin aplicar la regla. El [programa de prueba](herramientas/channel_live_smoke.py) separa los informes por intento, comprueba la posición, el mapa y la clase, y guarda el código de respuesta si vuelve a fallar la selección.

## Cierre

Se retiraron los personajes y el auxiliar de gestos. Se comprobaron [cero cuentas, personajes e índices de prueba](build/qa316/cleanup.log), se apagaron ambos canales y se repuso el archivo del servidor temporal. En el Samsung se restauraron [30 segundos de espera de pantalla y el valor anterior de pantalla por USB](build/qa316/restored.json).
