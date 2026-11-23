# Hito 15 — armas originales equipadas en Android

Android **0.15.0 instalado y verificado** en el Samsung SM-S731B, ARM64/API 36, a 2340 × 1080. Código de versión 16; x86_64 está compilado y auditado. Se revisaron las cinco capturas del recorrido aprobado. La certificación del APK exacto está en `verificacion/hito-15.json`, con `physical_weapon_verified: true`. Los resultados de versiones anteriores no se reutilizan como prueba física de esta fase.

## Comportamiento

Equipar un arma desde el inventario muestra su modelo original en la mano del personaje local. Al desequiparla desaparece; cambiar de arma selecciona la malla correspondiente. Solo se actualiza la apariencia a partir de las posiciones recibidas del servidor, sin anticipar la aceptación de una solicitud. Se reutilizan los controles originales existentes del inventario.

El catálogo contiene **131 mallas, 1307 referencias de objetos, trece texturas originales y 24 trayectorias de manos**: idle/walk/run de las ocho variantes de personaje. Las mejoras de un arma que comparten su modelo original reutilizan la misma geometría. Espadas, espadones, campanas y abanicos usan la mano derecha; arcos la izquierda y dagas ambas, siguiendo las reglas del cliente PC. No se implementa aquí el caso de montar a caballo.

Los modelos de siete referencias declaradas no están presentes en los recursos locales originales. Sus estadísticas y el equipamiento del servidor continúan funcionando, pero no se sustituye su apariencia por otra arma. Las rutas ausentes están enumeradas en el manifiesto y en la prueba JSON.

## Cómo se construye

El cuerpo actual usa geometría con poses muestreadas. Para añadir el arma sin duplicar cada animación por cada objeto, se exportan por separado la malla estática y las matrices de los huesos de equipamiento. El conversor Windows utiliza el SDK Granny ya proporcionado, los nombres `equip_right_hand`, `equip_right` y `equip_left` declarados por `playersettingmodule.py`, y las mismas animaciones generales originales del cuerpo. Se conservan 15 muestras por segundo y sus duraciones exactas.

`M2ATTACH` versión 1 contiene un encabezado de 32 bytes, seguido de matrices 4×4 en orden cuadro/mano. El lector portable limita cuadros, manos, tamaño, números finitos y forma afín. El renderizador toma los dos índices y la fracción de interpolación **del cuerpo**, interpola las matrices y compone la transformación del personaje con la de la mano. Esa interpolación equivale a interpolar los vértices unidos a las poses originales. No hay una animación independiente que pueda desfasar el arma.

La malla se carga una vez al cambiar de modelo equipado. El sombreado y la restauración del estado GLES utilizan `CharacterView`. Hay un único modelo de arma residente; las dagas lo dibujan en las dos manos. Las texturas se copian con sus bytes originales y se identifican por SHA256. Android no ejecuta Granny ni necesita convertir recursos al entrar al mundo. La dependencia nueva ocupa unos 7,8 MB sin comprimir.

El conversor de armas está separado en `herramientas/weapon_converter15`, conservando intacto el conversor histórico de cuerpo/actores. Se comprobó que volver a exportar los tres clips del guerrero conserva exactamente los bytes de sus modelos anteriores. Las dependencias históricas siguen contrastándose byte a byte; cuando el PE local del conversor antiguo ha sido recompilado, su huella histórica se comprueba contra las fuentes inmutables del hito 14 y se siguen comprobando fuente, SDK y todos los datos exportados.

Para regenerar la dependencia en el entorno Windows preparado:

```powershell
& 'C:\BuildTools2022\Common7\IDE\CommonExtensions\Microsoft\CMake\CMake\bin\cmake.exe' -S proyecto-multiplataforma/herramientas/weapon_converter15 -B proyecto-multiplataforma/build/weapon-export15 -G 'Visual Studio 17 2022' -A x64
& 'C:\BuildTools2022\Common7\IDE\CommonExtensions\Microsoft\CMake\CMake\bin\cmake.exe' --build proyecto-multiplataforma/build/weapon-export15 --config Release
python -B proyecto-multiplataforma/herramientas/weapon_assets.py
```

