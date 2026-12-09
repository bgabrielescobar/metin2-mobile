# Hito 228 · Vuelo e impacto de Disparo repetido

Android 1.0.188 muestra la malla y la estela originales de cada flecha de Disparo repetido, tanto al lanzar la habilidad como al observar a otro Ninja. El proyectil sale de la mano derecha y sigue al objetivo del lanzamiento. [Detalle del hito](HITO-228.md).

# Hito 227 · Disparo repetido del Ninja local

La versión 1.0.187 incorpora Disparo repetido a las habilidades de la doctrina de arco. La cantidad de disparos depende del nivel aprendido, desde dos hasta nueve. El Ninja mantiene el objetivo inicial y reproduce la animación y el sonido del arco durante la secuencia. [Detalle del hito](HITO-227.md).

# Hito 226 · Disparo repetido de otros Ninjas

Android 1.0.186 reproduce el tramo de disparo de la animación de arco tantas veces como indica el movimiento recibido. La pose y los sonidos del Ninja siguen el mismo reloj. [Detalle del hito](HITO-226.md).

# Hito 225 · Vuelo e impacto de Nube tóxica

Android 1.0.185 reproduce el proyectil de Nube tóxica desde el lanzamiento hasta el impacto, tanto para el Ninja local como para otros jugadores visibles. El origen combina la posición de la cabeza con el desplazamiento del evento de vuelo del modelo y el grado correspondientes. [Detalle del hito](HITO-225.md).

# Hito 224 · Lanzamiento de Nube tóxica

Android 1.0.184 incorpora Nube tóxica a la barra del Ninja de la doctrina de dagas. Usa un objetivo y admite el lanzamiento sin arma. El alcance base es de 800 unidades. El servidor resuelve el impacto, el daño de área y la posibilidad de envenenamiento. [Detalle del hito](HITO-224.md).

# Hito 223 · Efectos de Daga rodante

Android 1.0.183 incorpora los cinco eventos visuales de charyun al lanzamiento local y al observar a otro Ninja. Cuatro eventos nacen en los pies y uno en el cuerpo. La conversión usa los tiempos y las nueve texturas del cliente de PC para los cuatro grados. [Detalle del hito](HITO-223.md).

# Hito 222 · Lanzamiento de Daga rodante

Android 1.0.182 incorpora Daga rodante a la doctrina de dagas del Ninja. Ambos modelos usan el movimiento charyun, el sonido de su grado y el icono original. Puede lanzarse con dagas o espada, con un objetivo seleccionado o en la dirección del personaje. [Detalle del hito](HITO-222.md).

# Hito 221 · Efectos de Ataque rápido del Ninja

Android 1.0.181 incorpora los tres efectos originales al lanzar Ataque rápido y al observar el lanzamiento de otro Ninja. La conversión lee las referencias MSE, las texturas y los tiempos de cada MSA para los cuatro grados de ambos modelos del Ninja. [Detalle del hito](HITO-221.md).

# Hito 220 · Ataque rápido del Ninja

Android 1.0.180 permite lanzar Ataque rápido (habilidad 32) con ambos modelos de Ninja de la doctrina de dagas. Usa el movimiento gungsin y sus sonidos por grado del cliente de PC. El servidor calcula el daño. [Detalle del hito](HITO-220.md).

# Hito 219 · Animaciones y sonido de seis habilidades del Ninja

Android 1.0.179 reproduce Ataque rápido, Daga rodante, Nube tóxica, Disparo repetido, Lluvia de flechas y Flecha venenosa cuando otro Ninja las usa. Los dos modelos toman del cliente de PC sus movimientos de cuerpo y manos. Cada habilidad conserva los sonidos disponibles para su modelo y grado. [Detalle del hito](HITO-219.md).

# Hito 218 · Efectos de Corte de tres maneras y Rociada

Android 1.0.178 reproduce los efectos de Corte de tres maneras y Rociada para los cuatro grados y ambos modelos del Guerrero. La conversión lee los tiempos, posiciones y emisores del cliente de PC. En los dos grados superiores, Corte de tres maneras incluye un cuarto evento visual. Rociada dibuja sus partículas y una malla animada de 24 piezas con el color de cada pieza definido por el grado. [Detalle del hito](HITO-218.md).

# Hito 217 · Lanzamiento de Corte de tres maneras y Rociada

Android 1.0.177 incorpora al combate las dos habilidades corporales restantes del Guerrero. Corte de tres maneras procesa los tres intervalos de impacto de PC y permite volver a alcanzar a un objetivo en el siguiente intervalo. Rociada solicita la carga si el objetivo está lejos y envía el lanzamiento dirigido cuando entra en alcance. El servidor resuelve el daño. [Detalle del hito](HITO-217.md).

# Hito 216 · Iconos de doctrina del Guerrero por grado

El panel de Android 1.0.176 carga los iconos de las diez habilidades del Guerrero desde los descriptores del cliente de PC. El panel y los atajos seleccionan la variante que corresponde al grado recibido del servidor. Corte de tres maneras y Rociada ya tienen icono en sus filas de aprendizaje. [Detalle del hito](HITO-216.md).

# Hito 215 · Identidad del objetivo durante el acercamiento

Android 1.0.175 conserva la generación del actor elegido para una habilidad ofensiva. Si el actor desaparece o el servidor reutiliza su identificador durante el acercamiento, el cliente cancela la orden. Los impactos por área también descartan al sustituto del objetivo principal durante el lanzamiento. [Detalle del hito](HITO-215.md).

# Hito 214 · Aprendizaje del Guerrero corporal

El panel de Android 1.0.174 muestra los cinco niveles de habilidad de la doctrina corporal. Corte de tres maneras y Rociada admiten la solicitud de aprendizaje al servidor y muestran el nivel recibido. El panel indica que su uso en combate sigue pendiente. [Detalle del hito](HITO-214.md).

# Hito 213 · Panel de habilidades por doctrina

El panel y los atajos de Android 1.0.173 toman las habilidades de las reglas de combate y las ordenan por el índice de movimiento de la doctrina. El Guerrero deja de depender de dos listas manuales. El Ninja y el Chamán pueden mostrar varias reglas ofensivas dentro de una misma doctrina. [Detalle del hito](HITO-213.md).

# Hito 212 · Dibujo de agua visible en Android

Android **1.0.172** omite la preparación de OpenGL ES en los fotogramas sin parches de agua visibles. Cuando hay agua en pantalla, el renderizador reutiliza la lista de dibujo y evita volver a enlazar la misma malla entre parches consecutivos. [Detalle del hito](HITO-212.md).

# Hito 211 · Cruce con terreno y agua ya cargados

Android **1.0.171** evita guardar y restaurar el estado de OpenGL ES al preparar una ventana de terreno o agua cuyos recursos ya están en la GPU. [Detalle del hito](HITO-211.md).

# Hito 210 · Activación de celdas ya validadas

Android **1.0.170** reutiliza la validación de terreno realizada por la precarga al cruzar entre celdas. [Detalle del hito](HITO-210.md).

# Hito 209 · Reutilización de GPU al cambiar de cruce

Android **1.0.169** conserva las subidas de terreno y agua de las celdas que todavía necesita el nuevo cruce. [Detalle del hito](HITO-209.md).

# Hito 208 · Reutilización al cambiar el cruce previsto

Android **1.0.168** conserva las celdas preparadas que también necesita el nuevo cruce. [Detalle del hito](HITO-208.md).

# Hito 207 · Precarga según la velocidad

Android **1.0.167** anticipa más terreno cuando aumenta la velocidad del personaje. [Detalle del hito](HITO-207.md).

# Hito 206 · Precarga progresiva de celdas vecinas

Android **1.0.166** puede aprovechar cada celda vecina en cuanto se prepara, incluso mientras el trabajo de lectura sigue activo. [Detalle del hito](HITO-206.md).

# Hito 205 · Prioridad de precarga en los cruces

Android **1.0.165** prepara primero las celdas vecinas más próximas al punto previsto de cruce. [Detalle del hito](HITO-205.md).

# Hito 204 · Reutilización de precargas parciales al cruzar

Android **1.0.164** conserva los bloques ya subidos si el personaje alcanza el cruce previsto antes de terminar la precarga. [Detalle del hito](HITO-204.md).

# Hito 203 · Precarga de celdas vecinas por bloques

Android **1.0.163** reparte la precarga gráfica de terreno, sombra fija y agua de una celda vecina. [Detalle del hito](HITO-203.md).

# Hito 202 · Terreno y agua por bloques de GPU

Android **1.0.162** aplica el presupuesto de transferencia por fotograma al terreno y al agua al entrar al mapa o recuperarlo. [Detalle del hito](HITO-202.md).

# Hito 201 · Edificios y árboles por bloques de GPU

Android **1.0.161** limita a 2 MiB por fotograma la transferencia de geometría y texturas de edificios y árboles. [Detalle del hito](HITO-201.md) · [Resumen de los hitos 151–200](RESUMEN-HITOS-151-200.md).

# Hito 200 · Recuperación gráfica del mapa por etapas

Android **1.0.160** reconstruye el mapa por etapas al recrear el contexto gráfico de una sesión activa. [Alcance y estado del hito](HITO-200.md).

# Hito 199 · Recuperación de habitantes por turnos

Android **1.0.159** restaura los modelos de NPC y monstruos por bloques cuando se recrea el contexto gráfico de un mapa abierto. [Alcance y estado del hito](HITO-199.md).

# Hito 198 · Carga del cielo por turnos

Android **1.0.158** prepara la geometría del cielo y la configuración de sombras dinámicas en segundo plano. [Alcance y estado del hito](HITO-198.md).

# Hito 197 · Catálogos del mapa en segundo plano

Android **1.0.157** prepara los catálogos de habitantes y botín al entrar al mapa. [Alcance y estado del hito](HITO-197.md).

# Hito 196 · Carga inicial de habitantes por turnos

La versión **1.0.156** prepara en segundo plano los habitantes que deben estar listos antes de entrar al mapa y sube sus modelos por bloques. [Alcance y estado del hito](HITO-196.md).

# Hito 195 · Subida de materiales del terreno por capas

La versión **1.0.155** sube los materiales del terreno en lotes de hasta ocho capas al entrar al mapa. Publica la textura tras completar las capas y generar los mipmaps. [Alcance y estado del hito](HITO-195.md).

# Hito 194 · Precarga guiada por rutas en Android

La versión **1.0.154** sigue los puntos de la ruta para anticipar el primer cruce de celda. La precarga participa en la cola de preparación de modelos del mundo. [Alcance y estado del hito](HITO-194.md).

# Hito 193 · Lectura del atlas y configuración del terreno

La versión **1.0.153** comparte el atlas resuelto y la configuración del mapa entre la entrada, los cruces y la precarga de celdas. [Alcance y estado del hito](HITO-193.md).

# Hito 192 · Publicación conjunta de celdas en Android

La versión **1.0.152** publica juntos el terreno, el agua, las sombras y los datos de paso al cruzar entre celdas. Si falla la preparación, conserva la ventana anterior. [Alcance y estado del hito](HITO-192.md).

# Hito 191 · Subida anticipada de celdas vecinas en Android

La versión **1.0.151** sube por turnos el terreno, el agua y las sombras de las celdas precargadas. Activa las celdas gráficas cuando el personaje cruza a la ventana correspondiente. [Alcance y estado del hito](HITO-191.md).

# Hito 190 · Precarga de celdas vecinas en Android

La versión **1.0.150** adelanta la lectura y decodificación de terreno, agua y sombras cerca de un límite de celda. Aplica la precarga cuando coincide con el cruce real. [Alcance y estado del hito](HITO-190.md).

# Hito 189 · Carga de sombras fijas en Android

La versión **1.0.149** prepara en segundo plano las sombras fijas y los mapas de tinte de personajes. La sombra fija se sube con su celda inicial y la iluminación entra en servicio al publicar el terreno. [Alcance y estado del hito](HITO-189.md).

# Hito 188 · Carga de agua en Android

La versión **1.0.148** prepara en segundo plano las texturas animadas y la geometría de agua. Sube las imágenes y las celdas en turnos separados antes de activar el agua del mapa. [Alcance y estado del hito](HITO-188.md).

# Hito 187 · Carga de árboles y colisiones en Android

La versión **1.0.147** prepara en segundo plano los árboles del mapa y sus colisiones. Comparte con los edificios la subida de modelos por lotes. [Alcance y estado del hito](HITO-187.md).

# Hito 186 · Carga de edificios y colisiones en Android

La versión **1.0.146** prepara en segundo plano las mallas, las texturas y el índice de colisiones de los edificios. La subida de los modelos se reparte entre fotogramas. [Alcance y estado del hito](HITO-186.md).

# Hito 185 · Instalación del mapa por etapas

La versión **1.0.145** reparte entre fotogramas la instalación de los materiales, las sombras, los edificios, los árboles, el agua y los actores tras subir las celdas del terreno. [Alcance y estado del hito](HITO-185.md).

# Hito 184 · Subida del terreno inicial por celda

La versión **1.0.144** sube a la GPU una celda del terreno inicial por fotograma. La escena se publica después de completar todas las celdas. [Alcance y estado del hito](HITO-184.md).

# Hito 183 · Preparación inicial del terreno en Android

La versión **1.0.143** prepara en segundo plano hasta nueve celdas de terreno y sus minimapas, materiales, cielo y niebla. El cliente publica la escena solo si aún corresponde a la ubicación de entrada. [Alcance y estado del hito](HITO-183.md).

# Hito 182 · Carga inicial del personaje en Android

La versión **1.0.142** prepara en segundo plano el cuerpo base, las texturas y las pistas de combate. Usa la misma subida por bloques de la armadura antes de confirmar la entrada al mundo. [Alcance y estado del hito](HITO-182.md).

# Hito 181 · Memoria y recuperación de armadura en Android

La versión **1.0.141** libera las poses de CPU cuando terminan de subir a la GPU. Al recrear la superficie gráfica, reconstruye la última armadura publicada en segundo plano y vuelve a subirla por bloques. [Alcance y estado del hito](HITO-181.md).

# Hito 180 · Subida gráfica de armaduras por fotograma

La versión **1.0.140** copia a la GPU hasta 2 MiB de geometría, texturas y poses de la armadura local por turno. Publica la apariencia completa con la animación que el personaje esté reproduciendo en ese momento. [Alcance y estado del hito](HITO-180.md).

# Hito 179 · Carga de la armadura equipada en Android

La versión **1.0.139** reconstruye las poses y decodifica los materiales de la armadura local en segundo plano. El reemplazo conserva el reloj de la animación activa y usa un turno de subida gráfica del mundo. [Alcance y estado del hito](HITO-179.md).

# Hito 178 · Carga del arma equipada en Android

La versión **1.0.138** prepara la malla y las texturas del arma local en segundo plano y coordina su subida con el resto de los modelos. La comprobación en Samsung queda pendiente. [Alcance y estado del hito](HITO-178.md).

# Hito 177 · Rendimiento, memoria y empaquetado en Android

