# Hito 05 — canal de juego y selección de personajes

APK de desarrollo **0.5.0**. Evidencia: `verificacion/hito-05.json`. Esta fase continúa el acceso cifrado del hito 04 y conserva el fondo que ocupa todo el ancho del teléfono.

## Implementación

Después de autenticar, Android abre la conexión al canal LAN y solicita los personajes de la cuenta usando la clave de sesión. El módulo portable `M2::GameClient` negocia el cifrado real, envía `LOGIN2`, recibe el reino y las cuatro ranuras y mantiene el socket abierto respondiendo a los PING del servidor. No espera en operaciones de red dentro del hilo gráfico.

La clave se transfiere mediante `AuthClient::TakeLoginKey()`: se borra la copia del cliente de autenticación, la copia local después de iniciar el canal y la copia del canal al enviar LOGIN2. La contraseña continúa enmascarada y se borra al enviar o pasar a segundo plano.

CPython ejecuta ahora también **`UIScript/SelectCharacterWindow.py`** desde el paquete original. La pantalla utiliza su fondo, paneles, flechas, retratos, barras y botones. Los cuatro espacios muestran los datos recibidos: nombre, nivel, clase, clan y atributos. Las flechas, el toque en un espacio y la navegación por foco cambian la selección local. Volver/Atrás cancela el canal y regresa al acceso; Inicio también cancela y obliga a autenticar de nuevo al regresar.

Una cuenta vacía recibe cuatro ranuras vacías. El reino que ofrece el servidor a esa cuenta todavía no implica una elección permanente de imperio. La interfaz lo identifica como «Reino del servidor».

**Todavía no se entra al mapa.** La selección local no envía el paquete de entrada al mundo. El botón original aparece deshabilitado como «Mapa pendiente». Crear o borrar personajes, elegir imperio, modelos 3D, terreno, movimiento y combate requieren las fases siguientes. Se dibujan retratos originales; no se presenta un modelo animado. El inventario sigue siendo una muestra estática.

## Código

| Ruta relativa al proyecto | Responsabilidad |
|---|---|
| `compartido/include/m2/net/GameClient.h` / `compartido/src/GameClient.cpp` | Transporte del canal, protocolo, roster y mantenimiento del socket |
| `compartido/tests/game_client_test.cpp` | Peer independiente, fragmentación, datos y errores |
| `compartido/tests/game_probe.cpp` | Prueba Windows y peer de datos ficticios explícitamente marcado como fixture |
| `plataformas/android/PythonRuntime.cpp` / `python/bootstrap.py` | Ejecución y conversión del diseño original de selección |
| `plataformas/android/GameResources.cpp` | Dibujo original y navegación sobre las ranuras del servidor |
| `herramientas/game_live_smoke.py` | Prueba LAN con cuentas e índices vacíos propios y limpieza comprobada |
| `herramientas/tests_game_live_smoke.py` | Guardas de propiedad, integridad de la prueba y ausencia de datos privados |

El roster de cuatro personajes ocupa 496 bytes y cada personaje 104. El nivel se lee como entero de 16 bits, conservando los niveles superiores a 255 de esta instalación. El parser también admite el formato anterior de tres personajes. Los nombres y claves no aparecen en los diagnósticos: `game-state.json` contiene estados, cantidades, selección, controles y pings.

## Comprobar y compilar

Desde `metin2-local`, con el servidor ya funcionando y los compiladores instalados:

```powershell
python -B proyecto-multiplataforma/herramientas/build.py core
python -B -m unittest discover -s proyecto-multiplataforma/herramientas -p tests_game_live_smoke.py -v
python -B proyecto-multiplataforma/herramientas/game_live_smoke.py
python -B proyecto-multiplataforma/herramientas/build.py android --apk --server-host 192.168.0.7 --auth-port 11000 --game-port 11011
python -B proyecto-multiplataforma/herramientas/verify_python_artifacts.py
python -B proyecto-multiplataforma/herramientas/android_smoke.py --install --exercise
python -B proyecto-multiplataforma/herramientas/game_live_smoke.py --android-only
```

El teléfono debe estar conectado por USB, autorizado, desbloqueado y con nuestra app visible para las pruebas físicas. Se admiten `--sdk RUTA` y `--serial`. Cambia la IPv4 por la del servidor. Los puertos públicos se incluyen en `assets/connection.json`; no contiene credenciales. El puerto del canal predeterminado es **11011**. Se utiliza el mismo NDK r27d, Java 21, SDK android-34, build-tools 34.0.0 y D8 36.1.0 del hito 04.

La prueba del canal crea una cuenta ordinaria temporal y su índice vacío antes de conectar. Así no queda una inserción asíncrona pendiente al limpiar. Al cerrar el canal, solo se elimina el índice si todos sus PID son cero, no existen personajes y la identidad completa de la cuenta sigue coincidiendo; después se elimina esa cuenta. MariaDB requiere seleccionar explícitamente la base `player` en la eliminación con JOIN. Las credenciales viajan por stdin o por el FIFO privado de la app, sin archivos de acceso ni argumentos de proceso.

## Evidencia y límites

- Diez pruebas CTest del núcleo aprobadas. El contrato nuevo prueba cuatro personajes ficticios, cuenta vacía, formato de tres personajes, nivel 1000, atributos 250, datos de clan/equipo/coordenadas, diez PONG después del roster y errores de cifrado, orden, tamaño, truncado, desconexión y cancelación.
- Veintitrés pruebas de las guardas QA del canal: propiedad completa, PID huérfanos, personajes existentes, índices residuales, credenciales por stdin, datos de salida limitados, página correcta, FIFO propio y SHA constante del APK.
- ARM64 y x86_64 compilados; 58 bibliotecas por arquitectura verificadas en el APK, con dependencias y segmentos de 16 KiB. x86_64 no se ejecutó en hardware.
- El diseño original se ejecuta mediante Python y sus recursos se comparan por hash con el lector Windows. La prueba física del acceso conserva teclado, fondo completo, Atrás y reanudación.
- La prueba real del canal usa cuentas vacías. La validación de cuatro personajes ocupados corresponde al peer de contrato, no a personajes creados en la base ni a modelos 3D en el teléfono. El informe estructurado registra por separado las pruebas físicas y sus resultados.

Se corrigió el detalle de MariaDB descubierto en la primera limpieza y se retiraron tanto esa cuenta QA como su índice vacío. El informe registra la recuperación y la repetición correcta. No se crearon personajes ni se reinició el servidor; no se desplegó otro ejecutable del cliente PC. La comprobación Windows corresponde al núcleo compartido, no a una nueva compilación completa del cliente de producción.

## Entrega y siguiente fase

`entregas/hito-05/LEEME.md` identifica fuentes y recursos actualizados. Se reutiliza la dependencia CPython del hito 03. El ZIP de recursos conserva los cinco paquetes exactos del APK y las muestras originales necesarias para los contratos y la configuración. Los fuentes capturan el árbol de trabajo con los sistemas personalizados, sin cuentas, claves locales ni diagnósticos privados de `build/`.

El siguiente paso es enviar la selección al canal y cargar el personaje y su mapa. Para dibujar el mundo se deben adaptar terreno, materiales y dependencias de modelos/animación del cliente PC antes de añadir controles y combate táctiles.
