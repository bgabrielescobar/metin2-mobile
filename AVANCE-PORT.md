# Avance estimado del port de PC a Android

[Gremios de IA y mensajes](../GUIA-GREMIOS-IA.md) (sin cambio de porcentaje). [Jade 1.0.311](entregas/Jade-1.0.311-LAN-PC/Metin2-Base-Android.apk) añade la pestaña **Guerras** en Aventura (clasificación, plantilla rival, desafío) y el marcador de la partida, sobre los cambios de la 1.0.310. Protocolo en `compartido/src/WarClient.inc` e interfaz en `plataformas/android/WarUi.inc`. Partida completa probada con el cliente de protocolo; falta verla en un teléfono.

[Escuadrones con IA](../GUIA-ESCUADRONES-IA.md) (sin cambio de porcentaje). El servidor `game.exe` del 31 de diciembre envía grupos de 4 a 6 NPC contra los jugadores de otros imperios. `IsHostilePlayer` en `GameClient` permite devolverles el golpe y está incluido en la 1.0.308. En pruebas largas pueden atacar al personaje: usa `ACTIVO 0` en `server/share/conf/escuadrones.txt` si interfieren. Falta verlo en un teléfono.

[Hito 362](HITO-362.md) **99 %** (+0). Salida desde Ajustes verificada en Monte Trueno en el POCO con la 1.0.310.

[Hito 361](HITO-361.md) **99 %** (+0). Monte Trueno en el POCO. Doce giros verificados sin perder vida. La salida automática no confirmó la apertura de Ajustes.

[Hito 360](HITO-360.md) **99 %** (+0). Monte Trueno en POCO. La muerte bloqueó los giros. Medición descartada y monitor corregido.

[Hito 359](HITO-359.md) **99 %** (+1). Agua, luces, sombras y portal en el POCO M5 con la 1.0.310. [Comparativa física](build/qa359/review.html).

[Hitos 357 y 358](HITO-358.md) **98 %** (+0). Jade 1.0.310 en emulador Android 14. [Agua y portal frente a PC](build/qa358/review.html) y [30 minutos en A1](build/qa358c/town/estabilidad.html). Falta validación física.

[Hito 356](HITO-356.md) **98 %** (+1). Jade 1.0.308 en POCO M5. Audio de combate confirmado en duelo y [comparación de cámara y portales](build/qa356/review.html).

[Hito 355](HITO-355.md) **97 %** (+0). Instalación y arranque de Jade 1.0.307 en POCO M5. [Diez comparaciones PC y Android](build/qa355/comparacion.html) y diferencias en dos portales.

[Hito 354](HITO-354.md) **97 %** (+0). Jade 1.0.307 incluye dos voces alternativas del ninja. Se verificaron 115 celdas de terreno y se separaron los diagnósticos de estabilidad de Monte Trueno.

[Hito 353](HITO-353.md) **97 %** (+0). Comparación de recursos de 67 mapas y audio por software. Sesión interrumpida en Monte Trueno tras 19 muestras válidas. [Gráficas y capturas](build/qa353/informe.html).

[Hito 352](HITO-352.md) **97 %** (+1). El POCO M5 confirmó el duelo, el marcador de bandera y el tanteo en Gremio tras volver a A1. Dos regresos en Bahía y [30 minutos de estabilidad](build/qa352d/route-301-10101/estabilidad.html).

[Hito 351](HITO-351.md) **96 %** (+0). POCO M5 a 2408 × 1080. Monte Trueno dio 59,56 FPS con giros y Bahía Arena Negra entre 57,98 y 59,68 FPS. Ambos regresos pasaron, Bahía al segundo intento. [Gráficas](build/qa350/informe.html).

[Hito 350](HITO-350.md) **96 %** (+0). La 1.0.306 volvió a cargar en el POCO M5 tras un cierre por memoria en segundo plano. Falta confirmar el acceso al mundo y medir los dos mapas en el teléfono.

[Hito 349](HITO-349.md) **96 %** (+0). Jade 1.0.306 suaviza el reloj de movimiento y retira modelos sin uso. Superó 15 minutos en Monte Trueno a 2340 × 1080 con 180 giros, dos avisos de memoria y 59,64 FPS. El p95 de la pantalla fue de 30,96 ms. [Mediciones](build/qa349/informe.html).