La versión **1.0.137** está en código. Reúne la carga en segundo plano de los modelos, las subidas gráficas por bloques y la gestión de cachés al salir al fondo. El empaquetador prepara y verifica la firma en una carpeta temporal antes de publicar. La última entrega firmada documentada sigue siendo la **1.0.136**. [Alcance y estado del hito](HITO-177.md).

# Android 1.0.136 · Final completo del ataque con arco

El ataque con arco de ambos Ninjas incluye ahora el instante final muestreado con `LoopCount=1` en Granny. El exportador mantiene activo el control para leer su fase acotada final y la compara con el muestreo explícito de esa misma animación. Comprueba además que la pose se mantiene al consultar después de la duración. No se usa el retorno al inicio de un control en bucle como sustituto del final.

`M2LOCAL v3` declara el modo usado al exportar cada clip; el catálogo de arco pasa a `m2ninja-bow-v6`. La marca de final completo se conserva al reconstruir huesos y al deformar la armadura. `AnimationSet` retiene ese último intervalo incluso si la pose final se parece a la primera. Los recursos antiguos conservan su regla de compatibilidad. El ataque local y su pose saliente alcanzan así el fotograma final real; cuerpo, manos y sombra siguen compartiendo las muestras. No cambian los tiempos de liberación, duración ni velocidad del disparo.

Validación: 11.264 mezclas contra el SDK, con los extremos de una sola reproducción incluidos en las 50 parejas de ambos modelos. La diferencia máxima de componentes de matrices es 0,0113144 frente a la salida optimizada y 0,00031662 al normalizar también la pose de referencia en el SDK. Se comparan todos los fotogramas individuales y las 75 reconstrucciones con armadura, incluido el acceso al último intervalo y la retención del final. Las 1.120 referencias de relojes se prueban con recursos abiertos, cierres antiguos y finales completos declarados. Diecinueve pruebas nativas y 442 pruebas de Python, con 9 omitidas.

Para regenerar, compilar `m2_local_pose_export` y `m2_local_blend_export` en `build/root-motion-export`, ejecutar `python -B herramientas/ninja_bow_assets.py` y después `python -B herramientas/bow_local_blend_assets.py`. El exportador de poses admite `--once`; en ese modo emite también las matrices de huesos/manos usadas como referencias fuera del APK. Las locomociones continúan exportándose en bucle.

Pendientes: varias animaciones superpuestas durante cambios encadenados, mezcla por huesos de personajes remotos y otros modos/clases, y comprobación visual/de rendimiento en el Samsung. Se mantiene el muestreo a 15 FPS; la evaluación directa de curvas GR2 sigue pendiente.

[APK firmado 1.0.136](entregas/Metin2-Base-Android.apk)

# Android 1.0.135 · El ataque saliente mantiene su reloj original

Un clip de una sola reproducción con velocidad registrada sigue avanzando mientras sale de la mezcla. Conserva la velocidad que tenía al ser reemplazado y mantiene su fase final, en lugar de volver al inicio como un bucle. El Ninja local con arco registra esa velocidad; cuerpo, manos y sombra reciben la misma muestra saliente. Cambiar o pausar el clip entrante no altera el reloj del anterior.

La selección conserva por separado si el clip anterior se repetía. El muestreo actual y el saliente usan la misma regla para mantener el final de una sola reproducción. Cuando no hay una velocidad anterior registrada o no se proporciona un reloj real independiente, se conserva la compatibilidad anterior. Las duraciones y curvas de mezcla no cambian.

Validación: 1.120 referencias nuevas de Granny con el ataque de ambos Ninjas, `LoopCount=1`, fases anteriores de 0,1/0,5/0,9/1/1,2 de la duración, velocidades salientes y entrantes 0/50/100/200 y siete instantes de transición. Se comparan fase absoluta, fase acotada y peso de salida; usar una comparación modular habría ocultado un retorno incorrecto al comienzo. Se prueban extremos exportados abiertos y con un fotograma de cierre repetido, además de las 672 referencias de bucles anteriores. Diecisiete pruebas nativas y 442 pruebas de Python, con 9 omitidas.

Para regenerar los diez informes de `dependencias/relojes-poses-arco`, compilar `m2_pose_clock_export` en `build/root-motion-export` y ejecutar `python -B herramientas/bow_pose_clock_assets.py`. El catálogo pasa a `m2bow-pose-clock-v2`; estos informes no se incluyen en el APK.

El límite visual sigue siendo la última pose útil del recurso exportado cuando su fotograma de cierre repite el primero. Falta exportar los finales completos de una sola reproducción y las curvas GR2; se mantiene el muestreo a 15 FPS. También quedan varios controles superpuestos, personajes remotos, otros modos/clases y la revisión visual/de rendimiento en el Samsung.

[APK firmado 1.0.135](entregas/Metin2-Base-Android.apk)

# Android 1.0.134 · Ataque con arco y acumulación por hueso de PC

El ataque del Ninja local con arco se incorpora a la mezcla de huesos, junto con espera, su variante, caminar y correr. Las pistas ausentes ya no aportan un peso artificial: cada hueso acumula únicamente las pistas presentes y, por debajo del umbral original de 0,2, completa la contribución con la pose de reposo del GR2. Se conserva el descarte de pesos de Granny (0,001). El ataque de la Ninja femenina omite la pista de `Bip01 Footsteps`; el esqueleto masculino no contiene ese hueso auxiliar. Ambos perfiles se exportan del binding real del SDK.

Los diez archivos pasan a `M2LOCAL v2`: añaden la pose de reposo y la presencia de pista por hueso, además de la jerarquía y las claves originales. El catálogo de arco es `m2ninja-bow-v5`. El lector rechaza la versión anterior para no deducir metadatos ausentes, valores de pista inválidos y transformaciones de reposo corruptas. Las transiciones verifican que ambos clips pertenecen al mismo esqueleto y reposo. La recuperación del contexto gráfico restaura los cinco clips.

Cuerpo, manos y sombra comparten la pose mezclada. La posición de salida de la flecha se obtiene de la mano reconstruida para el mismo instante de liberación original; se mantienen los tiempos de disparo y el desplazamiento `FlyPosition`. Los personajes remotos conservan su ruta de representación anterior.

Validación: 9.900 poses del SDK con dos controles reales, 50 parejas de ataque/locomoción entre ambos modelos y pesos que rodean los umbrales de descarte y relleno. La mayor diferencia de componentes de matrices frente a la salida optimizada de Granny es 0,011982. Reconstruyendo en el SDK su propia pose local con cuaterniones plenamente normalizados, la diferencia máxima baja a 0,00031662; esa segunda comprobación verifica la acumulación independientemente de la aproximación de normalización. Se contrastan todos los fotogramas individuales y las 75 reconstrucciones con armadura, además de casos de pistas ausentes, reposo incompatible y archivos truncados. Diecisiete pruebas nativas y 442 pruebas de Python, con 9 omitidas.

Para regenerar, compilar `m2_local_pose_export` y `m2_local_blend_export` en `build/root-motion-export`, ejecutar primero `python -B herramientas/ninja_bow_assets.py` y después `python -B herramientas/bow_local_blend_assets.py`. Las 50 referencias de mezcla quedan fuera del APK.

Pendientes: avance del clip saliente cuando no se repite, varios controles superpuestos, mezcla por huesos de personajes remotos y otros modos/clases, y comprobación visual/de rendimiento en el Samsung. Se conserva el muestreo a 15 FPS; la lectura de curvas GR2 en Android sigue pendiente.

[APK firmado 1.0.134](entregas/Metin2-Base-Android.apk)

# Android 1.0.133 · Mezcla de huesos en la locomoción local con arco

La espera, su variante, caminar y correr del Ninja local con arco se muestrean ahora en espacio local. Las transiciones entre esos cuatro clips mezclan posición, cuaternión normalizado y escala/cizalla antes de reconstruir la jerarquía y deformar la malla. Cuerpo, ambas manos y sombra reutilizan la misma pose calculada por fotograma; ya no mezclan dos cuerpos previamente deformados en esos cambios. Se conservan los recursos, relojes y duraciones de transición de PC.

Validación: 4.032 poses con dos controles reales de Granny, para ambos Ninjas y las 16 parejas de locomoción, incluidos reinicios del mismo clip, diferentes fases y pesos próximos al umbral de descarte de pistas (0,001). El exportador comprueba que las parejas tienen la misma presencia de pistas originales por hueso. Los signos de cuaternión de los bindings ya están aplicados por el SDK a las claves exportadas. La mayor diferencia de componentes de matrices frente a Granny es de 0,008339; el port usa normalización completa y la salida optimizada del SDK tiene pequeñas diferencias numéricas. Se comparan también posiciones/normales de los fotogramas de las 75 reconstrucciones con armadura, la rotación rígida de un hueso y los fallos de validación. Diecisiete pruebas nativas y 441 pruebas de Python, con 9 omitidas.

La deformación se hace una vez por muestra y se envía a un buffer dinámico de un fotograma, reutilizado por cuerpo y sombra. Los diagnósticos incluyen `local_skeleton_draws` y `local_skeleton_shadow_draws`. Las referencias de `dependencias/mezcla-huesos-arco` no se empaquetan. Para regenerarlas, compilar `m2_local_blend_export` en `build/root-motion-export` y ejecutar `python -B herramientas/bow_local_blend_assets.py`.

Alcance: personaje local y esos cuatro clips de arco. El ataque tiene otra presencia de pistas y conserva su mezcla anterior hasta portar la acumulación por hueso, incluido el relleno con la pose de reposo. También quedan varios controles superpuestos, personajes remotos, otros modos/clases y la comprobación visual y de rendimiento en el Samsung. Las animaciones siguen muestreadas a 15 FPS; todavía falta leer las curvas originales en Android.

[APK firmado 1.0.133](entregas/Metin2-Base-Android.apk)

# Android 1.0.132 · Esqueleto local original del Ninja con arco

Los diez clips de arco de ambos Ninjas exportan ahora las transformaciones locales de los GR2: posición, cuaternión, escala/cizalla, jerarquía, nombres de huesos y matrices de enlace inversas. Android reconstruye las matrices del cuerpo y de ambas manos desde esos datos, tanto para el personaje local como para los remotos. La salida del proyectil usa también la mano reconstruida. Se mantienen los fotogramas, tiempos y recursos originales.

El exportador usa `GrannySampleModelAnimations` para obtener la pose local completa y contrasta la reconstrucción con `GrannySampleModelAnimationsAccelerated`, utilizada por los exportadores previos. La pose temporal de esta última API no se trata como una pose local completa. Se validan también las ocho combinaciones de indicadores, ambos signos del cuaternión y una escala/cizalla no diagonal contra `GrannyBuildCompositeTransform4x4`.

Validación: diez clips, 79/90 huesos originales más el índice de identidad de las mallas rígidas; diferencia máxima de matrices inferior a 0,000172 unidades frente al SDK de PC. Se comparan posiciones y normales de las 75 reconstrucciones con armadura frente a las matrices de referencia. El lector rechaza truncamientos, jerarquías inválidas, números no finitos y manos ausentes/duplicadas. Dieciséis pruebas nativas y 439 pruebas de Python, con 9 omitidas. Python vuelve a exportar los diez clips y comprueba sus bytes y procedencia.

Para regenerar, compilar `m2_local_pose_export` en `build/root-motion-export` y ejecutar `python -B herramientas/ninja_bow_assets.py`. El formato de recursos de arco pasa a `m2ninja-bow-v4`. Las veinte pistas antiguas de matrices/manos quedan como referencias de regresión fuera del APK; sus hashes están en `reference_files`. El APK usa los diez archivos `M2LOCAL` y conserva flecha/perfiles de desplazamiento originales.

Esta entrega incorpora la información necesaria para mezclar huesos; el render todavía mezcla vértices de poses deformadas. Quedan la mezcla de cuaterniones y varios controles de Granny durante las transiciones, extenderla a otros modos/personajes y la comprobación visual en el Samsung. La exportación sigue muestreada a 15 FPS; no es aún un lector Android de curvas GR2.

[APK firmado 1.0.132](entregas/Metin2-Base-Android.apk)

# Android 1.0.131 · La pose saliente del arco sigue animándose

La locomoción local del Ninja con arco mantiene la reproducción del clip saliente durante su transición, con la velocidad que tenía al comenzar la salida. La espera, su variante y los clips de caminar/correr ya no quedan congelados en una sola pose al cambiar de gesto. Se muestrean los mismos fotogramas GR2 exportados; cuerpo, pistas de ambas manos y sombra reciben la misma muestra anterior en cada fotograma.

El control guarda por separado la velocidad anterior y la del clip actual. Cambiar la velocidad actual no reescribe la de una salida ya iniciada. Se registra también la intensidad del joystick que escala la reproducción local. Cuando no hay una velocidad registrada, o el clip saliente es una animación de una sola reproducción, se conserva el comportamiento anterior. La duración de la mezcla sigue usando el reloj real de la 1.0.130.

Validación: 672 referencias de relojes del SDK original, extraídas de los cuatro clips de locomoción de ambos Ninjas. Incluyen bucles, velocidades anteriores 50/100/200, velocidades entrantes 0/50/100/200 y la continuidad del clip anterior cuando el nuevo está detenido. Python regenera los ocho informes y compara sus bytes y procedencia. Se comprueban el muestreo repetido, los valores inválidos y los casos de compatibilidad. Quince pruebas nativas y 438 pruebas de Python, con 9 omitidas.

Para regenerar las referencias, compilar `m2_pose_clock_export` en `build/root-motion-export` y ejecutar `python -B herramientas/bow_pose_clock_assets.py`. Los informes de `dependencias/relojes-poses-arco` se usan en las pruebas y no aumentan los recursos del APK.

Este hito es un paso hacia la mezcla de Granny: el render aún mezcla vértices de dos poses ya deformadas. Quedan exportar las transformaciones locales y la jerarquía para mezclar huesos, conservar varios controles superpuestos, migrar el caso de animaciones de una sola reproducción y aplicar el avance saliente a otros modos/personajes. También falta comprobarlo visualmente en el Samsung.

[APK firmado 1.0.131](entregas/Metin2-Base-Android.apk)

# Android 1.0.130 · Reloj real para la mezcla visual local

Las transiciones visuales del personaje local usan un reloj real independiente de la reproducción del clip. Cambiar la velocidad de ataque o movimiento ya no acorta ni alarga la duración de la mezcla. La corrección está en `CharacterView`, compartido por las clases locales; el muestreo de las animaciones conserva su reloj escalado. El comportamiento anterior de `AnimationSet` sigue disponible cuando no se proporciona un reloj de transición explícito.

Cuerpo, ambas manos y sombra comparten un instante de mezcla por fotograma. Seleccionar una animación registra el instante real del evento, mientras los pases de dibujo reutilizan la misma muestra. Se mantienen los clips y las pistas de manos originales.

El Ninja con arco usa 0,15 s para entrar o cambiar de marcha y 0,5 s al renovar la espera; el retorno del disparo conserva sus 0,1 s. Las entradas de joystick, ruta, parada y cambio caminar/correr seleccionan directamente la pose del arco, conservando la pose anterior para la transición. Cambiar la velocidad de movimiento reinicia la reproducción de esa marcha, como el `Stop`/`Move` de PC. La selección también se actualiza en el paso lógico antes de dibujar. La carga o recuperación incompleta de poses devuelve el control a la locomoción común.

