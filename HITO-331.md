# Hito 331 · Jade 1.0.285 · Los ocho jinetes en el Samsung

[APK de la LAN](entregas/Jade-1.0.285/Metin2-Base-Android.apk) · [Galería de 24 capturas](build/qa331/appearances.html) · [Resumen de los ocho modelos](build/qa331/appearances.json) · [Avance](AVANCE-PORT.md)

## Contador del ataque

Al comprobar al guerrero en el teléfono se detectó un 3 / 4 en el último ataque a caballo. El [botón de ataque](plataformas/android/MobileControlsUi.inc) ahora consulta la longitud de la secuencia activa de [SwordCombo](compartido/include/m2/input/SwordCombo.h). La secuencia acaba en el tercer paso a caballo y en el cuarto a pie. El último golpe aparece en dorado. Los tiempos de impacto y el cálculo del daño se conservan.

[Antes en la 1.0.284](build/qa331c/pair-0/party-mounted-local.png) · [Después en la 1.0.285](build/qa331d/pair-0/party-mounted-local.png) · [Informe de la corrección](build/qa331x/review.json)

En la 1.0.285 el [controlador](herramientas/mounted_live_smoke.py) comprobó el 3 / 3 durante el ataque del guerrero. Se repitieron los tres golpes de ambos jinetes y la salida del compañero. En Windows se comprobaron los tres estilos a pie y los cinco estilos a caballo en el [ensayo de combos](build/qa331/combos.log).

## Personajes y equipo

El [Samsung SM-S731B](build/qa331/device.json) ejecutó la 1.0.284 para las ocho combinaciones en Yongan, acompañado de un cliente nativo de prueba. Cada pareja usó el mismo modelo, arma y armadura con el caballo 20104. El ataque se inició mediante el botón táctil. Se comprobaron los tres movimientos del cuerpo y del arma local, los tres pasos del ataque remoto, la carga del equipo y la desaparición del jinete remoto al desconectarse. El jinete local siguió dibujándose en las ocho partidas. No se midió daño PvP.

| Personaje | Arma | Armadura | Dibujos del arma remota | Dibujos locales adicionales tras la salida |
| --- | --- | ---: | ---: | ---: |
| [Guerrero](build/qa331c/pair-0/result.json) | Espada 15 | 11205 | 1333 | 104 |
| [Ninja · mujer](build/qa331c/pair-1/result.json) | Dagas 1005 | 11405 | 2700 | 94 |
| [Sura · hombre](build/qa331c/pair-2/result.json) | Espada 15 | 11605 | 1360 | 92 |
| [Chamana](build/qa331c/pair-3/result.json) | Campana 5005 | 11805 | 1385 | 94 |
| [Guerrera](build/qa331e/pair-4/result.json) | Espada 15 | 11205 | 1324 | 94 |
| [Ninja · hombre](build/qa331e/pair-5/result.json) | Dagas 1005 | 11405 | 2728 | 93 |
| [Sura · mujer](build/qa331e/pair-6/result.json) | Espada 15 | 11605 | 1346 | 93 |
| [Chamán](build/qa331e/pair-7/result.json) | Abanico 7005 | 11805 | 1372 | 93 |

Los contadores de dibujo dependen del tiempo de observación y del número de armas. Las dagas usan ambas manos. Los informes individuales se enlazan en la tabla.

## Contraste con PC y límites

El [verificador de modelos](herramientas/check_mounted_pairs.py) cotejó las 84 pistas de cuerpo y manos de 14 combinaciones de modelo y estilo con las fuentes de PC. También comprobó las mallas de equipo, los campos que identifican al personaje, el arma y la armadura y la retirada del actor por su identificador. El [verificador físico](herramientas/check_phone_equipment.py) exige ocho modelos distintos, sesiones completas, capturas y limpieza de cuentas. Las dos versiones conservan las mismas pistas y archivos de recursos del juego. En la 1.0.285 se repitió el caso del guerrero. No se afirma igualdad visual píxel a píxel con PC ni se cubre cada objeto cosmético.

El primer arranque no confirmó la creación del personaje. El siguiente no logró autenticar el teléfono por la LAN. Las pruebas aprobadas utilizaron dos puertos temporales de ADB hacia el servidor de prueba en el PC. La conexión inalámbrica se interrumpió con los modelos 4 y 5 y ambos se repitieron con un servicio ADB independiente. Los informes fallidos se excluyeron. La base en memoria se cerró sin cuentas ni personajes y se retiraron los puertos de prueba.

[Pruebas de los verificadores](build/qa331/tests.log) · [Sesiones 0 a 3](build/qa331/qa331c.log) · [Sesiones 4 a 7](build/qa331/qa331e.log) · [Repetición final](build/qa331/qa331d.log) · [Paquetes y firmas](build/qa331x/package.log)

La APK de entrega 1.0.285, código 387, incluye ARM64 y x86_64 con firma de depuración v2 y v3. La [APK instalada en el Samsung](entregas/Jade-1.0.285-LAN-PC/Metin2-Base-Android.apk) apunta a la dirección actual del PC, 192.168.0.3. Se conserva la entrega habitual para 192.168.0.8. La [comparación de paquetes](build/qa331x/lan-review.json) verificó el mismo código y los recursos. La prueba jugable usó 127.0.0.1 a través de ADB. No se confirmó el acceso directo por LAN.

**Avance estimado del port 94 % (+1).** Modelos, animaciones y equipo visible sube de 3 a 4 por el contraste con PC y la cobertura física de los ocho modelos. Monturas, mascotas y oficios sigue en 3 porque no se han comprobado todas las variantes de mascotas y oficios en el teléfono.