[Hito 348](HITO-348.md) **96 %** (+0). Jade 1.0.305 dibuja el HUD de las dos rutas en un grupo en vez de 39. Pasaron cuatro regresos al mundo y veinte giros a 1080p en emulador. Persisten intervalos de unos 31 ms en el percentil 95. [Gráficas y capturas](build/qa348/informe.html).

[Hito 347](HITO-347.md) **96 %** (+0). Jade 1.0.304 suaviza la cámara y las animaciones. En el emulador se redujeron los pasos visuales largos un 42,6 %. La pantalla mantuvo intervalos p95 de unos 31 ms y bajó a 57–58 FPS. [Marcador y regreso a la aldea](HITO-344.md) comprobados en la 1.0.301. Se descartaron [dos métodos de sincronización](HITO-345.md) y la [variante adaptativa](HITO-346.md). Falta la prueba física.

[Hito 343](HITO-343.md) **96 %** (+0). Jade 1.0.300 redujo el tiempo de dos portales un 48 % y un 58 % en una pasada por versión en el emulador. Corregida una desconexión ante actualizaciones de posición grandes. Pasó el chat entre PC y Android. Queda revisar la variación entre fotogramas y validar el Samsung.

[Hito 342](HITO-342.md) **96 %** (+0). Sonido estéreo para habilidades cercanas, 199 efectos cargados por lotes y 9,96 MiB menos de PSS en una comparación de la pantalla de acceso. El emulador completó Bahía Arena Negra con SwiftShader. Falta escuchar los efectos en el teléfono.

[Hito 341](HITO-341.md) **96 %** (+0). Jade 1.0.298 reutiliza las matrices de edificios. Pasaron tres portales con la GPU del PC y las pruebas de profundidad y transparencias. La 1.0.296 también reproduce el cierre del emulador con SwiftShader en Bahía Arena Negra.

[Hito 340](HITO-340.md) **96 %** (+0). La 1.0.297 reutiliza la visibilidad de árboles y edificios. Tres portales verificados en Android, el de Bahía Arena Negra con la GPU del PC tras dos cierres del emulador con SwiftShader. LAN sincronizada con 192.168.0.6. Queda probar el teléfono.

[Hito 339](HITO-339.md) **96 %** (+0). Cinco portales verificados en el emulador, cuatro cielos de PC y 4 MiB menos en los árboles de Monte Trueno. Queda validar las escenas en el Samsung.

[Hito 338](HITO-338.md) **96 %** (+0). Victoria 100–0 por puntos en Android, 99 reapariciones y resultado en Gremio al regresar a A1. Falta validar el marcador en el teléfono físico.

[Hito 337](HITO-337.md) **96 %** (+0). Reaparición en aldea y base del gremio. En el emulador pasaron la defensa sostenida, el regreso a A1 y una victoria 10–0 con el marcador nuevo.

[Hito 336](HITO-336.md) **96 %** (+0). Marcador con metas y avisos de guerra, prueba simulada a 100 puntos y seis reanudaciones en dos resoluciones. Pendiente la partida completa en Android.

[Hito 335](HITO-335.md) **96 %** (+0). Desafío y revancha en el emulador y el Samsung. Contraste de duelos con PC y comprobación de ataques bloqueados tras revivir.

[Hito 334](HITO-334.md) **96 %** (+0). Gritos de ida y vuelta entre A1 y A3, chat local aislado y sonido de privados configurable. Queda confirmar la escucha en el Samsung.

[Hito 333](HITO-333.md) **96 %** (+1). Respuestas a Yu-Hwan, diario y atributos persistentes en el Samsung. Contraste con PC. Falta probar la selección de objetos en el teléfono.

[Hito 332](HITO-332.md) **95 %** (+1). Mascotas y oficios contrastados con PC. Siete pruebas en el Samsung con reingreso.

[Hito 331](HITO-331.md) **94 %** (+1). Ocho modelos verificados con equipo y combos a caballo en el Samsung. Corregido el contador del último golpe.

[Hito 330](HITO-330.md) **93 %** (+0). Dos horas simultáneas con dos emuladores tras una desconexión previa. 24 ciclos de menú por cliente. Un 25 % menos de llamadas de dibujo del panel en A1. Persisten los tirones.