Validación: 792 pesos de salida del SDK original, reproducción a velocidades 0/50/100/200/300, duraciones de 0,05/0,1/0,15/0,5 s, clip pausado, muestreo repetido de cuerpo/manos/sombra, reinicio del mismo clip, relojes inválidos y compatibilidad con el reloj anterior. Se comprueban también los perfiles de desplazamiento, las secuencias del Ninja y las reconstrucciones con armaduras. Catorce pruebas nativas y 437 pruebas de Python, con 9 omitidas.

Pendientes: comprobación visual en el Samsung, mezcla completa de huesos y de varios controles de Granny (la pose anterior del render sigue congelada durante la transición), acumulación de ataques/habilidades y otros modos, combate montado y barridos `HitPosition`. El port completo de las clases continúa abierto.

[APK firmado 1.0.130](entregas/Metin2-Base-Android.apk)

# Android 1.0.129 · Mezcla del desplazamiento con arco

El desplazamiento local del Ninja con arco conserva las contribuciones de los clips al cambiar entre caminar y correr. Reproduce las curvas de entrada/salida de 0,15 s usadas por `Move`, `SetWalkMode` y `SetRunMode`, normaliza las pistas con extracción y respeta `GrannyTrackWeightEpsilon` (0,001). Una contribución de espera sin extracción no reduce artificialmente la velocidad del clip entrante. Cuando espera es el movimiento actual, la traslación se detiene como en `CActorInstance::__AccumulationMovement`.

Los cambios rápidos conservan los controles anteriores hasta que termina su salida, incluida una transición interrumpida por otra. Cambiar la velocidad del personaje inicia una transición de controles, como el `Stop`/`Move` de PC, conservando la velocidad de los que salen. La selección repetida sin cambios no reinicia la curva y los controles completados se eliminan de una colección acotada. Se reinicia el estado al cambiar de clase/modo, montar o salir de la sesión.

Validación: 1.980 referencias del SDK original para ambos Ninjas, diez secuencias de dos/tres clips, velocidades 50/100/200 e intervalos de 60 FPS, 26 FPS y 0,1 s. Incluyen instantes próximos al inicio para comprobar el umbral de peso, cambios interrumpidos, cambios de velocidad sobre un mismo clip y la parada en espera. Python vuelve a generar los veinte informes para comparar bytes y procedencia. Trece pruebas nativas y 437 pruebas de Python, con 9 omitidas. Los informes se guardan en `dependencias/mezcla-desplazamiento-arco` y no se añaden al APK; este reutiliza los cuatro perfiles GR2 de la 1.0.128.

Para regenerar las referencias, compilar `m2_root_blend_export` en `build/root-motion-export` y ejecutar `python -B herramientas/bow_root_blend_assets.py`. Se mantiene el protocolo de red y la representación remota con posiciones del servidor.

Pendientes: comprobar el resultado en el Samsung, sincronizar el reloj de mezcla visual local con el reloj de controles, trasladar la acumulación de ataques/habilidades y otros modos, combate montado y barridos `HitPosition`. Las colisiones y la integración de rutas/joystick mantienen el sistema compartido del port.

[APK firmado 1.0.129](entregas/Metin2-Base-Android.apk)

# Android 1.0.128 · Velocidad GR2 del Ninja con arco

El desplazamiento local con arco usa la extracción de los GR2 de PC mediante `GrannyGetRootMotionVectors`, contrastada con `GrannyUpdateModelMatrix`, que es la API usada por el cliente original. Los cuatro clips de caminar y correr tienen extracción constante y frontal, sin giro ni desplazamiento vertical. Se exportan cuatro perfiles portables de 28 bytes; Android no carga el SDK de Granny.

Se corrige una diferencia del Ninja masculino: su `bow/walk.gr2` desplaza aproximadamente 230,921478 unidades/s, mientras el port usaba las 147,65 del MSA. El femenino usa 147,646286 y las carreras aproximadamente 450, según sus propios GR2. El joystick y las rutas aplican estos perfiles con la velocidad de movimiento del personaje; la intensidad del joystick conserva su escala. La representación de otros jugadores mantiene las posiciones recibidas del servidor.

Validación: 80 comprobaciones del SDK por clip, con fases, intervalos y velocidades distintas; además, 36 referencias por clip con cuatro orientaciones. El código portable contrasta sus resultados contra esas 144 referencias, comprueba integración a 26/60/144 FPS y descarta perfiles corruptos o no compatibles. La prueba Python vuelve a exportar los cuatro GR2 y compara los bytes y los informes con la dependencia empaquetada. También se valida la coincidencia de duración entre perfil y animación. Doce pruebas nativas y 436 pruebas de Python, con 9 omitidas.

Para regenerar los perfiles, configurar `herramientas/root_motion_converter` con CMake/MSVC x64 en `build/root-motion-export`, compilar `m2_root_motion_export` en Release y ejecutar `python -B herramientas/ninja_bow_assets.py`. Se usan los archivos y la biblioteca Granny ya presentes en el cliente de PC.

Este hito migra la velocidad constante de caminar/correr con arco. Siguen pendientes la mezcla de contribuciones de desplazamiento al cambiar de movimiento, la acumulación de ataques/habilidades y otros modos de arma, el combate montado, los barridos `HitPosition` y la comprobación en el Samsung. Las colisiones y la integración de rutas/joystick siguen usando el sistema compartido del port.

[APK firmado 1.0.128](entregas/Metin2-Base-Android.apk)

# Android 1.0.127 · Pasos y transiciones del Ninja con arco

La carrera con arco reproduce la muestra WAV original de `bow/run.mss` en ambos Ninjas, propios y cercanos. Los eventos se cuantizan a 60 FPS como `AudioLib/Type.cpp`: fotogramas 1 y 19 para el femenino, 3 y 21 para el masculino. Cada ciclo usa la duración GR2 de su modelo. No se crean pasos para caminar o esperar: esos guiones MSS no están en los recursos de PC disponibles.

El cursor de audio conserva el final del ciclo anterior al cruzar un bucle, no repite un paso cuando se dibujan cuerpo y sombra, y descarta eventos con más de 0,15 s de retraso tras una pausa. Detenerse, cambiar de gesto o reutilizar el identificador del actor reinicia el cursor. Los pasos remotos usan la atenuación por distancia del port y un presupuesto de cuatro solicitudes por fotograma.

Los arqueros remotos mezclan sus poses al cambiar de gesto y al renovar la espera, con los tiempos de 0,1/0,5 s usados por PC. El estado pertenece a cada actor, aunque varios compartan una malla. Cuerpo, ambas manos, aura del arma y sombras consumen la misma pose anterior y el mismo peso. Cambiar de generación o modelo, morir, montar o reiniciar el reloj descarta la transición anterior. Se reutiliza la interpolación del render existente; aún falta comparar su resultado con la mezcla Granny en el teléfono.

Validación: guiones MSS y bytes WAV originales; pasos en ambos modelos a 26 FPS y velocidades 50/100/200; cruces de ciclo, suspensión, duplicados y eventos en tiempo cero. Se comprueban transiciones independientes sobre una misma malla, interrupciones, repetición de la misma espera y reinicios por generación/modelo/reloj. Se mantienen las pruebas del catálogo completo del Ninja y de las pistas de manos. Once pruebas nativas y 435 pruebas de Python, con 9 omitidas. Pendiente la comprobación audiovisual en el Samsung.

Pendientes: acumulación GR2 completa del desplazamiento, combate montado, secuencias avanzadas del control local, barridos `HitPosition` de PC y las habilidades/clases aún sin migrar. La mezcla remota de este hito está habilitada para Ninjas con arco.

[APK firmado 1.0.127](entregas/Metin2-Base-Android.apk)

# Android 1.0.126 · Espera y movimiento del Ninja con arco

El Ninja propio y los arqueros cercanos seleccionan los clips GR2 de `bow/wait`, `wait_1`, `walk` y `run` de PC, con las pistas de ambas manos. Las dos esperas usan los pesos originales 70/30 y renuevan su selección al terminar; el personaje propio mezcla esa renovación durante 0,5 s. Se respetan las duraciones distintas de los clips masculinos de caminar y correr. Las armas y sus sombras usan la misma pista que el cuerpo.

Caminar y correr con arco usan los valores de desplazamiento y duración MSA (147,65 y 450 unidades/s antes de aplicar velocidad de movimiento) en el control local. Quitar el arco o montar devuelve la locomoción común. Ataques y habilidades interrumpen la espera. Los relojes de otros jugadores se reinician al cambiar de gesto o generación del actor, y el pase de sombras no vuelve a sortear una espera en el mismo fotograma.

Se corrige un bloqueo de carga: el personaje admitía 20 animaciones y el render de actores 11, mientras que el catálogo actual del Ninja contiene 27. Ambos usan ahora el mismo máximo de 32; se mantiene el presupuesto de poses de 64 MiB y el presupuesto de residencia de actores.

Validación: diez clips de arco, 75 reconstrucciones con armaduras y ambos recorridos de manos. El catálogo completo de 27 clips se carga junto en las 15 mallas de armadura del Ninja. Se comprueban pesos 70/30, duración de espera, repetición del mismo clip, cambios de marcha, identidad, reinicios de reloj y muestreo doble para cuerpo/sombra. Diez pruebas nativas, incluidas regresiones de espada, dagas y protocolo del arco; Python: 434 pruebas, 9 omitidas. Pendiente la comparación visual en el Samsung.

Pendientes: sonidos MSS de pasos con arco, mezcla entre poses de actores remotos, combate montado, secuencias avanzadas del control local y barridos geométricos `HitPosition` de PC. La traslación local sigue la integración compartida del port; todavía falta migrar la acumulación GR2 completa. El port de todas las clases continúa abierto.

[APK firmado 1.0.126](entregas/Metin2-Base-Android.apk)

# Android 1.0.125 · Impacto original de la flecha

Las flechas básicas del Ninja propio y de arqueros remotos crean el efecto `blow_1_low_center.mse` indicado por el MSF de PC. Se convierten sus cuatro capas de partículas y se copian sus cuatro texturas originales, conservando curvas, límites de emisión, orientación y mezcla aditiva. No se añade un sonido de llegada: no existe un MSS correspondiente en los recursos locales.

El efecto aparece en la posición de colisión del proyectil, con rotación identidad y sin seguir al objetivo, como `CFlyingInstance::__Bomb`. Una flecha que agota su alcance desaparece sin crear impacto. Las flechas propias admiten vuelos simultáneos y cada llegada continúa durante su propia secuencia aunque se lance otro disparo. El render limita las llegadas activas a 64 y los vuelos propios a 4.

Validación: conversión reproducible y hashes de fuentes, cuatro texturas DDS decodificadas, límites de 8/1/5/5 partículas, muestreo de las curvas a 240 Hz, duración acotada y distinción entre colisión y alcance agotado. Se comprueban también el control del arco y el protocolo cifrado de disparos propios y remotos. Python: 433 pruebas, 9 omitidas. APK compilado para arm64 y x86_64; la comparación visual en el Samsung sigue pendiente.

Pendientes: animaciones de espera y desplazamiento con arco, combate montado, secuencias avanzadas del control local y barridos geométricos `HitPosition` de PC. El port completo de todas las clases continúa abierto.

[APK firmado 1.0.125](entregas/Metin2-Base-Android.apk)

# Android 1.0.124 · Flechas de arqueros remotos

Los dos modelos de Ninja crean la flecha remota en el evento original de la animación, con sus tiempos de salida y velocidad de ataque. Se conserva el objetivo recibido por `GC_FLY_TARGETING`, incluso si llega antes del movimiento; apuntar por sí solo no crea una flecha. Cada movimiento tiene una identidad propia para emitir una sola vez.

Los disparos remotos usan la misma malla, textura, estela y perfil MSF de PC que el arco propio, y reproducen sus pistas MSS disponibles. El apuntado captura la generación del objetivo: un identificador reutilizado no redirige el proyectil. Si el destino es un punto o un actor desconocido, se conserva la coordenada recibida con la altura de respaldo de PC. Moverse, cambiar de arma, morir o quedar aturdido cancela una preparación pendiente; las flechas ya emitidas continúan su vuelo.

Validación: paquetes cifrados con apuntado antes/después del movimiento, destinos conocidos/desconocidos, aparición nueva del objetivo y del arquero, cancelación y ausencia de disparos locales o daño inventado. El controlador cubre ambos modelos a velocidades 50/100/200 y 26 FPS, además de reinicios del reloj y eventos atrasados. Se comprobaron también el arco propio y los combos anteriores. Python: 430 pruebas, 9 omitidas.

Pendientes: efecto original de llegada, animaciones de espera y desplazamiento con arco, combate montado y comparación visual en el Samsung. El render conserva un presupuesto de 32 flechas remotas simultáneas.

[APK firmado 1.0.124](entregas/Metin2-Base-Android.apk)

# Android 1.0.123 · Disparo con arco del Ninja

Los dos Ninjas usan el clip GR2 de ataque con arco y sus pistas de ambas manos. Se conservan los eventos MSA de salida: 0,85 s para el femenino y 0,559611 s para el masculino, escalados por velocidad de ataque. Se envían los paquetes en el orden de PC: objetivo, movimiento de ataque y disparo en el evento de salida. Cancelar la preparación impide enviar la flecha; el servidor sigue decidiendo el daño, la munición y el maná.

El disparo propio usa la malla y la textura originales `arrow_01`, velocidad 4000, alcance 2500, seguimiento del objetivo y estela con color, tamaño y duración del MSF. Otros Ninjas muestran su animación original de disparo. El lector de MDE admite las 547 coordenadas UV de esta flecha, manteniendo límites de tamaño e índices.

La voz `sound/pc2/assassin/bow/attack1.wav` está referenciada por el guion masculino pero falta en los recursos locales de PC; queda registrada esa ausencia. Se conservan los otros sonidos disponibles del guion.

Validación: dos clips y 15 reconstrucciones con armaduras, salida y cancelación por protocolo cifrado en ambos modelos a velocidad 100 y 200, controlador a 26 FPS y velocidades 50/100/200, malla, textura, vuelo y regresiones de otros proyectiles. Python: 430 pruebas, 9 omitidas. Pendientes: efecto original de llegada, proyectiles de arqueros remotos, animaciones de espera y desplazamiento con arco y comparación visual en el Samsung.

[APK firmado 1.0.123](entregas/Metin2-Base-Android.apk)

# Android 1.0.122 · Combo de dagas del Ninja

Los dos modelos de Ninja usan los cuatro movimientos básicos de `dualhand_sword` del cliente de PC, con seis contactos: dos en el primer movimiento, dos en el segundo y uno en cada uno de los restantes. Cada contacto tiene su propia ventana MSA y solo puede enviar un impacto; el servidor determina el daño. Se conservan las duraciones GR2 de cada modelo, las distancias de avance MSA, ambas trayectorias de arma y las pistas MSS disponibles.

