# Cámara táctil y teclado — 0.11.1

Instalado y probado en el Samsung SM-S731B, ARM64/API 36, el 31 de octubre de 2026.

- Tocar y soltar sigue seleccionando un objetivo o indicando un destino.
- Arrastrar un dedo sobre el mundo gira e inclina la cámara alrededor del personaje.
- Separar dos dedos acerca la cámara; juntarlos la aleja. Desplazar ambos dedos también gira la vista.
- Levantar los dedos después de un gesto no genera una orden de caminar. Los controles de la interfaz conservan sus toques.

La distancia está limitada a 600–6.000 unidades; la inclinación a 25–75 grados. La cámara continúa siguiendo al personaje y conserva su vista al recuperar EGL. Una sesión nueva restaura la vista inicial. No es una cámara de vuelo libre. Se comprueba la altura del terreno en la posición del ojo, pero todavía no hay colisión completa con edificios. Los materiales del terreno siguen siendo provisionales; el cielo y los objetos completos del mapa continúan pendientes.

Se cambió **Teclado Samsung → Modo → Vista horizontal → Teclado estándar** en el teléfono. Esta es una preferencia del teclado y también afecta a otras aplicaciones en horizontal; el APK no modifica ni impone esa preferencia en otros dispositivos. La captura del acceso muestra un teclado continuo, con la contraseña oculta. Se mantienen el teclado nativo, sus acciones Siguiente/Realizado y el borrado al pasar a segundo plano.

Pasaron los 22 contratos del núcleo y las auditorías de las 116 bibliotecas Android. La prueba física envió eventos Android reales de uno y dos dedos en dos escenarios con personajes temporales propios. Comprobó giro, acercamiento, alejamiento, liberación del gesto, selección y cierre del objetivo, sin MOVE/STOP del personaje. Los personajes y cachés se borraron mediante el protocolo normal; se retiraron cuentas, índices y la marca privada de prueba. Las capturas de zoom y alejamiento se revisaron visualmente.

La evidencia está en `verificacion/ajuste-camara-0.11.1.json` y las imágenes `camara-0.11.1-*.png`. La prueba física corresponde a este Samsung; x86_64 está compilado y auditado.

Desde `metin2-local`, con el teléfono autorizado y el servidor LAN activo:

```powershell
python -B proyecto-multiplataforma/herramientas/build.py core
python -B proyecto-multiplataforma/herramientas/build.py android --apk
python -B proyecto-multiplataforma/herramientas/verify_python_artifacts.py
python -B proyecto-multiplataforma/herramientas/android_smoke.py --install --exercise
python -B proyecto-multiplataforma/herramientas/camera_live_smoke.py
```

Para reconstruir utiliza los fuentes actualizados de `entregas/ajuste-camara-0.11.1/`, los recursos del hito 11, actores del hito 10, modelos de jugadores del hito 08 y CPython del hito 03. No hace falta reconvertir modelos. Los cambios conservan el arte original y no incorporan conversaciones, comercio o combate.
