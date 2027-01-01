# Hito 303 · Combos, Torre Demoníaca y estabilidad

[APK 1.0.262, código 364](build/qa303/Metin2-Base-Android.apk) · [Resultados de combate](build/qa303/tower-evidence.json) · [Pruebas nativas](build/qa303/core-tests.log)

## Combate y recorrido

El jugador puede mantener el ataque cuerpo a cuerpo con un dedo y usar Vida o Maná con otro. La confirmación de las pociones básicas 27001 a 27006 ya no corta el golpe en curso. Las demás operaciones de inventario mantienen el bloqueo. Los cuatro pasos del combo se observaron en el emulador.

Se utilizó una base temporal en memoria. La copia del guerrero de nivel 105 partió delante del guardián, con equipo y habilidades del respaldo. Se adaptó el tamaño de las fechas de habilidad al servidor local y se colocaron las pociones en casillas accesibles. La habilidad Cuerpo fuerte elevó la defensa de 614 a 958. No se añadieron bonificaciones de prueba, llaves, traslados entre pisos ni cambios en los enemigos.

| Entrada | Resultado comprobado |
| --- | --- |
| [12](build/qa303/normal12/world.jsonl) | Piedra inicialmente al 100 %. El personaje cayó en el primer piso. |
| [18](build/qa303/normal18/report.json) | Piedra al 32 % tras combates anteriores en el mismo canal. 97 ataques en el primer piso y ascenso confirmado. El segundo piso registró 263 ataques y 63 bajas antes de la derrota. |
| [26](build/qa303/normal26/world.jsonl) | Cuatro resurrecciones confirmadas por el servidor en el primer piso. |

[Segundo piso](build/qa303/normal18/tower-second.png) · [Traza de combate](build/qa303/normal18/world.jsonl)

El recorrido sigue incompleto. Falta limpiar el segundo piso, superar los pisos 3 a 9 y confirmar el regreso tras derrotar al jefe. Los intentos con la armadura de acero negro sufrieron interrupciones y no permiten comparar su supervivencia.

## Estabilidad

La prueba mide una sesión en la zona inicial con un personaje quieto. Registra el proceso, la memoria PSS, el mapa y los contadores de dibujo y red. Cada cinco minutos abre y cierra el menú por toque. Los tiempos de ejecuciones distintas se informan por separado.

| Sesión | Resultado |
| --- | --- |
| [1.0.259](build/qa303/interrupted/stability-samples.jsonl) | Última muestra a los 3574,61 s. ADB se reinició y se interrumpió la prueba. |
| [1.0.262 con dos emuladores](build/qa303/disconnected/stability-samples.jsonl) | Última muestra a los 5034 s. Se perdió la sesión de mundo en ambos emuladores. La causa sigue sin determinarse. |
| [1.0.262 con un emulador](build/qa303/continuity.json) | 7200,7 s, 235 muestras y 24 aperturas y cierres del menú. Un solo proceso, 402 323 dibujos y 92 064 paquetes adicionales. Memoria PSS media de 205,8 MiB y final de 200,5 MiB. |

La sesión de dos horas terminó con el cierre normal del personaje temporal. [Informe](build/qa303/resultado-stability-live.json) · [Muestras](build/qa303/stability-samples.jsonl). No acredita dos horas de combate continuo ni estabilidad con dos emuladores.

**Avance estimado del port 85 % (+0).** Siguen pendientes la validación física y el recorrido completo.