Se exportan los ocho clips de cada modelo para representar también movimientos recibidos de otros jugadores. La voz `sound/pc2/assassin/dualhand_sword/combo7.wav`, referenciada por el séptimo movimiento masculino, no existe en los recursos originales locales: se registra esa ausencia y se mantienen los demás sonidos de ese guion.

Validación: combo de seis contactos para ambos modelos, rechazo de duplicados y ataques fuera de tiempo, cancelación, protocolo cifrado, 16 clips y 120 reconstrucciones con armaduras. Las pruebas también cubren 26 FPS con velocidad de ataque 200. Siguen pendientes el arco, las secuencias avanzadas del control local, los barridos geométricos `HitPosition` de PC y la comparación visual en el Samsung. El avance sigue usando la interpolación compartida del port.

[APK firmado 1.0.122](entregas/Metin2-Base-Android.apk)

# Android 1.0.121 · Combo de espada del Ninja

El Ninja femenino y masculino usan el combo básico de cuatro golpes de `onehand_sword` del cliente de PC: clips GR2, trayectorias de la mano, ventanas de encadenado e instantes de impacto de MSA y sonidos de MSS. Se conserva la duración distinta del tercer clip masculino. Emboscada también admite espada, como su restricción de armas en PC.

Los siete clips registrados están disponibles para representar combos recibidos de otros jugadores. El control local usa la secuencia básica 1, 2, 3, 4. Los modelos cercanos con espada usan esos clips sin la estela provisional.

Validación: 14 clips, 105 reconstrucciones con armaduras, pruebas de los cuatro impactos y mensajes cifrados para ambos Ninjas, y 424 pruebas de Python (9 omitidas). Falta comprobarlo visualmente en el Samsung. Este hito no completa las dagas, el arco, los combos avanzados del control local ni las colisiones exactas de PC; el barrido de impacto sigue usando el sistema compartido actual.

[APK firmado 1.0.121](entregas/Metin2-Base-Android.apk)

# Android 1.0.76 · Iconos de PC para el Sura

Las cinco habilidades disponibles del Sura usan los iconos de PC y aparecen en el orden de su doctrina. [Hito 176](HITO-176.md).

# Android 1.0.75 · Ataques básicos de otros jugadores

Los jugadores cercanos muestran gestos y estelas cuando encadenan ataques básicos con un arma cuerpo a cuerpo. [Hito 175](HITO-175.md).

# Android 1.0.74 · Estelas distintas para cuatro proyectiles

Los cuatro proyectiles de clase se distinguen por su forma y movimiento durante el vuelo. [Hito 174](HITO-174.md).

# Android 1.0.73 · Salida de proyectiles desde la mano

Los cuatro proyectiles de clase salen desde la pose de la mano al lanzar la habilidad. [Hito 173](HITO-173.md).

# Android 1.0.72 · Proyectiles y objetivos en movimiento

Los cuatro proyectiles de clase corrigen su trayectoria durante el vuelo para acompañar a su objetivo. [Hito 172](HITO-172.md).

# Android 1.0.71 · Sonidos de llegada de proyectiles

Golpe oscuro, Talismán volador y Tiro relámpago reproducen sus sonidos de llegada de PC al terminar el vuelo. [Hito 171](HITO-171.md).

# Android 1.0.70 · Llegada de proyectiles de clase

Flecha de fuego, Golpe oscuro, Talismán volador y Tiro relámpago muestran chispas al final de la trayectoria. [Hito 170](HITO-170.md).

# Android 1.0.69 · Sonidos de preparación de ataques

Las voces y los sonidos de preparación de los ataques de Ninja, Sura y Chamán usan las pistas de PC antes del golpe o lanzamiento. [Hito 169](HITO-169.md).

# Android 1.0.68 · Sonidos de ataque de PC para Ninja, Sura y Chamán

Seis ataques reproducen las muestras de PC en el momento del golpe o la salida del proyectil. [Hito 168](HITO-168.md).

# Android 1.0.67 · Sonido de mejoras de Ninja, Sura y Chamán

Diez mejoras y lanzamientos de apoyo reproducen sus sonidos de PC en el personaje propio y en jugadores cercanos. [Hito 167](HITO-167.md).

# Android 1.0.66 · Animaciones de mejoras de otros guerreros

Aura de espada, Berserk y Cuerpo fuerte reproducen los clips y sonidos de PC en guerreros cercanos. [Hito 166](HITO-166.md).

# Android 1.0.65 · Movimientos de mejoras propias

Android usa los índices de movimiento de PC para las mejoras propias de Guerrero, Ninja y Sura, además del apoyo del Chamán. [Hito 165](HITO-165.md).

# Android 1.0.64 · Índices de ataques ofensivos de PC

Android usa los índices de movimiento por clase y grado para los once ataques ofensivos implementados. [Hito 164](HITO-164.md).

# Android 1.0.63 · Lanzamientos de apoyo del Chamán

Android muestra la preparación y el gesto de Curación y las cinco mejoras del Chamán en jugadores cercanos. [Hito 163](HITO-163.md).

# Android 1.0.62 · Destello al recibir una mejora

Las mejoras nuevas de jugadores cercanos muestran un destello antes del aura persistente. [Hito 162](HITO-162.md).

# Android 1.0.61 · Auras de otros jugadores

Android muestra doce auras de Guerrero, Ninja, Sura y Chamán en los jugadores cercanos que tienen el efecto activo. [Hito 161](HITO-161.md).

# Android 1.0.60 · Sonido remoto de Ninja, Sura y Chamán

Se oyen seis habilidades de otros Ninjas, Suras y Chamanes. El sonido sigue el momento del golpe o del lanzamiento. [Hito 160](HITO-160.md).

# Android 1.0.59 · Preparación de Golpe de espada de otros guerreros

Otros guerreros muestran la preparación de Golpe de espada con la animación, la carga en la mano y el sonido correspondientes. [Hito 159](HITO-159.md).

# Android 1.0.58 · Animaciones de habilidades de otros guerreros

El cuerpo, el arma y la sombra de los guerreros cercanos reproducen las animaciones de Giro de espada, Pulso espiritual, Golpe y Tocón. [Hito 158](HITO-158.md).

# Android 1.0.57 · Sonido de habilidades de otros guerreros

Los efectos sonoros de Giro de espada, Pulso espiritual, Golpe y Tocón se oyen al combatir cerca de otro guerrero. [Hito 157](HITO-157.md).

# Android 1.0.56 · Efectos de área de otros guerreros

Android muestra los efectos de Giro de espada, Pulso espiritual, Golpe y Tocón de otros guerreros cercanos. [Hito 156](HITO-156.md).

# Android 1.0.55 · Ataques cuerpo a cuerpo de otros jugadores

Android muestra la pose y el destello de Emboscada y Golpe de dedo cuando los lanza otro jugador. [Hito 155](HITO-155.md).

# Android 1.0.54 · Proyectiles de otros jugadores

Android muestra los proyectiles de cuatro habilidades que lanzan otros jugadores. [Hito 154](HITO-154.md).

# Android 1.0.53 · Armas y armaduras de otros jugadores

Android muestra el equipo visible de otros jugadores y actualiza el aspecto al cambiarlo. [Hito 153](HITO-153.md).

# Android 1.0.52 · Apoyo del Chamán a aliados

Se pueden seleccionar jugadores cercanos y lanzar habilidades de apoyo sobre los del mismo reino. [Hito 152](HITO-152.md).

# Android 1.0.51 · Curación del Chamán

El Chamán de curación puede recuperar vida y quitar estados negativos con Curación. [Hito 151](HITO-151.md).

# Android 1.0.50 · Habilidades de apoyo del Chamán

Reflejar, Ayuda del Dragón y Ataque se pueden aprender y usar desde Android. [Hito 150](HITO-150.md).

# Android 1.0.49 · Hoja encantada y Protección oscura

El Sura puede activar y desactivar dos habilidades con auras persistentes y coste de maná visible. [Hito 149](HITO-149.md).

# Android 1.0.48 · Sonidos de habilidades ofensivas

Seis sonidos nuevos acompañan los golpes y proyectiles de Ninja, Sura y Chamán. [Hito 148](HITO-148.md).

# Android 1.0.47 · Animaciones corporales de habilidades

Emboscada, Flecha de fuego, Golpe de dedo, Golpe oscuro, Talismán volador y Tiro relámpago ya tienen movimientos corporales propios. [Hito 147](HITO-147.md).

# Android 1.0.46 · Habilidades ofensivas de Ninja, Sura y Chamán

Seis habilidades ofensivas con atajos, recarga y efectos visuales de corte o proyectil. [Hito 146](HITO-146.md).

# Android 1.0.45 · Primeras habilidades de Ninja, Sura y Chamán

Cinco habilidades aprendibles con efectos propios y recarga visible. [Hito 145](HITO-145.md).

# Android 1.0.44 · Selección original y Misiones en Personaje

Misiones como pestaña de Personaje, sin fondo negro en las ventanas ni al viajar, y selección y creación de personaje como en el cliente original. [Hito 144](HITO-144.md).

# Android 1.0.43 · Arte original en ventanas

El inventario, el estado y las habilidades usan el arte original, el arrastre al equipo marca solo la ranura y las bolas de EXP son más pequeñas. [Hito 143](HITO-143.md).

# Android 1.0.42 · Cierre corregido, personaje e inventario

Corregido el cierre al usar habilidades. Personaje y Habilidades en una ventana con pestañas, e inventario más grande y fácil de tocar. [Hito 142](HITO-142.md).

# Android 1.0.41 · Presentación, selección y correcciones

Logotipo original y brasas en la presentación, selección con pedestales y tarjetas, destino con el clic original, daño con animación de entrada, y correcciones en la barra de EXP y al arrastrar objetos. [Hito 141](HITO-141.md).

# Android 1.0.40 · HUD, joystick, EXP and damage

New HUD with portrait and large bars, a wider joystick zone with size and position settings, original EXP orbs and tidier damage numbers. [Milestone 140](HITO-140.md).

# Android 1.0.39 · Interfaz móvil, daño y arrastre

Botones con iconos originales, cifras de daño de Metin2, ataque al acercarse y arrastrar objetos en el inventario. [Hito 139](HITO-139.md).

# Android 1.0.38 · Ataque básico del Ninja con arco

El Ninja puede disparar un arco con flechas equipadas al tocar o mantener pulsado Atacar. [Hito 138](HITO-138.md).

# Android 1.0.37 · Mantener pulsado para atacar

El Ninja, el Sura y el Chamán repiten el ataque básico al mantener pulsado Atacar. [Hito 137](HITO-137.md).

# Android 1.0.36 · Movimiento visual de los ataques básicos

El Ninja, el Sura y el Chamán hacen un avance y giro visuales al ejecutar su ataque básico. [Hito 136](HITO-136.md).

# Android 1.0.35 · Ataque básico del Chamán

El Chamán puede atacar a un enemigo seleccionado con campana o abanico. [Hito 135](HITO-135.md).

# Android 1.0.34 · Ataque básico del Sura

El Sura puede realizar un ataque básico con espada de una mano contra un enemigo seleccionado. [Hito 134](HITO-134.md).

# Android 1.0.33 · Ataque básico del Ninja con dagas

El Ninja puede realizar un ataque básico con dagas contra un enemigo seleccionado. [Hito 133](HITO-133.md).

# Android 1.0.32 · Crear personajes de las cuatro clases

**Crear personaje** permite crear Guerrero, Ninja, Sura y Chamán desde la selección de Android, con vista previa del modelo. [Hito 132](HITO-132.md).

# Android 1.0.31 · Orientación al llegar al objetivo

Al terminar **Acercarse**, el personaje queda orientado hacia el enemigo seleccionado. [Hito 131](HITO-131.md).

# Android 1.0.30 · Detener desde el panel del objetivo

**Acercarse** cambia a **Detener** en el panel del enemigo mientras la ruta está activa. [Hito 130](HITO-130.md).

# Android 1.0.29 · Acercamiento a objetivos en movimiento

**Acercarse** actualiza la ruta si el enemigo seleccionado se desplaza durante el recorrido. [Hito 129](HITO-129.md).

# Android 1.0.28 · Acercarse al objetivo

**Acercarse** traza una ruta hacia el enemigo o Metin seleccionado para quedar a distancia de espada. [Hito 128](HITO-128.md).

# Android 1.0.27 · Mirar al objetivo

**Mirar** orienta la cámara hacia el enemigo o Metin seleccionado. [Hito 127](HITO-127.md).

# Android 1.0.26 · Siguiente objetivo a la vista

**Siguiente** recorre los enemigos cercanos que están a la vista de la cámara. [Hito 126](HITO-126.md).

# Android 1.0.25 · Siguiente objetivo de combate

El panel del enemigo o Metin incluye un botón Siguiente para recorrer objetivos cercanos. [Hito 125](HITO-125.md).

# Android 1.0.24 · Aviso de ataque sin contacto

«Sin contacto» indica que el barrido de la espada no encontró un enemigo al que golpear. [Hito 124](HITO-124.md).

# Android 1.0.23 · Ajuste de giro asistido

**Ajustes → Giro asistido al atacar** permite desactivar el giro automático hacia el enemigo seleccionado. [Hito 123](HITO-123.md).

# Android 1.0.22 · Prioridad del objetivo seleccionado

El ataque asistido da prioridad al enemigo seleccionado si sigue dentro del barrido de la espada. [Hito 122](HITO-122.md).

# Android 1.0.21 · Giro asistido al atacar

Al pulsar Atacar con el joystick en reposo, el personaje puede girar hacia el enemigo seleccionado aunque esté detrás. [Hito 121](HITO-121.md).

# Android 1.0.20 · Aviso de objetivo derrotado

El cliente muestra «Objetivo derrotado» cuando el servidor confirma la caída del objetivo de combate. [Hito 120](HITO-120.md).

# Android 1.0.19 · Aviso de obstáculos en combate

El panel del objetivo muestra «Obstáculo» cuando una estructura o un árbol bloquea la línea directa hacia un enemigo cercano. [Hito 119](HITO-119.md).

# Android 1.0.18 · Alcance del ataque básico

El panel del objetivo indica «Al alcance» o «Acércate» según la distancia y la espada equipada. [Hito 118](HITO-118.md).

# Android 1.0.17 · Anillo del objetivo de combate

Un anillo coral señala en el terreno al enemigo o Metin seleccionado. [Hito 117](HITO-117.md).

# Android 1.0.16 · Indicador de vida perdida

La barra del objetivo muestra brevemente en ámbar la vida que acaba de perder. [Hito 116](HITO-116.md).

# Android 1.0.15 · Porcentaje de vida del objetivo

El panel superior muestra el porcentaje de vida junto con la barra del objetivo. [Hito 115](HITO-115.md).

# Android 1.0.14 · Avisos de fallos y bloqueos

El combate muestra «Falló» o «Bloqueado» cuando el servidor confirma ese resultado. [Hito 114](HITO-114.md).