[Hito 329](HITO-329.md) **93 %** (+0). Dos horas seguidas a 2280 × 1080 con 24 ciclos del menú en el emulador. Se redujo el trabajo del terreno. Persisten bajadas de fluidez.

[Hito 328](HITO-328.md) **93 %** (+1). Contacto lateral de la garra contrastado con PC y validado en el Samsung. Ronda de control con cinco clientes en el emulador.

[Hito 327](HITO-327.md) **92 %** (+0). Cuatro rondas con enemigos móviles y nueve habilidades en el Samsung. Pendiente la comparación visual de la garra remota con PC.

[Hito 326](HITO-326.md) **92 %** (+0). Cuatro rondas seguidas contra piedras Metin con cinco clientes, control de selección de objetivos y menos cambios de estado gráfico.

[Hito 325](HITO-325.md) **92 %** (+0). Corregido el inicio vacío del efecto de Garra del relámpago para otros jugadores. Comprobación de los cuatro grados con recursos de la APK.

[Hito 324](HITO-324.md) **92 %** (+0). Menos transferencias de vértices y corrección del límite del búfer de partículas en Android.

[Hito 323](HITO-323.md) **92 %** (+0). Vuelo, estela e impacto de las nueve habilidades en el emulador con cinco clientes y controles táctiles automatizados.

[Hito 322](HITO-322.md) **92 %** (+0). Pruebas por habilidad y detección de impactos y vuelos omitidos en pantalla.

[Hito 321](HITO-321.md) **92 %** (+0). Las estelas pasaron de un fotograma a cinco y trece en dos repeticiones con cinco jugadores en el emulador.

[Hito 320](HITO-320.md) **92 %** (+0). Cuatro proyectiles remotos simultáneos y un ataque táctil con daño de los cinco clientes.

[Hito 319](HITO-319.md) **92 %** (+0). Cinco apoyos, ocho jugadores remotos y comparación de cuatro sesiones en Android.

[Hito 318](HITO-318.md) **92 %** (+0). Combos montados y retirada del jinete remoto en Windows y Android. Pendiente la validación en el Samsung.

[Hito 317](HITO-317.md) **92 %** (+2). CH1 → CH2 → CH1, creación de ninja y sura y reino bloqueado en el segundo espacio del Samsung.

[Hito 316](HITO-316.md) **90 %** (+3). Liderazgo de gremio, selección de NPC y enemigos, cámara y controles simultáneos en el Samsung. CH2 pendiente.

[Hito 315](HITO-315.md) **87 %** (+0). Ocho doctrinas en Yongan, con aprendizaje y reingreso en el emulador.

[Hito 314](HITO-314.md) **87 %** (+0). Elección de las dos doctrinas de guerrero, aprendizaje y reingreso en el emulador.

[Hito 313](HITO-313.md) **87 %** (+0). Botón de ataque, indicadores y las tres pestañas de Personaje en dos resoluciones.

[Hito 312](HITO-312.md) **87 %** (+0). Jade Imperial en dos resoluciones del emulador y ataque mantenido verificado.

[Hito 311](HITO-311.md) **87 %** (+0). Pared, combos y 30 minutos en A1. Candidata pendiente de repetir las caídas y el consumo de memoria.

[Hito 310](HITO-310.md) **87 %** (+0). Gritos y media hora a 1080 × 2280 con cinco pausas superiores a 100 ms.

[Hito 309](HITO-309.md) **87 %** (+0). Chat de gremio de ida y vuelta y dos sesiones completas de 30 minutos en emulador.

[Hito 308](HITO-308.md) **87 %** (+0). Menor pico de memoria observado, contacto con una pared y media hora en el emulador. Pendiente la 1.0.266 en el Samsung.

[Hito 307](HITO-307.md) **87 %** (+1). Terreno y cambio de celdas contrastados con datos de PC y recorrido en el Samsung.

[Hito 306](HITO-306.md) **86 %** (+1). Diez cruces validados en el Samsung, incluidos los ocho adicionales del perfil de pruebas.

[Hito 305](HITO-305.md) **85 %** (+0). 69 mapas, 860 celdas y ocho cruces adicionales verificados en el canal de pruebas con cliente nativo y emulador.

