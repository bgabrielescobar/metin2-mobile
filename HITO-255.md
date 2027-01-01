# Hito 255 · Selección en combate y progresión en Android

[APK de prueba 1.0.214, código 316](build/qa255/1.0.214.apk). SHA-256 `bff35248f2cbf41bbfadc7eddb008c66bb42881ab5b754f7740c0dc6d1e8c352`. Se comprobaron las [firmas v2 y v3](build/qa255/apk-verify.log) y el [ZIP con las dos bibliotecas nativas](build/qa255/package.txt). Las sesiones usaron Android 14 x86_64 en emulador a 800 × 450 con GPU del equipo y servidor local.

## Combate

Con [giro asistido](plataformas/android/BattleUi.inc), sin dirección manual y con objetivo confirmado, otro enemigo cercano ya no impide iniciar la aproximación al seleccionado. Siguen vigentes los límites de distancia y ruta. Al resolver el golpe, el [cliente compartido](compartido/src/GameClient.cpp) prueba primero al objetivo preferido. Si queda dentro del alcance y del arco, evita recorrer a los demás actores. Si queda fuera conserva el barrido original. Los nuevos contadores registran por separado los contactos encolados contra la selección confirmada y los demás. Las cifras de daño proceden del servidor.

| Sesión | Ataques enviados | Selección / otros | Paquetes de daño al objetivo | Reingreso |
| --- | ---: | ---: | ---: | --- |
| [Mantenido](build/qa255/combo3.json) | 4 | 3 / 1 | 2 | Sí |
| [Toques 1](build/qa255/combo4.json) | 4 | 3 / 1 | 2 | Sí |
| [Toques 2](build/qa255/combo5.json) | 3 | 3 / 0 | 2 | Prueba interrumpida |
| [Toques 3](build/qa255/combo6.json) | 3 | 3 / 0 | 2 | Prueba interrumpida |
| [Zona de jabalíes, selección inicial](build/qa255/combo7.json) | — | — | — | No se seleccionó enemigo |
| [Jabalí 1](build/qa255/combo8.json) | 4 | 4 / 0 | 4 | Sí |
| [Jabalí 2](build/qa255/combo9.json) | 4 | 4 / 0 | 4 | Murió el personaje |
| [Jabalí 3](build/qa255/combo10.json) | 3 | 3 / 0 | 3 | Murió el personaje |

Los intentos 2 y 3 por toques contra enemigos iniciales registraron cuatro etapas animadas. El objetivo ya había muerto y se enviaron tres ataques. El [primer registro](build/qa255/combo5.log) se conserva con el error original. La [prueba](herramientas/combo_live_smoke.py) ahora separa este caso de la falta de daño. El criterio de aprobación se mantiene. En la zona de jabalíes se sustituyó la selección genérica por la búsqueda del modelo mediante controles normales. El último intento omitió las capturas intermedias. Ningún intento alteró los atributos de combate del personaje. [Captura del combo completo](build/qa255/combo8.png).

### Fluidez durante los tres combos completos

| Modalidad | Intervalos | FPS medios | Percentil 95 (ms) | Máximo (ms) |
| --- | ---: | ---: | ---: | ---: |
| Mantenido | 103 | 53,06 | 28,74 | 68,33 |
| Toques | 97 | 49,65 | 38,99 | 66,00 |
| Toques contra jabalí | 104 | 53,32 | 27,85 | 58,04 |

[Mediciones](build/qa255/combat.json) entre marcas de ataque. No se detectaron impactos tardíos ni rechazos en estas tres sesiones. En el [hito 254](HITO-254.md) se midieron 45,33 y 49,33 FPS con pulsación mantenida y 48,76 FPS por toques. Las sesiones son cortas y la población de enemigos varía. Estas cifras no prueban una mejora sostenida.

## Progresión

La [prueba de atributos](build/qa255/attributes.json) aumentó VIT, INT, STR y DEX, verificó el descuento de cuatro puntos y confirmó que intentar superar 250 de VIT conservó el último punto. La reentrada mediante el cliente de prueba confirmó los valores 250, 4, 7 y 4. [Panel de personaje](build/qa255/attributes.png).

La [prueba del diario](build/qa255/journal.json) usa un personaje temporal de nivel 40. Recibió cuatro misiones activas. Se abrieron los filtros de cartas, todas y activas. Se fijó una misión y se comprobó que el acceso desde el mundo abriera sus objetivos con el mismo identificador. Al volver, la misión seguía fijada. El [recorrido táctil](herramientas/quest_journal_live_smoke.py) se ejecuta con `--phone`. No cubre todas las rutas ni los diálogos especiales.

## Verificación y avance

Pasaron las [449 pruebas de Python](build/qa255/python-final.log), las [tres pruebas nativas de combate](build/qa255/ctest.log), la [interfaz y reanudación](build/qa255/smoke.json) y el [ajuste del teclado](build/qa255/pan.json) a 1280 × 720. Se verificó la retirada de cuentas y accesos temporales en las diez sesiones con servidor. Se cerraron el servidor y el emulador.

[Avance estimado](AVANCE-PORT.md) **63 %**. Progresión sube de 2 a 3 por el recorrido Android con servidor. Combos sigue en 2 por los fallos de repetibilidad. Quedan pendientes, entre otros, los sistemas sociales, intercambio y almacén, además de las pruebas prolongadas en teléfono ARM64.