# Android 1.0.13 · Llegada de las bolitas de experiencia

Cuando llega la última bolita de experiencia, aparece un destello dorado breve sobre el personaje. [Hito 113](HITO-113.md).

# Android 1.0.12 · Etiqueta de golpes críticos

Los golpes críticos muestran una etiqueta «Crítico» encima de la cifra, tanto al atacar como al recibir daño. [Hito 112](HITO-112.md).

# Android 1.0.11 · Separación de números de daño

Los números buscan espacio libre al aparecer para que los golpes seguidos se distingan mejor. [Hito 111](HITO-111.md).

# Android 1.0.10 · Visibilidad de los números de daño

**Ajustes → Números de daño** permite elegir qué cifras aparecen durante el combate. [Hito 110](HITO-110.md).

# Android 1.0.9 · Marcador del botín elegido

Un anillo verde señala el objeto del suelo mientras te acercas a recogerlo. [Hito 109](HITO-109.md).

# Android 1.0.8 · Filtro de botín disponible

**Recoger → Solo disponibles** oculta los objetos reservados para otros jugadores. [Hito 108](HITO-108.md).

# Android 1.0.7 · Detener el acercamiento al botín

**Detener** devuelve el control durante un acercamiento. El HUD muestra el objeto y su distancia. [Hito 107](HITO-107.md).

# Android 1.0.6 · Recoger el botín más cercano

**Recoger → Más cercano** selecciona el objeto disponible más próximo y lo recoge o inicia el acercamiento. [Hito 106](HITO-106.md).

# Android 1.0.5 · Historial de botín

**Recoger → Historial** muestra las últimas recogidas confirmadas de objetos y Yang en el mapa. [Hito 105](HITO-105.md).

# Android 1.0.4 · Chat ampliable

**Ampliar** muestra más mensajes del historial y ajusta el panel al espacio que deja el teclado. [Hito 104](HITO-104.md).

# Android 1.0.3 · Deslizar el historial del chat

Desliza sobre los mensajes del mapa para leer el historial o regresar a los más recientes. [Hito 103](HITO-103.md).

# Android 1.0.2 · Hora de recepción en el chat

El chat del mapa muestra la hora local de cada mensaje. El botón **Hora** oculta o recupera esa columna. [Hito 102](HITO-102.md).

# Android 1.0.1 · Dirección del siguiente punto de misión

El HUD indica hacia dónde mirar cuando el siguiente anillo de la ruta queda fuera de vista. [Hito 101](HITO-101.md).

# Android 1.0.0 · Guía visual de rutas de misión

Un anillo dorado marca en el terreno el siguiente punto de paso de la ruta. [Hito 100](HITO-100.md).

# Android 0.99.0 · Distancia en rutas de misión

El aviso de ruta muestra la distancia estimada que falta para llegar al objetivo o al portal del mapa actual. [Hito 99](HITO-99.md).

# Android 0.98.0 · Acceso directo a objetivos de misión

El panel de la misión fijada permite abrir **Objetivos** directamente desde el HUD. [Hito 98](HITO-98.md).

# Android 0.97.0 · Seguimiento de misiones

**Fijar** muestra una misión activa y su progreso bajo los botones del personaje. [Hito 97](HITO-97.md).

# Android 0.96.0 · Filtros del diario de misiones

En **Personaje → Misiones**, las pestañas **Todas**, **Activas** y **Cartas** muestran cuántas entradas contiene cada vista. [Hito 96](HITO-96.md).

# Android 0.95.0 · Búsqueda en inventario

**Buscar objeto** encuentra nombres entre las páginas de la mochila y se combina con el filtro de categoría. [Hito 95](HITO-95.md).

# Android 0.94.0 · Filtros de inventario

El botón **Ver** alterna entre Todo, Equipo y Consumibles y muestra las coincidencias de cada página. [Hito 94](HITO-94.md).

# Android 0.93.0 · Comparar equipo

El inventario muestra juntos el nivel mínimo y los bonos añadidos de una pieza de la mochila y la equipada. [Hito 93](HITO-93.md).

# Android 0.92.0 · Detener un recorrido

El botón **Detener** muestra la distancia restante en las rutas por toque. [Hito 92](HITO-92.md).

# Android 0.91.0 · Distancia al objetivo

El panel de un enemigo o NPC seleccionado muestra la distancia y lo orienta cuando sale del encuadre. [Hito 91](HITO-91.md).

# Android 0.90.0 · Brújula

El HUD indica hacia dónde mira la cámara con puntos cardinales y grados. [Hito 90](HITO-90.md).

# Android 0.89.0 · Movimiento por toque configurable

**Ajustes** permite desactivar el movimiento por toque en el suelo. [Hito 89](HITO-89.md).

# Android 0.88.0 · Confirmación de botín

Tras recoger, Android indica el objeto recibido y las unidades o el Yang confirmado por el servidor. [Hito 88](HITO-88.md).

# Android 0.87.0 · Daño recibido y vida baja

El daño que recibe tu personaje se distingue en rojo. El HUD muestra un aviso al quedar al 25 % de vida o menos. [Hito 87](HITO-87.md).

# Android 0.86.0 · Marcador de destino

Tocar el suelo muestra dónde terminará la ruta del personaje. [Hito 86](HITO-86.md).

# Android 0.85.0 · Pociones rápidas

Los accesos **Vida** y **Maná** permiten usar una poción de la mochila desde la partida. [Hito 85](HITO-85.md).

# Android 0.84.0 · Vibración de combate

**Ajustes** permite activar un pulso al confirmar daño, con una respuesta más marcada para críticos. [Hito 84](HITO-84.md).

# Android 0.83.0 · Centrar cámara

El botón **Centrar cámara** alinea la vista detrás del personaje y recupera el zoom inicial. [Hito 83](HITO-83.md).

# Android 0.82.0 · Modo zurdo

En **Ajustes** puedes poner el joystick a la derecha y las acciones de combate a la izquierda. [Hito 82](HITO-82.md).

# Android 0.81.0 · Historial del chat del mapa

**Chat** muestra los mensajes pendientes y conserva tu posición cuando llegan mensajes mientras lees el historial. [Hito 81](HITO-81.md).

# Android 0.80.0 · Audio y cámara

**Ajustes** permite regular el volumen de la música y de los efectos por separado y configurar la sensibilidad de cámara. Los tres valores se guardan en el teléfono. [Hito 79](HITO-79.md) · [Hito 80](HITO-80.md).

# Android 0.78.0 — Combate, bolitas de EXP y ajustes

El daño aparece sobre el objetivo y los críticos se distinguen por tamaño y color. Las bolitas de EXP vuelan hacia el personaje. **Ajustes** reúne Volver, Caminar/Correr y el tamaño del HUD. [Detalles](HITO-78.md).

# Android 0.77.0 — Presentación y selección 3D

El título animado presenta el acceso, los personajes se eligen tocando sus modelos 3D y **Entrar** enlaza la selección con el mundo mediante un fundido. [Detalles](HITO-77.md).

# Android 0.76.0 — Daño, experiencia y chat del mapa

Los golpes muestran daño flotante con críticos más grandes. Las cuatro esferas de EXP se llenan con una transición y muestran la ganancia confirmada. **Chat** abre la conversación del mapa con el teclado Android. [Cambios y pruebas](HITO-76.md).

# Android 0.75.0 — Proyectil de otros guerreros

Android muestra el proyectil básico de Golpe de espada de otros guerreros con su estela e impacto. [Cambios y pruebas](HITO-75.md).

# Android 0.74.0 — Carga, estela e impacto de Golpe de espada

Golpe de espada muestra el brillo en la mano antes de salir, una estela azul durante el vuelo y una ráfaga al llegar al objetivo. Los hitos 73 y 74 se entregan en el mismo APK. [Carga](HITO-73.md) · [Estela e impacto](HITO-74.md).

# Android 0.72.0 — Audio, avance del ataque y HUD superior

Se agregó música de PC para el acceso, la selección y los mapas disponibles, además del audio de los combos y habilidades del guerrero. El ataque normal avanza en la dirección del personaje y el HUD se ancla arriba a la izquierda del área segura de Android. [Cambios y pruebas](HITO-72.md).

# Android 0.71.0 — Proyectil de Golpe de espada

Golpe de espada muestra el proyectil original desde la mano del personaje hasta el objetivo. Incluye los sonidos originales del guerrero y la guerrera. [Cambios y pruebas](HITO-71.md).

# Android 0.70.0 — Golpe de espada

La doctrina mental del guerrero incluye Golpe de espada con su animación e icono originales y el protocolo de disparo a distancia. Su acceso aparece al aprenderla. [Cambios y pruebas](HITO-70.md).

# Android 0.69.0 — Efectos y sonido de Tocón

La animación básica de Tocón usa cuatro emisores de PC y los sonidos originales del guerrero y la guerrera. El efecto se verificó fuera de pantalla. Queda la prueba durante una partida en el Samsung. [Cambios y pruebas](HITO-69.md).

# Android 0.68.0 — Tocón

El guerrero mental ya puede aprender Tocón en **Habilidades**. Su icono original aparece en el arco del ataque al aprenderlo. El golpe afecta a los enemigos cercanos al guerrero y puede aturdirlos. [Cambios y pruebas](HITO-68.md).

# Android 0.67.0 — Descarga de Golpe

Golpe muestra tres ondas de avance y las chispas de PC siguiendo la animación del guerrero o la guerrera. Se verificó el efecto fuera de pantalla en el renderizador de Android. Queda verlo en una partida en Samsung. [Cambios y pruebas](HITO-67.md).

# Android 0.66.0 — HUD original y ataque mantenido

El HUD horizontal de PC se muestra arriba. El arco del ataque contiene las habilidades aprendidas. Mantener pulsado el botón encadena golpes en la dirección del guerrero, incluso al aire. [Cambios y pruebas](HITO-66.md).

# Android 0.65.0 — Controles, cámara y combo

La vida y el maná se agrupan sobre la EXP. El ataque normal tiene un botón principal con las habilidades en arco. Se reubicó la palanca y se suavizaron el giro y el zoom. Los golpes del combo enlazan cuerpo, arma y sombra. Queda la prueba táctil en Samsung. [Cambios y pruebas](HITO-65.md).

# Android 0.64.0 — Golpe

La doctrina mental del guerrero ya incluye Golpe. La habilidad conserva el icono, la animación y las tres zonas frontales de PC. La LAN confirmó el consumo de maná y el daño con la Guja. Quedan los efectos de la descarga y la revisión en Samsung. [Cambios y pruebas](HITO-64.md).

# Android 0.63.0 — Partículas de Pulso espiritual

Pulso espiritual ahora muestra la carga en el torso y la descarga hacia delante con los cinco emisores y las cuatro texturas de PC. Se verificaron ambos personajes y los anillos de Giro en el renderizador GLES fuera de pantalla. Queda la prueba en una partida en el Samsung. [Cambios y pruebas](HITO-63.md).

# Android 0.62.0 — Pulso espiritual

El guerrero y la guerrera de doctrina mental pueden aprender y usar Pulso espiritual. Conserva el icono y la animación de PC, ajusta la distancia al enemigo y alcanza hasta cuatro blancos delante. La LAN confirmó el aprendizaje, el maná y el daño con la Guja. Quedan los efectos de partículas y la revisión en Samsung. [Cambios y pruebas](HITO-62.md).

# Android 0.61.0 — Habilidades con armas de dos manos

Aura de espada y Giro de espada aceptan armas de dos manos. Giro reajusta la ruta hacia enemigos en movimiento y prioriza al objetivo seleccionado dentro del radio. La LAN confirmó el aumento de ataque de Aura y el daño de Giro con la Guja +0. Queda la prueba física en Samsung. [Cambios y pruebas](HITO-61.md).

# Android 0.60.0 — Combate con armas de dos manos

El guerrero y la guerrera pueden usar **Atacar** con un arma de dos manos. El personaje conserva el acercamiento al objetivo y encadena hasta cuatro golpes con las animaciones y los tiempos de impacto originales. En el Samsung se confirmó el primer golpe y su daño en la LAN. [Cambios y pruebas](HITO-60.md).

# Android 0.59.0 — Persecución y primer golpe

Los mobs recorren el trayecto que anuncia el servidor antes del ataque. El guerrero recalcula la ruta hacia un objetivo en movimiento e inicia el golpe al entrar en alcance. En la LAN se verificaron las posiciones intermedias, el ataque del Tigre Blanco y el daño recibido. Queda la prueba visual y táctil en Samsung. [Cambios y comandos](HITO-59.md).

# Android 0.58.0 — Vetas de mineral

Jayang, Bokjung y Bakra incorporan siete vetas con modelos, texturas y nombres originales. La prueba cifrada local confirmó selección sin barra de vida y retirada del objetivo al desaparecer la veta. Quedan pendientes la selección en LAN con vetas activas, la animación del pico, la prueba de extracción y la revisión en Samsung. [Cambios y comandos](HITO-58.md).

# Android 0.57.0 — Guardias y pescadores

Se añadieron cinco modelos originales para los guardias de Bokjung y Bakra y los capitanes y pescadores de las capitales. La LAN confirmó la selección de los tres guardias nuevos y del Pescador de Shinsoo, además de la tienda premium de ambas segundas ciudades. Compilan PC y Android. Queda la revisión visual en Samsung. [Cambios y comandos](HITO-57.md).

# Android 0.56.0 — Bokjung y Bakra

Se incorporaron las segundas ciudades de Chunjo y Jinno con los mapas originales de PC. La LAN confirmó los cuatro cruces y la posición guardada al volver a entrar. El cliente compartido también abre el canal correcto al seleccionar a un personaje guardado en otro proceso. Compilan PC y Android ARM64/x86_64. Queda la revisión visual y táctil en Samsung. [Cambios y comandos](HITO-56.md).

# Hito 47 — Cambio de mapa, Android 0.47.0

Android ya sabe abrir el canal de destino, recuperar el mismo personaje y cargar un mapa incluido. La prueba LAN completó en el núcleo compartido el portal real de regreso a Shinsoo. Quedan Ciudad 2, la reanudación de rutas de misión y la prueba visual en el Samsung. [Cambios y comandos](HITO-47.md).

# Hito 46 — Ir al objetivo, Android 0.46.0

En **Personaje → Misiones → Objetivos**, Android puede seguir las rutas del servidor dentro del mapa actual. La prueba LAN recibió la ruta al Biólogo y confirmó el movimiento y parada del primer tramo. Compilan PC y ambas arquitecturas Android. Queda pendiente la prueba en el Samsung y el cruce automático entre mapas. [Cambios y comandos](HITO-46.md).

# Hito 45 — Diario de misiones, Android 0.45.0

**Personaje → Misiones** abre el diario con las cartas y el progreso del servidor. La prueba LAN confirmó la recepción, lectura y cierre de la misión de los cinco guardianes. Compilan PC, ARM64 y x86_64. Queda pendiente la revisión en Samsung. [Cambios y comandos](HITO-45.md).

# Hito 44 — Ventana de personaje, Android 0.44.0

