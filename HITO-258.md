# Hito 258 · Primer personaje creado desde Android

[APK de prueba 1.0.217, código 319](build/qa258/1.0.217.apk) · ARM64 y x86_64 · 605,5 MiB. SHA-256 `d6186e3b7a1a8f99294660c3b67b0bd0fe200fd409e885ea4414de710e1fa425`. [Firma v2 y v3](build/qa258/apk-verify.log) y [verificación del ZIP y de los 8026 recursos regionales](build/qa258/package.txt).

**[Avance funcional estimado del 65 %](AVANCE-PORT.md)**. Creación, imperio y gestión de personajes pasa de 2 a 3 al verificar la creación y la entrada en el mundo en Android con servidor. Ninguna otra área cambia de puntuación.

## Cambios jugables

Cuando la cuenta está vacía, el servidor envía un reino aleatorio como sugerencia. [El formulario](plataformas/android/CharacterCreationUi.inc) ahora confirma siempre la elección antes de crear el primer personaje y comprueba el reino devuelto. Las cuentas con personajes conservan su reino. Se puede navegar por los controles de clase y sexo mediante las teclas de dirección. Una línea dorada marca el control activo. [En selección](plataformas/android/GameResources.cpp), Intro, el centro de la cruceta y el botón A abren la creación en un espacio vacío y permiten entrar si ya hay un personaje.

## Pruebas en Android

La [prueba de creación](herramientas/creation_live_smoke.py) usa cuentas temporales vacías. El personaje se crea a través del formulario de Android. Se recorren las ocho combinaciones de clase y sexo, se cancela y vuelve a abrir el formulario, se recorren los reinos, se prueba el rechazo de un nombre vacío y se escribe un nombre temporal con el teclado. En cada sesión se crea un guerrero de Shinsoo de nivel 1. Se valida la confirmación del servidor, la entrada en `metin2_map_a1`, la animación y la persistencia en la selección al volver a iniciar sesión. Se verifican la eliminación por protocolo y la retirada de la cuenta y el acceso temporal de pruebas.

| Sesión | Sugerencia del servidor | Reino guardado | Fotogramas del personaje al comprobar la entrada | Capturas |
| --- | --- | --- | ---: | --- |
| [try1](build/qa258/try1.json) | Chunjo | Shinsoo | 28 | [Formulario](build/qa258/try1-form.png) y [mundo](build/qa258/try1-world.png) |
| [try2](build/qa258/try2.json) | Shinsoo | Shinsoo | 26 | [Formulario](build/qa258/try2-form.png) y [mundo](build/qa258/try2-world.png) |

Se ejecutaron [460 pruebas automáticas](build/qa258/tests.log). Las sesiones usaron el emulador Android 14 x86_64 a 800 × 450 con el servidor local. Las teclas se enviaron desde ADB y los controles se pulsaron en pantalla. Queda pendiente validar en un teléfono ARM64 con mando físico y crear las demás variantes y personajes adicionales en cuentas ocupadas. La gestión desde el cliente aún requiere ampliar las pruebas. La limpieza por protocolo pertenece al entorno de prueba.

Para repetir con el servidor local activo, el emulador abierto y el APK instalado, ejecutar desde la raíz del proyecto.

```powershell
python herramientas/creation_live_smoke.py --serial emulator-5584
```