[Hito 304](HITO-304.md) **85 %** (+0). Elixires del Sol y la Luna activos en Android. Ascenso desde la piedra al 100 % al segundo piso.

[Hito 303](HITO-303.md) **85 %** (+0). Pociones durante el combo y dos horas continuas con un emulador.

[Hito 302](HITO-302.md) **85 %** (+0). Ataque libre con daño confirmado y tres mejoras de Torre en el emulador.

[Hito 301](HITO-301.md) **85 %** (+0). Cambio entre dos canales LAN y controles simultáneos en emulador.

[Hito 300](HITO-300.md) **85 %** (+0). 46 nombres recuperados, 24 materiales provisionales y 11 reanudaciones de acceso en tres resoluciones.

[Hito 299](HITO-299.md) **85 %** (+0). Se recuperaron 380 nombres y se comprobó el catálogo en Android.

[Hito 298](HITO-298.md) **85 %** (+0). Cinco sesiones del taller en emulador.

[Hito 297](HITO-297.md) **85 %** (+0). Reconexión con mascotas, entrenamiento y fabricación de 100 unidades comprobados en emulador.

[Hito 296](HITO-296.md) **85 %** (+1). Comercio validado en Samsung y contrastado con las fuentes de PC. Pruebas físicas de grupo, mensajes privados, amigos y gremio como invitado.

[Hito 295](HITO-295.md) **84 %** (+0). Pilas parciales, brazalete con bonificación y tres desconexiones comprobadas en emulador. Comercio sigue en 3 de 4 puntos.

[Hito 294](HITO-294.md) **84 %** (+0). Equipo con piedras y atributos, almacén, compra y venta, grupo y rangos de gremio verificados en el emulador. Ambas áreas conservan 3 de 4 puntos hasta completar la validación física y el contraste con PC.

[Hito 293](HITO-293.md) **84 %** (+3). Combos, ocho doctrinas y ciclo de combate, botín y resurrección comprobados en el Samsung y contrastados con las fuentes de PC.

[Hito 292](HITO-292.md) **81 %** (+2). Pruebas de inventario, equipo, consumibles y comercio en el Samsung SM-S731B. Contraste con las fuentes de PC.

[Hito 291](HITO-291.md) **79 %**. Bandera animada, recogida, entrega y cámara en Android 1.0.246.

[Hito 290](HITO-290.md) **79 %**. Diez capturas bajo ataque y regreso automático al pueblo con Android 1.0.245.

[Hito 289](HITO-289.md) **79 %**. Daño recibido y causado en tres rondas de batalla. Entrada al canal 99 sin pausa fija.

[Hito 288](HITO-288.md) **79 %**. Batalla 3–0 y victoria por retirada con servidor corregido.

[Hito 287](HITO-287.md) **79 %**. Victoria 10–0 con joystick táctil en bandera y marcador verificado en Android.

[Hito 286](HITO-286.md) **79 %**. Entrada, marcador y regreso en batalla y bandera. Captura del rival verificada.

[Hito 285](HITO-285.md) **79 %**. Duelo individual y revancha verificados con servidor de juego en Android.

[Hito 284](HITO-284.md) **79 %**. PvP sube de 2 a 3 por la victoria 40–0 en una guerra de campo completa desde Android.

[Hito 283](HITO-283.md) **78 %**. Declaraciones y marcador comprobados en protocolo. Falta la partida táctil con servidor de juego.

[Hito 282](HITO-282.md) **78 %**. PvP pasa de 1 a 2 por la validación de protocolo de guerras y duelos.

[Hito 281](HITO-281.md) **77 %**. Habilidades y chat con audio suben un punto cada uno tras las sesiones con servidor en Android.

[Hito 280](HITO-280.md) **75 %**. Combos a pie y jugadores remotos pasan de 2 a 3 tras cuatro sesiones en Android con servidor.

[Hito 279](HITO-279.md) **73 %**. Ascenso con nivel 75, cuatro piedras y cofres confirmados. Apareció el mapa verdadero. Pendientes la supervivencia y el paso al piso 8.

[Hito 278](HITO-278.md) **73 %**. Rey Orgulloso derrotado, acceso al Taller y regreso al templo con nivel 40 verificados en Android. Pendientes la rama de nivel 75 y las plantas superiores.