Ventana de personaje con arte original y asignación de VIT, INT, STR y DEX confirmada por el servidor. Compilan PC, ARM64 y x86_64. La prueba LAN desde el cliente compartido confirmó las cuatro mejoras, el límite base de 250 y la persistencia al volver a entrar. Pendiente la revisión táctil y visual en Samsung. [Cambios y comandos](HITO-44.md).

# Hito 43 — Android 0.43.0 instalado y probado

HUD con nivel, vida, maná, resistencia y las cuatro esferas de EXP del arte original. Usa puntos reales del servidor, respeta los márgenes del sistema Android y se borra al salir del personaje. Los 1.549 recursos anteriores permanecen idénticos; sólo se añaden cuatro etiquetas españolas.

Pasaron 70 contratos compartidos, 410 pruebas Python y una omitida, 22 contratos ARM64, 116 ELF y tres recreaciones de actividad. PC completo y ambas arquitecturas Android compilan. Las pruebas en Samsung confirmaron curación HP/SP, experiencia ganada, muerte, reaparición, recogida y persistencia; las cuentas temporales quedaron retiradas.

[Cambios y comandos](HITO-43.md), [evidencia](verificacion/hito-43.json) y [entrega](entregas/hito-43/LEEME.md). Próximo paso: ventana de personaje y atributos. Otras clases, mapas y sistemas siguen pendientes para la versión 1.0.

# Hito 42 — Android 0.42.0 instalado y probado

Se puede rematar a un enemigo cuya barra marca 0 %, conservando la confirmación de muerte del servidor. También se reconoce su muerte cuando el servidor quita primero la selección, con control de duplicados y de reutilización del identificador.

Jabalí, oso y tigre pasaron ataque, reacción y muerte con sus recursos originales. Los casos por especie usan personajes QA preparados; la recogida, muerte, reaparición y persistencia se comprobaron aparte con un personaje ordinario de nivel 1. Se revisaron dieciséis capturas y quedaron retiradas las cuentas temporales y su puerta QA.

Pasaron 69 contratos compartidos, 408 pruebas Python (una omitida), 20 contratos ARM64 y tres recreaciones de actividad. PC y Android ARM64/x86_64 compilan. [Cambios y comandos](HITO-42.md), [verificación](verificacion/hito-42.json) y [entrega](entregas/hito-42/LEEME.md). Continúan pendientes otras familias, clases, mapas y sistemas del juego.

# Hito 41 — Android 0.41.0 instalado y probado

Android muestra ahora herrero, alquimista, jabalí, oso y tigre con sus recursos originales. El catálogo pasa a 10 modelos y 38 animaciones, con 69 aliases y 66 nombres españoles. Se conservan los 17 clips anteriores y el límite de 64 MiB; se midieron aproximadamente 27,3 MiB de GPU para los actores.

También se corrige el tinte verdoso de personajes y animales: lectura RGB555 y conversión ARGB idénticas a PC, contrastadas con el código nativo y D3DXCOLOR para las 65.536 palabras posibles. Los ataques y movimientos ausentes usan únicamente las variantes originales disponibles.

Pasaron 69 contratos compartidos, 403 pruebas Python con una adicional omitida por el entorno, 19 contratos nativos y 116 ELF. PC y Android ARM64/x86_64 compilan. Las cinco incorporaciones se observaron en Samsung; combate, recogida, muerte, reanudación, persistencia y tres recreaciones de actividad pasaron. Quedaron retiradas las cuentas QA y se auditó también la recuperación de un intento interrumpido por USB.

[Cambios y comandos](HITO-41.md), [verificación](verificacion/hito-41.json) y [entrega](entregas/hito-41/LEEME.md). Quedan otras familias y apariencias, más clases/habilidades con prueba física, monturas y sistemas del juego. La observación de esta fase no demuestra cada transición de combate de cada especie nueva.

# Hito 40 — Android 0.40.0 instalado y probado

Se retoma la 0.39.0 de Kimi conservando sus mejoras de sombras, iluminación, árboles, oclusión, combate y drops visibles. El catálogo de armas obtiene los huesos del script nativo y se reexportó con los fuentes actuales: sus 168 archivos y los 41 archivos de drops conservan exactamente los bytes anteriores. La dependencia actual de armas se incluye en las fuentes para trasladar el proyecto.

Pasaron 68 contratos compartidos, 399 pruebas Python, 18 contratos nativos en Samsung y la auditoría de 116 ELF. PC completo y Android ARM64/x86_64 compilan. La prueba física confirmó interfaz, teclado, combate, recogida, muerte, reanudación y persistencia; también pasaron tres recreaciones de actividad. Se retiraron las dos cuentas QA, personajes, índices, cachés y puerta temporal.

La APK 0.39.0 de Kimi queda conservada en `entregas/hito-39/`. La entrega actual y su recibo están en `entregas/hito-40/`. [Cambios y comandos](HITO-40.md), [verificación](verificacion/hito-40.json). La base compartida PC/Android continúa en desarrollo: faltan más clases y familias de actores, monturas y contenido del mundo. La transición concreta de acercamiento enemigo del hito 39 tiene contratos CPU; esta prueba no demuestra por sí sola esa transición exacta.

Los estados de los hitos anteriores se conservan como historial. La limpieza pendiente mencionada en el hito 38 fue comprobada posteriormente en el hito 39.


# Hito 39 - Continuidad de enemigos y drops visibles, Android 0.39.0

Los ataques y combos enemigos conservan el acercamiento hacia el destino recibido, incluso cuando cambia, y retrasan el golpe hasta la llegada en lugar de saltar instantáneamente. Android dibuja los objetos del suelo con sus modelos originales, Yang y bolsa de respaldo, y los retira al recibir DEL. Pasaron 68 contratos CTest, compilación PC/Android y auditoría de 116 ELF. La suite Python registró 388 pruebas aprobadas y un fallo externo de procedencia de armas (389 en total). APK 0.39.0 instalado en Samsung SM-S731B: un nuevo pase físico completo confirmó combo, drops dibujados, recogida, DEL visual, muerte, reanudación y reingreso. El inventario aumentó de 43 a 44 objetos, los drops visibles bajaron de 2 a 1 y las dos cuentas QA quedaron eliminadas junto con sus cachés. La ruta específica de acercamiento `FUNC_ATTACK`/`FUNC_COMBO` queda acreditada por CTest, no por una captura física específica. [Cambios, verificación y limitaciones](HITO-39.md).

# Hito 38 - Balanceo SpeedTree por viento, Android 0.38.0

Android recupera la ruta GPU original de cuatro matrices y pesos por vértice para balancear ramas y hojas, conservando LOD, texturas y colisiones. Pasaron 68 contratos CTest, compilación PC/Android, auditoría de árboles y 116 ELF, prueba física de desplazamiento real con cámara/personaje fijos, regresión LAN, contratos nativos y tres recreaciones. La suite Python registró 379 pruebas aprobadas y un fallo externo de procedencia de `playersettingmodule.py`; no se alteró su manifiesto. APK 0.38.0 instalado en Samsung SM-S731B. Un intento posterior de cambiar el encuadre quedó interrumpido por desconexión ADB y su limpieza QA final está pendiente de reconexión. [Cambios, mediciones, comandos y limitaciones](HITO-38.md).

# Hito 37 - Oclusión conservadora de edificios, Android 0.37.0

Android usa consultas GLES3 contra profundidad real para omitir edificios opacos totalmente ocultos, sin convertir AABB en oclusores ni cambiar la pasada transparente. La vista A1 medida pasó de 151 a 88 draw calls (−41,72 %) y de 128 a 22 instancias (−82,81 %), con 106 oclusiones y los 601 objetos contabilizados. FPS 132,52 → 134,60: variación no concluyente. Pasaron 67 contratos CTest, 345 pruebas Python, PC/Android, regresión LAN, capturas, tres recreaciones y limpieza QA. APK 0.37.0 instalado en Samsung SM-S731B. [Cambios, mediciones y comandos](HITO-37.md).

# Hito 36 - LOD SpeedTree por distancia, Android 0.36.0

Los 16 modelos de árboles incorporan seis niveles discretos exportados del SDK, con umbrales originales y selección por la cámara real. LOD0 y las colisiones conservan su equivalencia; PC mantiene su renderer nativo. Pasaron 66 contratos CTest, 337 pruebas Python, compilación PC/Android y auditoría de 116 ELF. El APK 0.36.0 está instalado en el Samsung SM-S731B: la prueba LAN confirmó transiciones y una reducción de índices por instancia del 6,37 %, capturas revisadas, tres recreaciones de actividad y limpieza QA completa. No se midió FPS. [Cambios, comandos y alcance](HITO-36.md).

# Hito 35 - Iluminación original compartida, Android 0.35.0

Edificios, protagonista, arma, armaduras, NPC y enemigos compatibles usan los dos roles originales `DirectionalLight/Background` y `DirectionalLight/Character`, con material MSENV común y cálculo C++/GLES equivalente. Se conservan tinte bajo sombra, sombras dinámicas y niebla; los árboles no reciben una segunda multiplicación. Pasaron 66 contratos CTest, 334 pruebas Python, 18 contratos nativos, compilación PC/Android y auditoría de 116 ELF. El APK 0.35.0 está instalado en el Samsung SM-S731B: LAN en ciudad, combate y orilla, capturas revisadas, arranque y tres recreaciones de actividad aprobados, con limpieza QA completa. [Cambios, comandos y alcance](HITO-35.md).

# Hito 34 - Sombras sobre objetos y tinte de actores, Android 0.34.0

Los edificios y objetos ya reciben las sombras animadas; personaje, arma, NPC y enemigos compatibles adoptan el tinte original de las celdas bajo sombra. Se incorporan 60 celdas RGB565 de tres ciudades con carga por ventana y sin cambiar los recursos originales. Pasaron 66 contratos compartidos, 325 pruebas Python, compilación PC/Android y auditoría de 116 ELF. El APK 0.34.0 está instalado en el Samsung SM-S731B: arranque y escenas de ciudad, combate y orilla aprobados, capturas revisadas y limpieza QA completa. Una prueba controlada posterior confirmó visualmente una silueta dinámica sobre una muralla y pasó el contrato nativo ARM64. [Cambios, comandos y alcance](HITO-34.md).

# Hito 33 - Sombras dinámicas, Android 0.33.0

Siluetas animadas del personaje, arma equipada y NPC/enemigos compatibles, proyectadas sobre el terreno con los parámetros originales de PC. Se reutilizan las poses existentes; la textura RGB565 y la profundidad D16 de 512 suman 1 MiB. Lectura de GPU verificada en ciudad, combate y orilla, con borde blanco y sin errores. 64 contratos compartidos, 246 pruebas Python y 18 contratos nativos. PC completo y ambas arquitecturas Android compilan; versión instalada y probada en Samsung. [Cambios y comandos](HITO-33.md), verificacion/hito-33.json y entregas/hito-33/. Siguen pendientes recepción de sombras en edificios, color de actores bajo sombra, otras clases, monturas y más mapas.

# Hito 32 - Sombras del terreno, Android 0.32.0

Sombras precalculadas de las tres ciudades con sesenta texturas originales, luz y material del entorno, y niebla blanca en el paso de sombras como en PC. Se reutiliza la geometría y la ventana de terreno dentro de 64 MiB. 61 contratos compartidos, 234 pruebas Python y 17 contratos nativos; PC completo y ambas arquitecturas Android compilan. Prueba LAN y visual en Samsung. [Cambios y comandos](HITO-32.md), verificacion/hito-32.json y entregas/hito-32/. Siguen pendientes sombras dinámicas y color de actores bajo sombra, iluminación completa, LOD, oclusión, más clases y mapas.

# Hito 31 - Agua original, Android 0.31.0

Agua de las tres ciudades con alturas originales, treinta texturas animadas, transparencia de las orillas y movimiento vertical. C++ compartido para PC/Android y renderer GLES con ventana de celdas y presupuesto de memoria. 58 contratos compartidos, 222 pruebas Python y 16 contratos nativos; prueba LAN, cámara y río en Samsung. PC completo y ambas arquitecturas Android compilan. [Cambios y comandos](HITO-31.md), verificacion/hito-31.json y entregas/hito-31/. Siguen pendientes sombras sobre el terreno, iluminación, detalle de árboles distantes, oclusión y colisiones entre actores, más clases y mapas.

# Hito 30 - Árboles originales, Android 0.30.0

16 modelos y 981 árboles originales en las tres ciudades, con sus texturas, hojas orientadas a cámara, recorte alfa, sombra interna y niebla. Colisiones originales conectadas al movimiento y la cámara. 55 contratos compartidos, 210 pruebas Python y 15 contratos nativos; LAN y trece capturas revisadas en Samsung. PC y ambas arquitecturas Android compilan. [Cambios y comandos](HITO-30.md), verificacion/hito-30.json y entregas/hito-30/. Siguen pendientes agua, sombras sobre el terreno, detalle de árboles distantes, balanceo y colisiones entre actores.

# Hito 29 - Colisiones originales, Android 0.29.0

Colisiones de edificios y objetos conectadas al movimiento con palanca y las rutas; alturas originales de estructuras y camara que se acerca ante las paredes y recupera el zoom. Corregido el inicio simultaneo de Python al recrear la actividad. 53 contratos compartidos, 198 pruebas Python y 14 contratos nativos; LAN y diez capturas revisadas en Samsung. PC completo y ambas arquitecturas Android compiladas. [Cambios y comandos](HITO-29.md), `verificacion/hito-29.json` y `entregas/hito-29/`. Siguen pendientes arboles, agua, sombras, oclusion y colisiones entre actores.

# Hito 28 - Objetos originales, Android 0.28.0

Edificios, muros, rocas y objetos estaticos de las tres ciudades: 208 modelos y 2054 colocaciones originales. Mallas y texturas compartidas, instancias, descarte por volumen y niebla. Esta fase es visual; colisiones detalladas de objetos y camara siguen pendientes. [Cambios y comandos](HITO-28.md), `verificacion/hito-28.json` y `entregas/hito-28/`.

# Hito 27 - Niebla original, Android 0.27.0

Niebla por reino sobre terreno, NPC, enemigos, personaje y arma equipada, con formula y parametros originales. Se conserva el cielo de Hito 26. Base compartida PC/Android. Detalles y comandos: [HITO-27.md](HITO-27.md). Prueba y entrega: `verificacion/hito-27.json` y `entregas/hito-27/`.

# Hito 26 - Skybox original, Android 0.26.0

Cielos A1/B1/C1 con sus colores originales y nubes animadas. Geometria y lectura compartidas PC/Android; renderer Android adaptado a la camara real. Inclinar hacia arriba permite ver el horizonte. Detalles y comandos: [HITO-26.md](HITO-26.md). Prueba y entrega: `verificacion/hito-26.json` y `entregas/hito-26/`.

# Metin2: proyecto fuente para PC y Android

