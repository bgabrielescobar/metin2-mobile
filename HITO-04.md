# Hito 04 — teclado y autenticación Android

Prueba física completada el 30 de octubre de 2026. Evidencia: `verificacion/hito-04.json`. APK de desarrollo 0.4.0: `entregas/Metin2-Base-Android.apk`.

## Resultado y alcance

El fondo original se estira a toda la superficie física, **2340×1080** en el teléfono probado. Se quitaron las franjas laterales amplias. Paneles y botones conservan su escala proporcional y sus recursos originales; el panel de acceso se desplaza hacia arriba mientras aparece el teclado.

Los campos usan el **teclado real de Android**, con composición, selección y acciones Siguiente/Hecho. Un editor Android invisible recibe la entrada; la pantalla sigue dibujando los controles originales. La contraseña aparece enmascarada y se borra al enviar, salir o pasar a segundo plano. Se corrigió el foco al volver desde Inicio para que el teclado no se abra solo ni consuma Atrás.

«Conectar» autentica contra el servidor LAN mediante el protocolo real: intercambio X25519, comprobación del desafío y flujo XChaCha20. Las operaciones son no bloqueantes y se cancelan al abandonar el acceso. El servidor confirmó una cuenta temporal desde el teléfono; se eliminó al finalizar y no se creó ningún personaje.

**La autenticación no inicia todavía una sesión jugable.** Faltan selección de personajes, canal de juego, mapas y combate. El controlador de esta fase es nativo; CPython ejecuta `uiScriptLocale.py` y `UIScript/LoginWindow.py`. El campo `python.network_login_ready:false` de los diagnósticos describe el controlador Python pendiente. La autenticación nativa tiene evidencia separada. Tampoco se ha portado la creación de cuentas del cliente PC. El inventario es estático.

## Archivos principales

| Archivo relativo al proyecto | Función |
|---|---|
| `plataformas/android/GameResources.cpp` | Fondo, campos originales, desplazamiento por teclado y estado del acceso |
| `plataformas/android/TextInput.cpp` / `.h` | Puente JNI, eventos UTF-8 y despertar del bucle nativo |
| `plataformas/android/java/dev/metin2local/portable/GameActivity.java` | NativeActivity con IME, foco, insets y borrado de entrada |
| `compartido/src/AuthClient.cpp` | Autenticación portable Windows/Android, cifrado, plazos y cancelación |
| `compartido/tests/auth_client_test.cpp` | Servidor de contrato, fragmentación y errores |
| `herramientas/build.py` | Compilación Java/C++, DEX y endpoint LAN dentro del APK |
| `herramientas/android_smoke.py` | Prueba física de teclado, recursos, fondo y ciclo de vida |
| `herramientas/auth_live_smoke.py` | Integración con cuentas temporales ordinarias y limpieza comprobada |

La actividad mantiene encendida su propia ventana mientras está al frente; no cambia el bloqueo global del teléfono. Los diagnósticos del acceso guardan estados y cantidades de bytes, sin contraseñas, nombres de cuenta ni claves de sesión.

## Evidencia

- Nueve pruebas CTest del núcleo Windows, incluida autenticación fragmentada, token inválido, timeout, cierre, rechazo y cancelación. Auditoría de 91 paquetes y 54.227 recursos.
- ARM64 y x86_64 compilados; **116 bibliotecas** con ABI, dependencias, segmentos de 16 KiB y bytes del APK verificados. Firma comprobada durante el empaquetado.
- SM-S731B, API 36: fondo completo, IME, contraseña enmascarada, navegación, Atrás e Inicio/reanudación. Tres inicializaciones gráficas y una de Python.
- Cinco paquetes, 28 recursos y tres lecturas de scripts/localización comparados con el lector Windows. Diez contratos Python y cuatro rechazos del parser.
- Autenticación real en Windows: éxito cifrado y WRONGPWD. En Android: éxito cifrado con **el mismo SHA256 de APK** de la prueba física. Tres cuentas temporales eliminadas; ninguna credencial persistida.
- Doce pruebas de la herramienta QA: propiedad exacta de cuentas, ausencia de personajes, identidad del APK, shell quoting y credenciales por stdin.

La prueba automatizada de acceso usa un FIFO privado, habilitado en la app depurable por una marca temporal. Envía credenciales por stdin y pulsa el botón real Conectar. Se verificó la identidad del APK instalado y se retiraron marca y FIFO al terminar. La prueba del teclado usa texto ficticio y comprueba el IME por separado. Los diagnósticos y capturas de esta ejecución permanecen en `build/`, excluido del ZIP de fuentes.

x86_64 no se ejecutó en hardware. El cliente de producción Windows no se recompiló en esta fase; sí se compiló y probó el nuevo núcleo Windows. No se desplegó otro cliente PC ni se reinició el servidor.

## Reproducir

Desde `metin2-local`, con los compiladores instalados:

```powershell
python -B proyecto-multiplataforma/herramientas/build.py core
python -B proyecto-multiplataforma/herramientas/build.py android --apk --server-host 192.168.0.7 --auth-port 11000
python -B proyecto-multiplataforma/herramientas/verify_python_artifacts.py
python -B proyecto-multiplataforma/herramientas/android_smoke.py --install --exercise
python -B -m unittest discover -s proyecto-multiplataforma/herramientas -p tests_auth_live_smoke.py -v
```

Sustituye la IPv4 por la del PC servidor. Sin `--server-host`, se lee `SERVER_IP` de `client/assets/root/serverinfo.py`. El endpoint público se incluye en `assets/connection.json`, sin credenciales. Teléfono y servidor deben compartir LAN y tener acceso al puerto de autenticación.

Herramientas: NDK r27d, SDK android-34, API mínima 26, Java 21; build-tools **34.0.0** para empaquetado/firma y **36.1.0** para D8. El D8 anterior fallaba al convertir las nuevas clases Java. Se admiten `--sdk`, `--ndk`, `--python-root` y `--dex-tools`; no se descargan dependencias automáticamente.

Con el servidor local Docker funcionando y la app propia instalada, visible y autorizada por USB, la prueba opcional crea y elimina cuentas temporales en la base local:

```powershell
# Windows: credenciales correctas e incorrectas.
python -B proyecto-multiplataforma/herramientas/auth_live_smoke.py
# Solo Android; conserva el informe Windows.
python -B proyecto-multiplataforma/herramientas/auth_live_smoke.py --android-only
```

Se comprueba el APK instalado antes de crear cuentas. La herramienta no eleva permisos ni toca personajes existentes. Si cambia la propiedad de una cuenta temporal o aparecen personajes, no la elimina y registra el fallo de limpieza.

## Traslado y siguiente fase

`entregas/hito-04/LEEME.md` identifica fuentes, recursos exactos y dependencia CPython reutilizada del hito 03. Los recursos incluyen cinco paquetes completos y nueve muestras originales verificadas, entre ellas `serverinfo.py`. Para trabajar con el mundo completo y PC se necesita además el contenido histórico indicado allí. Los hashes permiten comprobar los archivos.

La siguiente fase es conectar al canal de juego y portar la selección de personajes. Después vienen terreno, modelos, animaciones y movimiento. Protocolo y recursos continúan compartidos con PC; las dependencias gráficas Windows requieren adaptación.