[Hito 277](HITO-277.md) **73 %**. Paso al sexto piso confirmado en Android con cinco llaves de ensayo. Faltan las bajas para conseguirlas y la validación con caducidad normal.

[Hito 276](HITO-276.md) **73 %**. Ascenso al cuarto piso y siete piedras en Android con grupos reducidos y equipo reforzado. Pendientes el combate en el borde de la sala, las oleadas completas y el teléfono físico.

[Hito 275](HITO-275.md) **73 %**. Entrada por el guardián, combate contra el Metin de Dureza y traslado al segundo piso en Android con equipo temporal reforzado. Faltan las siguientes plantas y la validación física.

[Hito 274](HITO-274.md) **73 %**. Los tres herreros de la Torre y la recompensa de mejora gratuita se verificaron en un canal de prueba con NPC y recompensas preparados. Se completaron 96 ciclos en 909 segundos. Falta recorrer la mazmorra completa.

[Hito 273](HITO-273.md) **73 %**. Fabricación con tres pilas, herrero especial, éxito y descenso con pergaminos y 62 cancelaciones en 605 segundos en Android. Las tres áreas conservan 3 de 4 puntos.

[Hito 272](HITO-272.md) **73 %**. Fabricación y herrero normal verificados con reconexión en Android. Se realizaron 29 consultas y cancelaciones en 308 segundos. Se mantiene el nivel 3 hasta la comparación con PC y la prueba en teléfono físico.

[Hito 271](HITO-271.md) **73 %**. Combos de ninja, sura y chamán verificados con otro jugador y contra enemigos. Ahorro del 33,3 % en los búferes de poses. Las áreas de monturas y rendimiento siguen en 3 de 4 hasta la comparación con PC y la validación física.

[Hito 270](HITO-270.md) **73 %**. Ocho modelos verificados en red con dos clientes nativos. Pendiente la validación visual y de daño en Android con las clases nuevas.

[Hito 269](HITO-269.md) **73 %**. Combo montado de guerrero verificado en Android con servidor temporal. Pendiente el entorno persistente.

[Hito 268](HITO-268.md) **73 %**. Se verificaron dos jinetes con equipo y la desconexión del jugador remoto. Los ataques montados están en preparación.

[Hito 267](HITO-267.md) **73 %**. Jinete local, desmontaje y cinco mascotas visibles en el mapa. El área conserva 3 de 4 puntos.

[Hito 266](HITO-266.md) **73 %**. Entrenamiento de mascotas con dos mejoras y saldo comprobados al reconectar. El área sigue en 3 de 4 puntos.

[Hito 265](HITO-265.md) **73 %**. Pesca y minería ya tienen resultados comprobados al reconectar. El área conserva 3 de 4 puntos hasta contrastar el alcance con PC y validarlo en teléfono físico.

[Hito 264](HITO-264.md) **73 %**. Monturas, mascotas y oficios pasa de 1 a 3 por los recorridos en Android con el servidor local. La pesca llegó al resultado del intento. El pez escapó.

[Hito 263](HITO-263.md) **71 %**. Comercio sube de 2 a 3 por el intercambio de dos pilas por Yang, la reapertura del almacén y la venta privada en Android. Se comprobaron ambos inventarios al reconectar.

[Hito 262](HITO-262.md) **70 %**. Ingreso en gremio y cambio de rango en Android (+1). Primer intercambio con inventario confirmado al volver a entrar (+2). [Hito 261](HITO-261.md) **67 %**. Amigos verificados en Android y gremios en pruebas de protocolo. [Hito 260](HITO-260.md) **67 %**. Mensajes privados verificados con dos jugadores. [Hito 259](HITO-259.md) **67 %**. El área social suma dos puntos por la formación de grupos y el chat verificados con dos personajes. [Hito 258](HITO-258.md) **65 %**. Primer personaje creado desde Android, entrada al mapa y persistencia al volver a iniciar sesión. [Hito 257](HITO-257.md) **64 %**. Alturas corregidas en mazmorras y seis cruces en Android. Se mantienen los puntos de terreno y portales hasta la validación física y el contraste con PC. Hito 256 **64 %**. Atlas y portales sube de 2 a 3 por las transferencias verificadas en Android con el servidor local. Hito 255 **63 %**. Progresión sube de 2 a 3 puntos por las pruebas Android de atributos y diario. Hito 254 **62 %**. Los combos por toques perdieron un punto al fallar dos de tres pruebas. Los hitos 252 y 253 alcanzaron el 63 %. El rendimiento suma un punto respecto al 62 % del hito 251. El hito 250 bajó al 61 % al fallar la pulsación mantenida. Los hitos 247 a 249 alcanzaron el 62 % y los hitos 243 a 246 el 61 %. Se incluyen las funciones de juego y la preparación para entrega en Android. La cifra estima la cobertura funcional con la evidencia disponible. Las horas restantes, los FPS y el porcentaje de código compartido se miden por separado.