**Hito 25, Android 0.25.0 instalado y probado:** perros y lobos incorporan ataques, reacción y muerte originales. Los cuerpos permanecen hasta la retirada del servidor; el descarte usa el volumen completo y estabiliza qué actores permanecen en pantalla. La prueba del Samsung confirmó un ataque real, daño recibido y cadáveres visibles, con limpieza de las dos cuentas QA. Pasaron 43 contratos, 156 comprobaciones Python, nueve contratos nativos, cinco capturas revisadas y auditoría de 57 fuentes originales. PC y Android ARM64/x86_64 compilan. Consulta [HITO-25.md](HITO-25.md), `verificacion/hito-25.json` y [la entrega](entregas/hito-25/LEEME.md). Faltan otras familias de mobs, habilidades especiales, derribos y empuje completo.

**Hito 24, Android 0.24.0 instalado y probado:** anillos originales de Giro, con dos emisores MSE, curvas de tamaño/alfa, rotación y desvanecimiento. La captura del Samsung muestra el anillo; las posteriores confirman que desaparece. Se conservan daño real, aprendizaje y recarga de Giro. Pasaron 42 contratos, 138 comprobaciones Python, seis contratos nativos, nueve capturas revisadas y limpieza de las dos cuentas QA. PC completo, ARM64/x86_64 y 116 ELF auditados. Consulta [HITO-24.md](HITO-24.md), `verificacion/hito-24.json` y [la entrega](entregas/hito-24/LEEME.md). Siguen pendientes el MSE del filo, otros tipos de efectos, habilidades/clases y mundo completo.

**Hito 23, Android 0.23.0 instalado y probado:** Giro de espada corporal con tercer botón e icono original, aprendizaje con puntos, selección/acercamiento y ataque circular. El Samsung confirmó un lanzamiento con doce solicitudes a enemigos distintos, daño real, maná, 236 dibujados con cuerpo/arma sincronizados y bloqueo durante la recarga, sin ataques básicos. Una nueva conexión conservó el nivel de Giro y los puntos restantes. Aura/Berserk pasaron la regresión; se retiraron los dos personajes temporales, cuentas, índices, cachés y puerta QA. Pasaron 40 contratos, 130 comprobaciones Python, cinco contratos nativos, nueve capturas revisadas, PC completo, ARM64/x86_64 y 116 ELF. Consulta [HITO-23.md](HITO-23.md), `verificacion/hito-23.json` y [la entrega](entregas/hito-23/LEEME.md). Barrido del arma, efectos MSE, otros ataques/clases y mundo completo siguen pendientes.

**Hito 22, Android 0.22.0 instalado y probado:** Aura de espada, Berserk y Cuerpo fuerte con iconos/animaciones originales, botones táctiles y entrenamiento con puntos. El Samsung confirmó efectos, maná, estadísticas y cuerpo/arma sincronizados. La reentrada conservó niveles y los buffs de Berserk/Cuerpo fuerte; Aura termina al salir por la regla original del arma. Pasaron 38 contratos, 122 comprobaciones Python, cuatro contratos nativos, siete capturas revisadas, PC completo, ARM64/x86_64 y 116 ELF. Los dos personajes QA y sus cachés se retiraron por protocolo. Consulta [HITO-22.md](HITO-22.md), `verificacion/hito-22.json` y [la entrega](entregas/hito-22/LEEME.md). Selección móvil de doctrina, libros, habilidades ofensivas, otras clases y efectos MSE siguen pendientes. Los registros siguientes conservan las entregas anteriores.

**Hito 21, Android 0.21.0 instalado y probado:** palanca izquierda y botones fijos de ataque/objetivo, usando el atlas original de la barra del juego. Movimiento relativo a la cámara, zona central, parada al soltar, colisión del terreno y dedos independientes para mover/atacar/girar/hacer zoom. La prueba física confirma movimiento con una nueva posición recibida del servidor, cancelación por inventario, cambio/selección automática de objetivo y combo real con otro dedo. Pasaron 36 contratos y 114 comprobaciones Python, tres contratos nativos del Samsung, PC completo, ARM64/x86_64 y 116 ELF. Consulta [HITO-21.md](HITO-21.md), `verificacion/hito-21.json` y [la entrega](entregas/hito-21/LEEME.md). Habilidades, ejes analógicos de mando y mundo completo siguen pendientes. Los registros siguientes describen versiones anteriores.

**Hito 20, Android 0.20.0:** recogida de objetos cercanos con acercamiento por ruta y resurrección en el lugar, usando ventanas y botones originales. La muerte conserva la conexión; la vida y las recompensas se confirman con datos del servidor. La verificación incluye recogida natural, rechazo de reinicio temprano, muerte/resurrección y comparación del inventario completo en una nueva sesión. Consulta [HITO-20.md](HITO-20.md), `verificacion/hito-20.json` y [la entrega](entregas/hito-20/LEEME.md). Compilan PC y Android ARM64/x86_64; 35 contratos compartidos y 106 comprobaciones Python. Reinicio en ciudad, modelos de objetos del suelo, reparto de grupo, habilidades y mundo completo siguen pendientes. Los registros siguientes describen versiones anteriores.

**Hito 19, Android 0.19.0 instalado y probado:** combo básico de cuatro movimientos para guerreros con espada de una mano, con una pulsación preparada por golpe y ventanas originales. El núcleo anuncia los índices 14–17 y permite un impacto por movimiento. En el Samsung se dibujaron y sincronizaron dos golpes encadenados, ambos con daño real; al invalidarse el objetivo se canceló el resto. La secuencia completa de cuatro movimientos/impactos pasó el peer cifrado nativo del teléfono. Pasaron 34 contratos, 98 comprobaciones Python, diez clips, 80 reconstrucciones de armadura/clip, PC completo, ARM64/x86_64 y 116 ELF. Consulta [HITO-19.md](HITO-19.md), `verificacion/hito-19.json` y `entregas/hito-19/LEEME.md`. Habilidades, otras armas/clases, áreas, recogida y resurrección siguen pendientes. Los registros siguientes conservan las fases anteriores.

**Hito 18, Android 0.18.0 instalado y probado:** primer golpe real para guerreros con espada de una mano, botón original Atacar y acercamiento por ruta. Cuerpo/arma usan el clip original y el golpe se solicita en su instante de impacto. En el Samsung, una pulsación envió un ataque y el servidor confirmó que un Lobo Hambriento pasó de 100 % a 36 % de vida; también se recibió daño propio. Reentrada con ambas piezas +5 y limpieza temporal completas. Pasaron 32 contratos, 92 comprobaciones Python, PC completo, ARM64/x86_64 y auditoría de 116 ELF. Consulta [HITO-18.md](HITO-18.md), `verificacion/hito-18.json` y `entregas/hito-18/LEEME.md`. Combos, otras clases/armas, habilidades y resurrección siguen pendientes. Los registros siguientes conservan las fases previas.

**Mini parche 0.17.1 instalado y probado:** el terreno utiliza 17 texturas originales repetidas según `tile.raw`, con mipmaps, filtrado trilineal y anisotropía hasta 4×. Tierra, caminos y hierba sustituyen el minimapa estirado. El APK ocupa 320.329.566 bytes; la entrega conserva un ZIP de parche de 741.120 bytes y el APK exacto probado. Consulta [PARCHE-TERRENO-0.17.1.md](PARCHE-TERRENO-0.17.1.md) y `entregas/parche-terreno-0.17.1/LEEME.md`. Pasaron 124 comprobaciones Python, las auditorías y la prueba física de caminar/reentrar con limpieza completa. Los tres catálogos iniciales se verificaron; Shinsoo recibió prueba visual. Edificios, vegetación y agua siguen pendientes.

**Continuación 18, fase A en fuentes:** protocolo de golpe básico y eventos de daño en el núcleo compartido, con guardas de objetivo/alcance/cadencia, vida real y STUN/DEAD propios. Pasaron 31 contratos, la compilación completa PC y las compilaciones ARM64/x86_64. El contrato cifrado de combate también pasó sus tres escenarios en el Samsung. El teléfono conserva el APK visual 0.17.1; botón, animaciones y combate real desde la app siguen pendientes. Consulta [COMBATE-BASE-18.md](COMBATE-BASE-18.md), `verificacion/combate-base-18.json` y `entregas/continuacion-18-base/LEEME.md`.

**Hito 17, Android 0.17.0 instalado y verificado:** el APK baja de 495,3 a 319,6 MB (35,47 %) al guardar mallas ponderadas y compartir 24 clips de huesos entre las 60 geometrías de armaduras. Conserva las 136 apariencias, texturas y tiempos originales; se compararon los 180 clips y 12,5 millones de vértices de poses con 0.16.0. Pasaron 30 contratos y 114 comprobaciones Python, PC completo y Android ARM64/x86_64 compilan. La prueba física confirmó equipo, caminata y dos nuevas entradas con el backend nuevo; inventario/Yang persistidos y limpieza temporal completas. Se revisaron seis capturas. Consulta [HITO-17.md](HITO-17.md), `verificacion/hito-17.json` y `entregas/hito-17/LEEME.md`. La reconstrucción se hace al cargar equipo; los buffers GPU todavía conservan el esquema de poses anterior. Los registros siguientes conservan fases previas.

**Hito 16, Android 0.16.0 instalado y verificado:** apariencia de armaduras a partir del equipo recibido, con 60 geometrías, 136 apariencias, 544 objetos y 180 clips originales. La prueba en Samsung confirmó equipar/retirar/reequipar armadura y espada +5, caminar con ambas, nuevas entradas normales tras pasar al fondo y persistencia de todos los objetos, Yang y capacidad. Se corrigió la interpretación del alfa de brillo, se revisaron seis capturas y se retiraron las dos cuentas/cachés temporales. Pasaron 27 contratos compartidos y 102 comprobaciones Python; el cliente completo de PC y Android ARM64/x86_64 compilan. Consulta [HITO-16.md](HITO-16.md), `verificacion/hito-16.json` y `entregas/hito-16/LEEME.md`. La base es compartida; los frontends PC y Android siguen separados. La prueba visual cubre guerrero masculino/equipo inicial, mientras las demás combinaciones pasan los lectores. Los registros siguientes conservan fases anteriores.

**Hito 15, Android 0.15.0 instalado y verificado:** armas originales visibles al equipar/desequipar, unidas a las manos mediante las mismas muestras de animación del cuerpo. Catálogo de 131 mallas/1307 referencias, trece texturas y 24 trayectorias para las ocho variantes. Se probó espada +5, retirada/reequipado, caminata sincronizada y nuevas entradas tras dejar Android en segundo plano; se conservaron todos los objetos, Yang y capacidad. Pasaron 26 contratos, 91 comprobaciones Python y las auditorías de 116 ELF/12 PCK. Las dos cuentas/cachés QA quedaron retiradas. Consulta [HITO-15.md](HITO-15.md), `verificacion/hito-15.json` y `entregas/hito-15/LEEME.md`. La prueba visual corresponde a un guerrero masculino; armaduras, posturas específicas por arma y combate siguen pendientes. Los registros siguientes conservan fases anteriores.

**Hito 14, Android 0.14.0 instalado y verificado:** uso de cofres y pociones desde el inventario, con confirmación y recursos originales. El primer cofre entregó su equipo +5 y todas sus recompensas; se comprobaron cancelación, pociones de vida/maná/movimiento, velocidad 100 → 110 y guardas de nivel/recuperación completa. Una nueva sesión recibió todos los objetos esperados, 10000 Yang y 90 casillas; las dos cuentas/cachés QA quedaron retiradas. Pasaron 24 contratos, 81 comprobaciones Python y las auditorías de 116 ELF/12 PCK. Consulta [HITO-14.md](HITO-14.md), `verificacion/hito-14.json` y `entregas/hito-14/LEEME.md`. Siguen pendientes apariencia 3D equipada, combate y los demás sistemas móviles indicados en la guía. Los registros siguientes conservan lo verificado en fases anteriores.

**Hito 13, Android 0.13.0 instalado y verificado:** inventario real con equipo, mover, ordenar, ampliaciones y compra/venta confirmada por el servidor, usando recursos originales. Se probó el ciclo completo en el Samsung y una nueva sesión confirmó 4975 Yang, 110 casillas y todos los objetos esperados. Pasaron 24 contratos, 73 comprobaciones Python y la auditoría de 116 ELF; se retiraron las dos cuentas/cachés temporales. Consulta [HITO-13.md](HITO-13.md), `verificacion/hito-13.json` y `entregas/hito-13/LEEME.md`. La apariencia 3D equipada, consumibles y combate siguen pendientes. Los registros siguientes conservan las fases anteriores.

**Hito 12, Android 0.12.0:** acercamiento al NPC al pulsar Hablar, interacción real y catálogo de tienda con artículos, cantidades y precios del servidor. Ventanas y controles con recursos originales; tocar la ventana no mueve al personaje. Incluye lector de diálogos y opciones, comprobado con un peer cifrado. Las compras/ventas y el inventario real siguen pendientes. Consulta [HITO-12.md](HITO-12.md), `verificacion/hito-12.json` y `entregas/hito-12/LEEME.md`. El registro siguiente conserva las fases anteriores.

**Ajuste 0.11.1 instalado y verificado:** cámara con giro/inclinación al arrastrar y zoom al pellizcar. Los gestos no envían órdenes de caminar. El teclado Samsung del teléfono quedó en Estándar horizontal y se comprobó visualmente en el acceso. Pasaron 22 contratos y la prueba física en dos ubicaciones con limpieza completa. Consulta [AJUSTE-CAMARA-0.11.1.md](AJUSTE-CAMARA-0.11.1.md) y `entregas/ajuste-camara-0.11.1/LEEME.md`. Las secciones siguientes conservan el registro del hito 11 anterior.

Versión **0.11.0 instalada y verificada**: selección de NPC/enemigos al tocar sus modelos, nombre en español y porcentaje de vida recibido del servidor para enemigos. El panel utiliza los recursos originales y respeta el margen superior de Android. Se comprobaron Tienda General sin barra HP y un perro con barra roja al 100% real, la X, Volver y la limpieza de las dos cuentas temporales. Pasaron 21 contratos del núcleo, 61 guardas QA y las auditorías de ambas arquitecturas. Consulta [HITO-11.md](HITO-11.md) y `entregas/hito-11/LEEME.md`. Conversación, comercio y combate siguen pendientes.

Versión **0.10.0 anterior**: Android muestra NPC y enemigos con sus modelos originales. Se observaron comerciantes `goods/arms` y perros `stray_dog` en reposo en dos ubicaciones de Shinsoo; Volver y la limpieza temporal pasaron. El catálogo incluye cinco modelos, 26 aliases y nueve clips, pero walk/run de enemigos no se observaron físicamente. Consulta [HITO-10.md](HITO-10.md) y `entregas/hito-10/LEEME.md`.

Versión **0.9.0 anterior**: permite caminar entre celdas del mapa sin cerrar la sesión, con una ventana de hasta nueve celdas que reutiliza los datos y texturas compartidos. El cruce de Shinsoo y la posición final fueron confirmados en el teléfono y por un MAIN nuevo del servidor. Consulta [HITO-09.md](HITO-09.md) y `entregas/hito-09/LEEME.md`. El minimapa sigue siendo la textura provisional.

