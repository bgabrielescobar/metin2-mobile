# Hito 300 · Objetos pendientes y reanudación en Android

[APK 1.0.257, código 359](build/qa300/Metin2-Base-Android.apk) · [Firma](build/qa300/apk-verify.log) · [SHA-256 instalado](build/qa300/installed.sha256)

## Catálogo

Se compararon los 5.593 registros con 1.0.256. Cambiaron únicamente los nombres de los 70 identificadores pendientes. Se tradujeron [44 entradas alemanas](datos/item-translations-de-es.json) con coincidencia de número y texto. El ropaje y el peinado de cobra corresponden a los modelos 40111 y 5049 de los prototipos 41308 y 45135. Se mantienen los nombres españoles existentes cuando tienen prioridad.

Los 24 materiales de 30538 a 30541 y 30560 a 30579 conservan una etiqueta provisional con su número. Los textos españoles están vacíos y el alemán remite a un comentario ausente. [Cambios por identificador](build/qa300/summary.json).

## Pruebas en emulador de 1 GB

Se instaló la actualización sobre 1.0.256. En cada ciclo se comprobó que el campo de usuario responde al tacto, Atrás oculta el teclado, el proceso continúa, Python mantiene una inicialización y la huella del catálogo coincide. Android conservó el contexto gráfico. El primer verificador exigía su recreación y se corrigió para comprobar la respuesta de la interfaz.

| Pantalla | Reanudaciones | Memoria PSS observada |
| --- | ---: | ---: |
| [1000 × 450](build/qa300/screen450x1000/login/reanudado.png) | [3](build/qa300/screen450x1000/login/cycles.json) | 150.4 a 151.9 MiB |
| [800 × 600](build/qa300/screen600x800/login/reanudado.png) | [3](build/qa300/screen600x800/login/cycles.json) | 145.1 a 154.2 MiB |
| [800 × 450](build/qa300/screen800/login/reanudado.png) | [5](build/qa300/screen800/login/cycles.json) | 142.1 a 149.5 MiB |

En las tres resoluciones se verificó el borrado de la contraseña de muestra al pasar a segundo plano, la salida y reapertura del acceso y la comparación de recursos de 15 paquetes con el lector de PC. Se restauró la resolución inicial. Estas muestras de acceso no miden el consumo en combate ni descartan fugas prolongadas.

[540 pruebas](build/qa300/regression.log) · [Comprobador](build/qa300/check.py) · [Pruebas de pantalla](build/qa300/screens.ps1)

[Avance estimado](AVANCE-PORT.md) **85 %** (+0). Quedan pendientes las sesiones largas en mundo, el contraste con el cliente PC y las pruebas físicas.