## Método

Las 25 áreas tienen el mismo peso. La suma de sus puntos da el porcentaje sobre 100. Se eligió este reparto porque el proyecto no tiene una estimación de esfuerzo por sistema. Los módulos de referencia de PC se encuentran en [UserInterface](../client-src/src/UserInterface/). El [plan inicial](README.md) y los informes de cada hito aportan evidencia histórica.

| Puntos | Evidencia requerida |
| ---: | --- |
| 0 | Sin flujo móvil jugable acreditado ni implementación parcial localizada. |
| 1 | Componentes parciales o interfaz inicial. |
| 2 | Lógica con pruebas locales o de protocolo. También se aplica si falla la prueba Android del flujo principal. |
| 3 | Flujo principal comprobado de extremo a extremo en Android, con servidor cuando corresponde. Quedan variantes o validación física. |
| 4 | Alcance principal contrastado con PC y validado en teléfono físico sin regresión conocida. |

Las pruebas antiguas acreditan el alcance de su versión. Los fallos posteriores tienen prioridad. Para cambiar una puntuación se cita la prueba que permite subir o exige bajar de nivel. Un cambio de alcance requiere recalcular la base y documentarlo. Las pruebas nativas se distinguen de las sesiones jugables. El porcentaje es orientativo y no garantiza que la APK esté lista para publicar.

## Desglose