Versión 0.8.0 anterior: movimiento por toque, rutas y animación original con posición confirmada por el servidor. Registro en [HITO-08.md](HITO-08.md). Los 24 clips de las ocho razas están comprobados; correr aún no tiene prueba física.

Versión 0.7.0 anterior: primer guerrero texturizado con reposo original en el teléfono. Las ocho razas base pasan los contratos Windows, con cabello y 24 texturas comprobadas. Registro conservado en [HITO-07.md](HITO-07.md).

Actualización 0.6.0: selección y entrada real al mundo, con una escena preliminar del terreno original. **Instalada y comprobada en el teléfono:** una celda de Shinsoo dibujada, conexión real y regreso correctos. Los tres mapas iniciales pasan los contratos del lector. Consulta [HITO-06.md](HITO-06.md) y `entregas/hito-06/LEEME.md`. Todavía faltan modelos, objetos, movimiento y combate.

Este es el punto de entrada del desarrollo multiplataforma. Conserva los fuentes C++ y scripts Python actuales, incluidos los sistemas personalizados del servidor y del cliente. Ya existen fuentes reales: el trabajo consiste en extraer componentes compartidos y portar las dependencias de Windows.

La versión jugable de PC sigue en `../client/`, con el mismo servidor y personajes. Los comandos de este proyecto producen compilaciones y archivos de entrega; no reinician el servidor ni reemplazan el cliente instalado.

## Organización

| Ruta, desde `metin2-local` | Función |
|---|---|
| `client-src/` | Cliente completo de PC; consume las cabeceras del núcleo compartido |
| `server-src/` | Servidor actual y todos sus sistemas personalizados |
| `client/assets/` | Scripts Python de interfaz, misiones/localización y recursos desempaquetados |
| `server/share/locale/` y prototipos de `server/share/conf/` | Contenido y reglas del mundo |
| `proyecto-multiplataforma/compartido/` | Código independiente de Windows para PC y Android |
| `proyecto-multiplataforma/plataformas/android/` | Arranque Android y manifiesto del APK de desarrollo |
| `proyecto-multiplataforma/python/` | Adaptadores de archivos/importación para ejecutar scripts originales con CPython |
| `proyecto-multiplataforma/dependencias/python-android/` | Dependencia CPython ARM64/x86_64, al extraer el ZIP separado |
| `port-android/prototipo/src/` y `port-android/compat/` | Experimento gráfico anterior reutilizado por el nuevo proyecto |
| `proyecto-multiplataforma/herramientas/` | Compilación, inventario, exportación y comprobación de archivos |
| `proyecto-multiplataforma/build/` | Resultados y registros locales, regenerables |
| `proyecto-multiplataforma/entregas/` | APK, paquetes de fuentes/contenido y manifiesto SHA256 |

Los árboles originales se mantienen como fuentes canónicas. Así una corrección hecha al núcleo se utiliza en las dos plataformas. El cliente antiguo conserva sus rutas de inclusión mediante envoltorios pequeños. El servidor continúa ejecutándose en el PC; el futuro cliente Android se conectará al mismo servidor.

## Hitos implementados

- Buffer de red real `RingBuffer`, empleado por el cliente de PC, extraído al núcleo común conservando su API y comportamiento.
- Paquetes de control de red compartidos, con tamaños y bytes de protocolo comprobados.
- Formato `.pck` compartido: cabecera de **40 bytes**, entrada de **310** y nombre de **261**. Se eliminó la dependencia del formato respecto a `FILENAME_MAX`, que vale 260 en Windows y 4096 en el NDK instalado. Ese cambio habría impedido leer en Android los paquetes actuales.
- Pruebas de fragmentación, compactación, crecimiento, tamaños, offsets, orden de bytes, archivos truncados y límites numéricos. Comprobación del formato de los 91 paquetes actuales del cliente.
- Compilación NDK para **ARM64 y x86_64**, con arranque NativeActivity, EGL/GLES3 y el prototipo gráfico existente enlazados al mismo núcleo. Las bibliotecas ELF usan segmentos alineados a 16 KiB.
- APK de desarrollo firmado con una clave local de depuración: `entregas/Metin2-Base-Android.apk`. El arranque comprueba el núcleo y genera `shared-core.json`; el prototipo anterior genera su informe de capacidades gráficas.
- Herramienta que captura el **árbol de trabajo**, incluidos archivos nuevos sin commit. Los HEAD originales por sí solos no contienen todos los sistemas que hemos agregado.
- **Hito 02:** lector `.pck` completo compartido por `CPack` del cliente de PC y Android: índices, XChaCha20 y Zstd, con límites de memoria, validación y lecturas concurrentes. Los paquetes existentes se leen sin convertirlos. La auditoría completa abrió los 91 paquetes y descomprimió sus 54.227 recursos (2.140.174.953 bytes).
- Decodificador portable de DDS DXT1/3/5 y RGB, JPEG, PNG y TGA; lectura de descriptores `.sub` originales. Se prueba en Windows y se utiliza en Android, incluso cuando la GPU no admite DXT3/5.
- Vista nativa Android con fondo, marcos, botones, equipo e iconos originales. Prepara los paquetes incluidos en el almacenamiento privado de la app y carga recursos individualmente. El inventario es una **vista previa estática**, sin objetos de una cuenta.
- **Hito 03:** CPython 3.14.10 embebido en Android, con biblioteca estándar e importación real desde `.pck`. Ejecuta `uiScriptLocale.py` y el diseño original `UIScript/LoginWindow.py`; obtiene un diccionario de 77 elementos y dibuja el panel de acceso con su arte y textos en español. El intérprete permanece activo al recrear EGL.
- **Hito 04:** fondo original a toda la superficie, teclado Android real, campos editables y autenticación cifrada con el servidor LAN. El controlador nativo gestiona esta fase; el controlador Python completo `intrologin.py` sigue pendiente. La contraseña se oculta y se borra al enviarla o pasar a segundo plano.
- **Hito 05:** conexión cifrada al canal, recepción de las cuatro ranuras y selección local sobre el diseño original `UIScript/SelectCharacterWindow.py` ejecutado por Python. Los retratos, nivel y atributos proceden del roster; el canal responde PING y se cancela al regresar o pasar a Inicio.

**El APK entra al mundo, permite caminar entre celdas y seleccionar NPC/enemigos originales, con nombre y vida recibida del servidor; todavía no es el juego completo.** Quedan conversaciones, tiendas, apariencia equipada, otros jugadores, objetos, materiales, otros mapas, combate y sistemas móviles. Crear/borrar personajes y elegir imperio tienen soporte de protocolo para las pruebas, pero siguen sin botones Android. La referencia física corresponde a SM-S731B, ARM64/API 36 y personajes temporales eliminados al terminar. El reposo de tres modelos de actores y la selección de NPC/enemigos están comprobados visualmente; su desplazamiento natural queda pendiente. Consulta [HITO-11.md](HITO-11.md).

`estado-base.json` registra los commits de origen, cambios locales y hashes de los archivos de la instalación jugable. `ESTADO.md` distingue las comprobaciones completadas de las pendientes.

## Compilar

Desde la carpeta `metin2-local`, con Python y los compiladores ya instalados:

```powershell
# Núcleo: compila y ejecuta sus pruebas Windows; revisa los .pck existentes.
python -B proyecto-multiplataforma/herramientas/build.py core

# Cliente completo de PC y PackMaker, manteniendo su raíz CMake original.
python -B proyecto-multiplataforma/herramientas/build.py pc

# Android ARM64 y x86_64, pruebas compiladas y APK firmado de desarrollo.
python -B proyecto-multiplataforma/herramientas/build.py android --apk

# Teléfono propio, conectado y autorizado por USB: instalar nuestra base y probarla.
python -B proyecto-multiplataforma/herramientas/android_smoke.py --install --exercise

# Comprobar ABI, dependencias y alineación de todas las bibliotecas del APK.
python -B proyecto-multiplataforma/herramientas/verify_python_artifacts.py

# Guardar los cinco paquetes exactos del APK verificado.
python -B proyecto-multiplataforma/herramientas/export_android_assets.py

# Exportar la dependencia CPython completa con cabeceras y bibliotecas locales.
python -B proyecto-multiplataforma/herramientas/python_bundle.py
```

Si el SDK no se detecta, añade `--sdk RUTA`; para elegir otro NDK, `--ndk RUTA`. El proyecto se verificó con **NDK r27d, 27.3.13750724**, build-tools 34.0.0 para empaquetado/firma y **36.1.0 para D8**, plataforma android-34, API mínima 26 y Java 21. D8 se elige mediante `--dex-tools`. No descarga dependencias automáticamente. `--abi arm64-v8a` permite construir solo para teléfonos ARM64. La clave de depuración se guarda en `.local/` y no forma parte de los paquetes de fuentes.

El endpoint se lee del literal `SERVER_IP` de `client/assets/root/serverinfo.py`; también puedes elegirlo con `build.py android --apk --server-host 192.168.0.7 --auth-port 11000 --game-port 11011`.

CPython se detecta en `proyecto-multiplataforma/dependencias/python-android/`; también se admite la ubicación local anterior dentro de `port-android/trabajo/`. `--python-root RUTA` permite indicarla explícitamente. El ZIP separado de dependencias conserva las cabeceras, bibliotecas y archivos de los paquetes locales de CPython, incluidos sus avisos de licencia; no se genera a partir de la instalación Python del PC.

El cliente de PC se genera en `client-src/build-x64/bin/Release/Metin2_Release.exe`; la herramienta no lo copia sobre `client/Metin2Local.exe`. El núcleo independiente queda en `build/windows/` y Android en `build/android-<ABI>/`. Los detalles de cada paso se guardan en `build/logs/`.

`core` también ejecuta el descifrado y la descompresión de todos los recursos de los paquetes actuales. `pc` comprueba el adaptador real `CPack` y su pool de buffers, con lecturas concurrentes. `android_smoke.py` reinicia nuestra app de prueba, compara los cinco paquetes y la biblioteca estándar con el APK, y contrasta los recursos y scripts leídos con `m2_asset_probe` de Windows. Comprueba también Python, el diseño, sus botones y la reanudación. Debe ejecutarse después de `core`, con el teléfono desbloqueado. Las capturas se realizan con nuestra app al frente.

## Trasladar el proyecto

```powershell
python -B proyecto-multiplataforma/herramientas/snapshot.py inventory
python -B proyecto-multiplataforma/herramientas/snapshot.py export
python -B proyecto-multiplataforma/herramientas/snapshot.py verify proyecto-multiplataforma/entregas/inventario.json
```

La exportación crea dos ZIP con identificador de contenido: **fuentes** y **contenido**. Extrae ambos en una misma carpeta nueva; conservan rutas relativas a `metin2-local`. Cada ZIP contiene su propio `MANIFEST.sha256.json`. Puedes verificar un ZIP con el mismo comando `verify ARCHIVO.zip`, incluso antes de extraerlo.

Fuentes incluye C++, Python, reglas, generadores y dependencias locales necesarias de PC. Contenido incluye recursos desempaquetados, música, datos del mundo y dos paquetes actuales (`root.pck` y `locale.pck`) usados como muestras de compatibilidad. Los demás paquetes del cliente se regeneran con PackMaker; el cliente jugable ya empaquetado sigue disponible en `../Metin2-Cliente-LAN.zip`.

La entrega del hito 02 en `entregas/hito-02/` actualiza los fuentes y añade un ZIP pequeño con `ETC.pck`, `icon.pck` y `root.pck`, exactamente como se probaron en el APK. Extrae este ZIP después del contenido anterior para disponer de los tres archivos que necesita `build.py android --apk`. Los archivos de la entrega anterior siguen siendo una captura histórica; los cambios posteriores en el servidor en ejecución requieren una nueva exportación de contenido si se desea trasladar también ese estado.

La entrega actual se organiza en `entregas/hito-11/`: cinco ZIP con fuentes actualizados, doce PCK y once muestras, actores del hito 10, modelos de jugadores del hito 08 y CPython del hito 03. Las etiquetas españolas forman parte de los fuentes y del APK. La prueba física del mismo APK está consolidada en `verificacion/hito-11.json`; consulta [HITO-11.md](HITO-11.md). Para trabajar con todos los recursos del servidor/PC y regenerar los modelos, añade primero el contenido histórico y aplica los recursos nuevos al final. El LEEME, `entrega.json` y `ENTREGA.sha256` de cada entrega identifican sus archivos exactos. Las entregas previas se conservan.

La selección excluye bases de datos, cuentas, credenciales, logs, cachés, builds y junctions. El esquema/seed SQL y la configuración privada de despliegue requieren una preparación independiente para levantar otro servidor; copiar los fuentes no clona tus cuentas. Las bibliotecas Windows Granny/SpeedTree y otras dependencias `.lib` quedan identificadas como dependencias locales; no son bibliotecas Android. Se conservan los avisos de terceros de los árboles originales.

## Próximas fases

| Fase | Criterio de aceptación |
|---|---|
| Ejecución móvil, base comprobada | Repetir arranque, gráficos, toque y pausa/reanudación en más teléfonos; conservar la prueba SM-S731B como referencia |
| Recursos reales — completado en esta base | Lector compartido, auditoría de todos los paquetes y vista Android de arte original; comparación de imágenes con Windows |
| Python y diseño — completado en esta base | Intérprete, importación desde paquetes, localización y diseño original; contratos de biblioteca estándar verificados |
| Teclado y autenticación — completado en esta base | IME real, transporte cifrado compartido y acceso comprobado contra el servidor LAN |
| Canal y selección local — completado en esta base | Roster real, diseño original Python y cambio de espacio con toque/foco |
| Entrada al mundo y terreno — completado en esta base | Selección enviada, MAIN/POINTS recibidos y una celda de alturas original dibujada en el teléfono |
| Personaje y movimiento — completado en esta base | Modelo base con reposo/caminar, ruta por toque y posición final confirmada mediante otro MAIN; carrera pendiente de prueba física |
| Terreno vecino — completado en esta base | Ventana 3×3, cruce continuo y reutilización de seis celdas comprobados físicamente; materiales completos pendientes |
| NPC y enemigos iniciales — completado en esta base | Tabla remota, modelos compartidos y reposo de goods/arms/stray_dog comprobado físicamente; walk/run remoto pendiente de observación |
| Selección de NPC y enemigos — completado en esta base | Toque sobre el modelo, nombre original, HP real de enemigo, X y Volver comprobados físicamente; NPC sin barra de vida |
| Controlador completo | Portar los estados restantes y ofrecer creación de personaje/imperio en la interfaz |
| Escenario y personajes | Terreno, texturas, animaciones y árboles visibles; resolver las dependencias Windows de Granny/SpeedTree |
| Interacción, combate y otros actores | Conversaciones, comercio, ataques, habilidades, otros jugadores y ampliación del catálogo |
| Interfaz móvil | Adaptar interacción táctil conservando el arte original, y probar inventario, mascotas, progresión y guerras |

Cada fase debe volver a comprobar la versión de PC. El objetivo es compartir contenido, protocolo y lógica; las capas de ventana, entrada y gráficos se adaptan por plataforma.
