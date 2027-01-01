# Hito 318 · Combos a caballo y desconexión del otro jinete

[Resultados](build/qa318/summary.json) · [Avance del port](AVANCE-PORT.md) **92 %** (+0).

La APK 1.0.272 se mantiene sin cambios. Esta entrega amplía las herramientas que verifican las animaciones, el equipo y el comportamiento de otro jugador al salir del mapa. Las pruebas usan personajes temporales en Yongan con caballo 20104 y equipo preparado por el servidor de pruebas.

## Dos clientes nativos de prueba

En la primera serie, cada modelo envió las tres fases de un combo y el otro cliente las recibió en orden. En la segunda se compiló el [cliente de prueba](compartido/tests/game_probe.cpp) con una comprobación adicional del identificador de la armadura, el arma y el caballo. Al terminar el ataque, el observador tuvo que retirar de su lista al jinete que se desconectó y seguir en el mundo montado y con sesión segura un segundo después. Las 16 partidas pasaron con dos cuentas cada una. Son pruebas de red sin interfaz gráfica. No se midió daño PvP.

| Modelo | Arma | Armadura | Combo | Combo y salida |
| --- | --- | ---: | --- | --- |
| 0 · Guerrero | Espada 15 | 11205 | [3 de 3](build/qa318e/native-0/result.json) | [Salida confirmada](build/qa318f/native-0/result.json) |
| 1 · Ninja | Dagas 1005 | 11405 | [3 de 3](build/qa318e/native-1/result.json) | [Salida confirmada](build/qa318f/native-1/result.json) |
| 2 · Sura | Espada 15 | 11605 | [3 de 3](build/qa318e/native-2/result.json) | [Salida confirmada](build/qa318f/native-2/result.json) |
| 3 · Chamán | Campana 5005 | 11805 | [3 de 3](build/qa318e/native-3/result.json) | [Salida confirmada](build/qa318f/native-3/result.json) |
| 4 · Guerrera | Espada 15 | 11205 | [3 de 3](build/qa318e/native-4/result.json) | [Salida confirmada](build/qa318f/native-4/result.json) |
| 5 · Ninja | Dagas 1005 | 11405 | [3 de 3](build/qa318e/native-5/result.json) | [Salida confirmada](build/qa318f/native-5/result.json) |
| 6 · Sura | Espada 15 | 11605 | [3 de 3](build/qa318e/native-6/result.json) | [Salida confirmada](build/qa318f/native-6/result.json) |
| 7 · Chamán | Abanico 7005 | 11805 | [3 de 3](build/qa318e/native-7/result.json) | [Salida confirmada](build/qa318f/native-7/result.json) |

## Comparación con los archivos de PC

El [verificador](herramientas/check_mounted_pairs.py) coteja la secuencia de tres ataques en [playersettingmodule.py](../client/assets/root/playersettingmodule.py), los tiempos de cada archivo MSA y las huellas de las fuentes y de las 42 parejas de pistas de cuerpo y manos de la APK. Verifica las ocho combinaciones de arma y armadura de la tabla. Los modelos con campana requieren nivel 10. Las demás pruebas usan nivel 1.

Como referencia para el equipo y la salida se leyeron la [recepción de mensajes](../client-src/src/UserInterface/PythonNetworkStreamPhaseGameActor.cpp) y la [retirada por identificador](../client-src/src/UserInterface/NetworkActorManager.cpp). La comparación de archivos no mide la igualdad visual fotograma a fotograma.

## Dos partidas en Android 14

[Galería de seis capturas](entregas/Jade-1.0.272/jinetes.html) · [Ninja](build/qa318h/pair-1/result.json) · [Sura](build/qa318h/pair-2/result.json)

Se utilizó un emulador x86_64 de 2280 × 1080 con un cliente nativo de apoyo. Los dos personajes de cada partida tenían el mismo modelo y equipo. En ambas sesiones se dibujaron las tres fases del combo remoto y las tres del local. El cuerpo y el arma locales se sincronizaron sin cancelaciones. No se registraron fallos de carga de jugador o equipo remoto.

| Clase | Dibujos del jinete remoto antes de salir | Dibujos de su arma antes de salir | Dibujos locales adicionales tras la salida | PSS puntual |
| --- | ---: | ---: | ---: | ---: |
| Ninja | 1402 | 2704 | 105 | 228.5 MiB |
| Sura | 1373 | 1344 | 94 | 207.3 MiB |

Al desconectar al segundo jugador, los contadores del jinete y del arma remotos dejaron de aumentar durante el intervalo observado, mientras el jinete local siguió animado. Las muestras de memoria se tomaron al terminar el ataque. No son picos ni una prueba prolongada.

## Repetición y cierre

La [prueba de monturas](herramientas/mounted_live_smoke.py) permite guardar cada sesión por separado y pedir la comprobación de salida con `--verify-departure`. La opción `--isolated-pair` reutiliza una conexión a la base temporal en memoria. Se valida el contenedor y se corta la sesión si falla una consulta. [Pruebas locales](build/qa318/tests.log).

Tras una pausa del servidor durante el arranque, la [primera cuenta](build/qa318/recovery.json) se retiró con el procedimiento de recuperación. En los siguientes intentos en el Samsung no se confirmó la autenticación y después la pantalla se bloqueó. Se cerraron seis procesos de mapas que no hacían falta para Yongan. Las sesiones interrumpidas quedan fuera de los resultados aprobados.

El [cierre](build/qa318/cleanup.log) confirmó cero cuentas, personajes, índices y objetos en la base temporal y se restauró la configuración del servidor. Quedan la prueba completa en un teléfono físico y los efectos de habilidades de varios jugadores a la vez.
