# Hito 281 · Habilidades, chat y audio en Android 1.0.239

[APK](build/qa281/1.0.239.apk) · [Paquete 341](build/qa281/package.txt) · [Firma](build/qa281/apk-verify.log) · [Avance estimado](AVANCE-PORT.md) **77 %**

SHA-256 `addcac00885e3748ae392565957c300d2af79ec36898afdb9dc4c0ea0a975e07`

## Combate

La ficha identifica el tipo de disparo y su alcance. El contador de sincronía ahora reconoce las animaciones de clase y exige que arma y personaje se dibujen con el mismo fotograma. En 1.0.238 solo detectaba los clips directos del guerrero.

[Prueba](herramientas/projectile_live_smoke.py) en emulador Android 14 x86_64 de 1 GB con servidor local. Cada sesión prepara un personaje temporal de nivel 5 con doctrina, equipo y cuatro puntos. Desde la pantalla de habilidades se aprende una técnica y se usa contra un enemigo. Se exige un lanzamiento, consumo de maná, sincronía, fin del ataque y daño positivo. Los eventos de daño no representan puntos de vida.

| Prueba | Disparos | Golpes directos enviados | Fotogramas sincronizados | Eventos con daño | Resultado |
|---|---:|---:|---:|---:|---|
| [Giro de espada](build/qa281/giro239.json) | 0 | 6 | 76 | 6 | OK |
| [Golpe de espada](build/qa281/guerrero239.json) | 1 | 0 | 29 | 1 | OK |
| [Nube tóxica](build/qa281/ninja239.json) | 1 | 0 | 46 | 2 | OK |
| [Flecha de fuego](build/qa281/arco239.json) | 1 | 0 | 39 | 1 | OK |
| [Anular magia](build/qa281/disipar239.json) | 1 | 0 | 34 | 1 | OK |
| [Golpe oscuro](build/qa281/sura239.json) | 1 | 0 | 22 | 1 | OK |
| [Talismán volador](build/qa281/chaman239.json) | 1 | 0 | 58 | 0 | SHOT_DAMAGE |
| [Talismán volador A](build/qa281/talismanA239.json) | 1 | 0 | 58 | 1 | OK |
| [Talismán volador B](build/qa281/talismanB239.json) | 1 | 0 | 57 | 1 | OK |
| [Garra del relámpago](build/qa281/garra239.json) | 1 | 0 | 32 | 1 | OK |

Talismán volador consumió maná sin daño observado en el primer ensayo. Las dos repeticiones con personajes nuevos pasaron sin cambiar la APK. La causa sigue abierta. La muestra cubre una habilidad por doctrina. Faltan las demás habilidades, pruebas sostenidas y un teléfono ARM64.

## Comunicación y sonido

[Chat de mapa y privado](build/qa281/chat239.json) con un segundo cliente local. Se probaron las horas, la vista ampliada, la respuesta de mapa, el aislamiento del privado y la limpieza del historial. Se añadió un aviso de dos notas de 250 ms para mensajes privados entrantes, limitado a uno por lote. Los contadores de diagnóstico guardan cantidades y longitud del borrador sin copiar el mensaje.

[Registro Android](build/qa281/chat239.audio.log) con tres pistas iniciadas y aviso 999 aceptado por SoundPool. Quedan pendientes la escucha en teléfono, los demás canales y la comparación con PC. No se registró efecto propio para [Nube tóxica](build/qa281/ninja239.audio.log).

[490 pruebas de herramientas](build/qa281/regression.log) · [12 pruebas nativas](build/qa281/native-all.log) · [Limpieza del servidor temporal](build/qa281/cleanup.txt)