| Área | Hito 243 | Actual | Evidencia y límites |
| --- | ---: | ---: | --- |
| Instalación, arranque y reanudación | 4 | 4 | [Hito 236](HITO-236.md). Pruebas de actividad y arranque también en Samsung según README. |
| Lectura de paquetes, Python y localización | 4 | 4 | [Hito 02](HITO-02.md) y [03](HITO-03.md). Recursos originales cargados en Android y cotejados con PC. |
| Teclado y autenticación | 4 | 4 | [Hito 04](HITO-04.md). Ingreso con el servidor desde Samsung. |
| Canal, selección y acceso al mundo | 3 | 4 | [Hito 238](HITO-238.md). [CH1 → CH2 → CH1](HITO-301.md) con reautenticación. [Recorrido completo en el Samsung](HITO-317.md) tras el [intento anterior](HITO-316.md). Destinos contrastados con PC y el servidor. Quedan otros núcleos en partida. |
| Creación, imperio y gestión de personajes | 2 | 4 | [Hito 258](HITO-258.md). Alta en Android con servidor y reingreso. [Ninja y sura en el Samsung](HITO-317.md). Cuenta ocupada, reino bloqueado, reingreso y comparación con PC. Quedan cuentas llenas y otros reinos en partida. |
| Desplazamiento y persistencia | 4 | 4 | [Hito 08](HITO-08.md). Ruta táctil y posición comprobada al volver a entrar. |
| Terreno, colisiones y celdas vecinas | 3 | 4 | [Hito 256](HITO-256.md) y [Hito 307](HITO-307.md). Recorrido A1 en el Samsung, alturas y paso de PC en los extremos, transformación y deslizamiento en pruebas nativas. Queda el contraste visual exhaustivo. |
| Atlas, portales y cambios de mapa | 2 | 4 | [Atlas de PC y servidor](HITO-256.md), [ampliación](HITO-305.md) y [diez cruces en el Samsung](HITO-306.md). Los ocho adicionales requieren el perfil de pruebas. |
| Renderizado del entorno, luces, agua y sombras | 3 | 4 | [Hito 240](HITO-240.md). Mundo visible en Android. [Cielos, niebla, luces y cinco portales en el emulador](HITO-339.md). [Cinco escenarios contrastados en PC y POCO](HITO-355.md). [Agua y portal verificados en emulador](HITO-358.md). [Confirmado en POCO M5](HITO-359.md). |
| Modelos, animaciones y equipo visible | 3 | 4 | [Hito 15](HITO-15.md). [Ocho combinaciones de equipo y 84 pistas contrastadas con PC](HITO-318.md). [Ocho modelos con armas y armaduras, tres golpes y salida del compañero en el Samsung](HITO-331.md). |
| Otros jugadores y efectos remotos | 2 | 4 | [Hito 280](HITO-280.md). [Combos y salida del jinete](HITO-318.md) con las ocho variantes en clientes nativos y dos en el emulador. [Cinco apoyos en ocho jugadores](HITO-319.md). [Ataque táctil y cuatro proyectiles remotos](HITO-320.md). [Dibujo de las capas en dos partidas](HITO-321.md). [Ensayo de las siete variantes pendientes](HITO-322.md) y [las nueve trayectorias en una misma APK](HITO-323.md). [Primer fotograma de la garra remota](HITO-325.md). [Cuatro rondas y dibujo de jugadores](HITO-326.md). [Cuatro rondas con monstruos y nueve habilidades en el Samsung](HITO-327.md). [Desplazamiento lateral en Windows y Samsung y control con cuatro impactos en el emulador](HITO-328.md). La comparación usa trazas de PC y fotogramas del Samsung. Pendiente repetir el caso móvil en red con ambas aplicaciones completas. |
| NPC, enemigos y selección | 3 | 4 | [Hito 11](HITO-11.md). [Selección táctil de comerciante y enemigo en el Samsung](HITO-316.md). Mensajes y vida cotejados con PC. Faltan variantes del catálogo y puertas especiales. |
| Inventario, equipo y consumibles | 3 | 4 | [Hito 292](HITO-292.md). Equipar, desequipar, mover, ampliar, ordenar, abrir un cofre, usar pociones y reconectar en el Samsung. Quedan variantes de equipo y objetos especiales. |
| Tiendas y economía NPC | 3 | 4 | [Hito 292](HITO-292.md). Abrir, consultar, comprar, cancelar, vender por lote y comprobar el saldo persistente en el Samsung. Android limita la selección a ocho pilas. |
| Combate básico, botín y resurrección | 3 | 4 | [Hito 293](HITO-293.md). Guerrero en el Samsung, recogida de Yang, muerte, reaparición en el lugar y persistencia. [Regreso al pueblo y a la base en emulador](HITO-337.md). Queda verificar ambas variantes en el teléfono. |
| Combos cuerpo a cuerpo | 2 | 4 | [Hito 293](HITO-293.md). Cuatro fases con toques y pulsación mantenida, sincronía, daño y reingreso. Tiempos contrastados en 16 movimientos. |
| Habilidades, proyectiles y clases | 2 | 4 | [Hito 293](HITO-293.md). Una técnica por doctrina en las cuatro clases. Talismán volador acertó en dos sesiones. Falta ampliar las variantes. |
| Progresión, atributos y misiones | 2 | 4 | [Hito 255](HITO-255.md). Cuatro mejoras persistentes, límite base, filtros y seguimiento de misión en Android. [Ascenso al piso 2 de la Torre](HITO-275.md). [Ocho doctrinas en Yongan](HITO-315.md). [Respuestas, diario y atributos en el Samsung](HITO-333.md). Alcance principal contrastado con PC. Quedan selección de objetos en el teléfono, otros diálogos especiales y rutas completas. |
| HUD, cámara y controles táctiles | 3 | 4 | [Hito 242](HITO-242.md). [Cámara, palanca y ataque asistido](HITO-301.md). [Ataque libre con selección por contacto](HITO-302.md). [Palanca, giro, zoom, inventario y ataque simultáneo en el Samsung](HITO-316.md). Indicadores y mensajes contrastados con PC. Quedan otros tamaños de pantalla. |
| Chat y audio | 2 | 4 | [Hito 281](HITO-281.md). Mapa, privados, aviso y música en Android. [Gremio en Android](HITO-309.md). [Gritos en Android](HITO-310.md). [Dos mapas y aviso de privados en el Samsung](HITO-334.md). Contraste con PC y reproducción registrada. [Música de acceso confirmada](HITO-355.md). [Duelo en POCO con impactos confirmados sin cortes](HITO-356.md). |
| PvP, duelos y guerras | 1 | 4 | [Hito 282](HITO-282.md). Guerras y duelos con servidor simulado. [Declaraciones y marcador](HITO-283.md). [Guerra de campo y daño PvP en Android](HITO-284.md). [Duelo y revancha](HITO-285.md). [Entrada y salida de batalla y bandera](HITO-286.md). [Victoria 10–0 en bandera y marcador](HITO-287.md). [Batalla 3–0 por retirada](HITO-288.md). [Daño en ambos sentidos](HITO-289.md). [Bandera 10–0 bajo ataque](HITO-290.md). [Banderas 3D y cámara](HITO-291.md). [Desafíos y revanchas en el Samsung, contraste con PC](HITO-335.md). [Defensa sostenida, caída de bandera, reaparición en base y marcador en emulador](HITO-337.md). [Batalla 100–0 y resultado en Gremio tras volver a A1](HITO-338.md). [Duelo, marcador físico, portador, punto y regreso al gremio en el POCO](HITO-352.md). |
| Grupos, gremios y mensajería | 0 | 4 | [Hito 296](HITO-296.md). Grupos en ambos roles, privados, amigos y gremio como invitado en Samsung. [Liderazgo y comunicación con dos clientes en el Samsung](HITO-316.md). |
| Intercambio, almacén y tiendas privadas | 0 | 4 | [Hito 296](HITO-296.md). Pilas parciales y completas, Yang, equipo, almacén, compra, venta y tres interrupciones validadas en Samsung. Comparación con las fuentes de PC. Siguen pendientes los huecos de refinamiento de accesorios y cortes simultáneos. |
| Monturas, mascotas y oficios | 1 | 4 | [Montura y Colmillo](HITO-264.md), [pesca y minería](HITO-265.md), [entrenamiento](HITO-266.md), [jinete y mascotas](HITO-267.md) y [jinete remoto y equipo](HITO-268.md). [Combate montado del guerrero](HITO-269.md). [Combos de las cuatro clases en red](HITO-270.md). [Combos y daño en Android](HITO-271.md). [Fabricación en Android](HITO-272.md). [Receta de varios materiales](HITO-273.md). [Hito 297](HITO-297.md). Reinicio de compañeros, entrenamiento y receta 50816 tras reconectar. [Presupuesto del taller](HITO-298.md). [Hito 332](HITO-332.md). Cinco mascotas, entrenamiento y modo automático, pesca, minería, fabricación y pergamino en el Samsung. Alcance principal contrastado con PC. |
| Rendimiento, estabilidad y distribución | 2 | 3 | [Hito 255](HITO-255.md). Los tres combos completos registraron entre 49,65 y 53,32 FPS medios. [Recorridos del hito 254](HITO-254.md). [Poses compactadas y ocho pruebas en Android](HITO-271.md). [Prueba de 308 segundos del Taller](HITO-272.md). [Prueba de 605 segundos](HITO-273.md). [Prueba de 909 segundos](HITO-274.md). [Dos horas en un emulador](HITO-303.md). [330,5 s en ARM64](HITO-307.md). [Hito 308](HITO-308.md). Caídas de dibujo en emulador. [Perfil opcional de 720 × 1520](HITO-309.md). [Cuatro partidas con nueve personajes](HITO-319.md). [Partículas con 16 texturas](HITO-324.md). [Reutilización de cámara e iluminación](HITO-326.md). [125,4 segundos con cinco clientes en el Samsung](HITO-327.md). [Dos horas a resolución completa en A1](HITO-329.md). [Dos horas simultáneas con dos emuladores](HITO-330.md). [HUD y regreso al mundo en dos mapas](HITO-348.md). [Movimiento y memoria en Monte Trueno](HITO-349.md). [30 minutos en Bahía en el POCO](HITO-352.md). [30 minutos en A1 con la 1.0.310 emulada](HITO-358.md). Falta ampliar a varias horas y aislar la desconexión intermitente y las pausas de dibujo. |
| **Total** | **61 %** | **99 %** | |