Para reconstruir el APK en otro PC basta con extraer la dependencia `armas-android` junto con las demás dependencias y las fuentes de esta fase. El proceso de empaquetado valida rutas, referencias, tamaños y huellas antes de añadir los 169 archivos al APK.

## Verificación

Pasaron **26 contratos CTest**, incluidos los 24 anteriores. El contrato nuevo comprueba lectura acotada/atómica, interpolación entre manos, índices incorrectos, composición con giro/traslación y datos malformados. La prueba de recursos recorre las 24 trayectorias, contrasta cuadros/FPS/duración con el cuerpo de cada raza y decodifica las 131 mallas estáticas. También pasan **91 comprobaciones Python**, la auditoría de 116 ELF y la de los doce PCK y 33 clips originales de cuerpo/actores.

La prueba `herramientas/weapons_live_smoke.py` crea dos personajes normales temporales propios. Solo el personaje NPC recién creado y aún no seleccionado recibe 10000 Yang mediante la condición completa de propiedad ya utilizada por el inventario. El cofre de aprendiz entrega la espada +5 por el flujo normal. La prueba equipa la espada, acerca la cámara con eventos táctiles reales sin mover al personaje, desequipa, vuelve a equipar y observa un cuadro de caminata donde cuerpo y arma usan el mismo índice. Consulta y cierra la tienda, y confirma la posición por MAIN nuevo.

Pasar Android a segundo plano **cierra la sesión por diseño**. La prueba vuelve a autenticar la misma cuenta temporal por la pantalla normal, comprueba que la espada llega equipada y vuelve a dibujarse, y compara todos los objetos, cantidades, sockets, atributos, Yang y capacidad. Finalmente elimina personajes/cuentas/objetos/índices/cachés por el protocolo normal y retira la marca QA. No se cambian personajes del usuario ni se usan órdenes GM.

El recorrido aprobado confirmó **cinco operaciones**: sincronizar, abrir el cofre, equipar, desequipar y volver a equipar, con cero rechazos y cero tiempos de espera agotados. La espada +5 recibida ocupa la casilla **274** y muestra su malla original de **558 vértices**, con aproximadamente **1,03 MiB** de memoria gráfica para geometría/poses/textura. Se observó un cuadro de caminata sincronizado, la retirada visual del arma, su retorno y su dibujo en una sesión nueva tras pasar al fondo. Las nuevas entradas recibieron exactamente los siete objetos del cofre, incluidos espada/armadura +5 y pociones, **10000 Yang y 90 casillas/rango 0**. La comparación por protocolo nuevo confirmó los mismos sockets y atributos; las dos cuentas/personajes/objetos/índices/cachés temporales y la marca QA quedaron retirados.

Con el servidor activo y el teléfono conectado/desbloqueado:

```powershell
python -B proyecto-multiplataforma/herramientas/build.py core
python -B proyecto-multiplataforma/herramientas/build.py android --apk
python -B proyecto-multiplataforma/herramientas/android_smoke.py --install --exercise
python -B proyecto-multiplataforma/herramientas/weapons_live_smoke.py
```

Después de revisar las cinco capturas y reunir auditorías del mismo APK, `herramientas/verificar_armas_entrega.py --capturas-revisadas` registra la certificación completa. Sin esa opción conserva el estado pendiente. La entrega de esta fase identifica seis ZIP —fuentes y cinco dependencias— y el APK mediante hashes en `entregas/hito-15/LEEME.md`.

## Límites

La prueba física cubre un guerrero masculino y la espada inicial +5; las demás mallas/razas se comprueban mediante sus lectores y trayectorias, sin afirmar una revisión visual de cada combinación. Se conservan los clips generales idle/walk/run: las posturas específicas por arma y los ataques todavía no se han portado.

Siguen pendientes la apariencia de armaduras, peinados/disfraces, el equipo de otros jugadores, monturas y los efectos visuales de refinamiento. También continúan pendientes el combate, los materiales/objetos completos del mapa y las ventanas restantes de los sistemas personalizados. Las reglas y estadísticas del servidor y las funciones anteriores de inventario, comercio y consumibles se conservan. No se despliegan cambios al servidor o al cliente PC instalado.
