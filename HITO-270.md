# Hito 270 · Combate montado de las cuatro clases

[Android 1.0.229](build/qa270/1.0.229.apk) · Código 331 · [Verificación](build/qa270/package.txt) · [Firma](build/qa270/apk-verify.log) · [Avance estimado](AVANCE-PORT.md) **73 %**.

SHA-256 87ca186ec739cb5b0f5ef38cfeb8c758ac9bd16f4b25caebcf889773285d69d6

## Qué se puede probar

En un caballo de combate, mantener pulsado el ataque encadena tres golpes. El ninja admite espada y dagas, el sura usa espada y el chamán admite campana y abanico. El guerrero conserva la espada de una o dos manos. Los caballos iniciales no atacan. El arco montado sigue pendiente.

Se incluyeron 42 animaciones y 42 pistas de manos para 14 combinaciones de modelo y arma. La duración procede de GR2 y las ventanas de entrada e impacto de MSA. Se amplió el límite de 32 a 48 animaciones por conjunto con el mismo presupuesto de 64 MiB.

## Pruebas

- [470 pruebas de regresión](build/qa270/regression-final.log) y [cinco nativas](build/qa270/native.log). La matriz de estilos admite 14 combinaciones y rechaza 26.
- [Ocho sesiones con dos clientes nativos](build/qa270/summary.json). Cada receptor verificó el modelo, el caballo 20104, el arma y los pasos 1, 2 y 3 en orden. Los modelos 0, 2, 4 y 6 llevaron espada, 1 y 5 dagas, 3 campana y 7 abanico. Se confirmó la retirada de ambas cuentas por sesión y [cero cuentas, personajes y objetos al finalizar](build/qa270/cleanup.txt). La campana 5005 exige nivel 10. Se corrigió la preparación del personaje de prueba tras fallar a nivel 1.
- Se usó el mapa 1 en un servidor temporal con la base m2qa269 en RAM. Para repetir en ese entorno, ejecutar herramientas/mounted_live_smoke.py con --native-pair --job N y --probe apuntando al ejecutable m2_game_probe compilado. Cada sesión prueba movimientos sin objetivo. No mide daño ni dibuja animaciones.
- El APK se verificó para ARM64 y x86_64 y se instaló en el emulador en la sesión previa. Al reanudar, el emulador agotó la memoria disponible incluso con 1280 MiB de RAM emulada. Quedan pendientes la comprobación visual y de daño con las clases nuevas, las otras seis combinaciones en red y un teléfono ARM64 físico.

## Partidas tras reconectar D

El motor de Docker disponible al reconectar D mostró el volumen metin2-local_database-data del 14 de diciembre. Se montó en solo lectura para copiarlo a m2inspect270 y se examinó la copia sin red. [Las cinco tablas pasaron la revisión](build/qa270/volume14.txt). Se encontraron 5 cuentas, 7 personajes, 275 objetos y 545 registros de misiones. La última actividad registrada es del 24 de noviembre de 2026. El [respaldo del 15 de noviembre](build/qa270/restart.txt) tenía 6 personajes y 254 objetos. No se sobrescribió el volumen habitual ni se conectaron partidas reales al servidor de pruebas. Falta confirmar el acceso al servidor habitual desde el cliente.
