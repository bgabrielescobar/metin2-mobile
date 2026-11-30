# Metin2 para Android · Hitos 151–200

Estos 50 hitos cubren el combate entre jugadores, la incorporación de recursos de PC y la carga del mundo en Android. El primer bloque avanzó en habilidades, animaciones y sonido. A partir del 177, el trabajo se concentró en memoria, preparación en segundo plano, transferencias a la GPU y recuperación gráfica.

## Hitos 151–176 · Clases, combate y recursos de PC

| Hito | Avance registrado |
| --- | --- |
| [151](HITO-151.md) | El Chamán de curación puede aprender Curación y lanzarla sobre sí mismo desde el panel o el HUD. El servidor resuelve la vida y la retirada de efectos negativos. |
| [152](HITO-152.md) | Selección de jugadores cercanos y lanzamiento de seis habilidades de apoyo sobre aliados del mismo reino con las reglas documentadas de alcance. |
| [153](HITO-153.md) | Se muestran armas y armaduras compatibles de otros jugadores y se actualizan cuando equipan o retiran piezas. |
| [154](HITO-154.md) | Se representan cuatro proyectiles de jugadores cercanos a partir de las trayectorias que retransmite el servidor. |
| [155](HITO-155.md) | Representación remota de Emboscada y Golpe de dedo con destello sincronizado al impacto de la animación. |
| [156](HITO-156.md) | Efectos remotos de Giro de espada, Pulso espiritual, Golpe y Tocón. |
| [157](HITO-157.md) | Sonidos remotos de las cuatro habilidades de área del Guerrero, con distancia y volumen de efectos. |
| [158](HITO-158.md) | Clips de PC de esas habilidades para ambos modelos del Guerrero, sincronizados con armadura, arma y sombra. |
| [159](HITO-159.md) | Preparación remota de Golpe de espada con clip, carga en la mano y pistas de sonido por modelo. |
| [160](HITO-160.md) | Primera cobertura sonora remota de ataques de Ninja, Sura y Chamán, usando muestras provisionales de Android. |
| [161](HITO-161.md) | Se muestran doce auras que el servidor informa en jugadores cercanos. Los anillos de este hito usaban la presentación de Android. |
| [162](HITO-162.md) | Destello breve sobre quien recibe cada mejora, con temporización independiente por efecto. |
| [163](HITO-163.md) | Gestos y destellos provisionales para los seis lanzamientos de apoyo del Chamán. |
| [164](HITO-164.md) | Índices originales por clase y grado para las once habilidades ofensivas implementadas. |
| [165](HITO-165.md) | Índices originales por clase y grado para catorce movimientos de mejoras y apoyo. |
| [166](HITO-166.md) | Clips y sonido de PC de Aura de espada, Berserk y Cuerpo fuerte para guerreros cercanos. |
| [167](HITO-167.md) | Muestras y tiempos de PC para diez mejoras de Ninja, Sura y Chamán, en el personaje propio y en jugadores cercanos. |
| [168](HITO-168.md) | Muestras de PC para el golpe o lanzamiento de seis ataques de Ninja, Sura y Chamán. |
| [169](HITO-169.md) | Pistas de preparación de PC para esos seis ataques, respetando los tiempos de la habilidad. |
| [170](HITO-170.md) | Destello al terminar el vuelo de cuatro proyectiles si el punto final queda visible. |
| [171](HITO-171.md) | WAV de llegada de PC para Golpe oscuro, Talismán volador y Tiro relámpago. |
| [172](HITO-172.md) | El proyectil sigue visualmente al objetivo en movimiento y conserva el último punto válido cuando pierde el seguimiento. |
| [173](HITO-173.md) | Los proyectiles parten de la mano correspondiente y mantienen fijo el punto de salida tras el lanzamiento. |
| [174](HITO-174.md) | Cuatro estelas diferenciadas creadas para Android durante esa etapa. |
| [175](HITO-175.md) | Representación provisional de ataques básicos cuerpo a cuerpo de jugadores cercanos a partir de los movimientos de red. |
| [176](HITO-176.md) | Iconos y orden de PC para cinco habilidades de Sura. Se retiraron gestos, estelas y auras provisionales de esas cinco habilidades. |

La paridad visual quedó abierta en varios hitos. Por ejemplo, el 176 documentó el retiro de efectos provisionales del Sura y dejó pendientes los clips y efectos de PC correspondientes en ese punto del historial. Algunos avances anteriores tienen pruebas de protocolo registradas. La comparación visual con PC y Samsung se documenta aparte en cada hito.

## Hitos 177–182 · Modelos y memoria

| Hito | Avance registrado |
| --- | --- |
| [177](HITO-177.md) | Preparación asíncrona de modelos, cupo de dos trabajos simultáneos, transferencias por bloques y descarte de caché. Diagnósticos en segundo plano y verificación de la firma antes de reemplazar el APK. |
| [178](HITO-178.md) | El arma equipada se prepara en segundo plano y comparte el presupuesto de carga con otros modelos. |
| [179](HITO-179.md) | Preparación de armadura, texturas y poses en segundo plano, con cancelación al cambiar de apariencia. |
| [180](HITO-180.md) | La armadura reparte geometría, texturas y poses entre fotogramas, con un tope de 2 MiB por turno de transferencia. |
| [181](HITO-181.md) | Se liberan datos de CPU al transferirlos y se recupera la última armadura publicada tras recrear el contexto gráfico. |
| [182](HITO-182.md) | El cuerpo base, las pistas de combate y las sujeciones del arma se preparan y se publican antes de confirmar al servidor la entrada al mundo. |

## Hitos 183–200 · Mundo, celdas y recuperación

| Hito | Avance registrado |
| --- | --- |
| [183](HITO-183.md) | Preparación inicial de hasta nueve celdas de terreno en segundo plano, con altura, atributos y minimapas. |
| [184](HITO-184.md) | Subida de una celda por fotograma y publicación de la ventana completa dentro del presupuesto de GPU. |
| [185](HITO-185.md) | Instalación del mapa por etapas después de subir las celdas. |
| [186](HITO-186.md) | Preparación de edificios, texturas compartidas e índice de colisiones en segundo plano. |
| [187](HITO-187.md) | Preparación de árboles y colisiones, con niveles de detalle, tablas de hojas y pesos de viento. |
| [188](HITO-188.md) | Carga por etapas de las 30 imágenes de la animación de agua y de las mallas de sus celdas. |
| [189](HITO-189.md) | Lectura en segundo plano de sombras fijas, luces del escenario y tintes de actores. |
| [190](HITO-190.md) | Precarga de celdas vecinas con agua, sombras y tintes según la posición y el rumbo. |
| [191](HITO-191.md) | Subida anticipada de terreno, agua y sombra fija de una celda vecina por turno. |
| [192](HITO-192.md) | Activación conjunta de terreno, navegación, agua, sombras y tintes al cruzar de celda. |
| [193](HITO-193.md) | Reutilización del atlas validado y la configuración del mapa entre carga inicial y cruces. |
| [194](HITO-194.md) | Predicción del primer cruce siguiendo los giros de la ruta activa o el rumbo del joystick. |
| [195](HITO-195.md) | Materiales del terreno en lotes de hasta ocho capas y 2 MiB, con generación de mipmaps en un turno aparte. |
| [196](HITO-196.md) | NPC y monstruos requeridos al entrar se preparan uno por uno y suben sus mallas, texturas y poses por bloques. |
| [197](HITO-197.md) | Validación en segundo plano de catálogos de habitantes y botín, incluidos nombres, niveles y esferas de defensa. |
| [198](HITO-198.md) | Preparación de cielo y configuración de sombras dinámicas en segundo plano, con la subida del cielo en tres turnos. |
| [199](HITO-199.md) | Recuperación de NPC y monstruos por bloques al recrear el contexto gráfico de una sesión activa. |
| [200](HITO-200.md) | Reconstrucción escalonada del mapa al recrear el contexto gráfico. Conserva la ventana, la posición del personaje y los catálogos activos. |

Al cierre del hito 200, la última entrega firmada documentada era la 1.0.136. La versión 1.0.160 estaba publicada como código y su APK y validación en Samsung quedaban pendientes.
