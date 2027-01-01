# Hito 286 · Batalla y bandera en Android 1.0.243

[APK](build/qa286/1.0.243.apk) · [Firma v2 y v3](build/qa286/apk-verify.log) · [Avance estimado](AVANCE-PORT.md) **79 %**

En Social → Gremio, **Entrar en guerra** abre la confirmación del servidor. El cliente comprueba que la carta en español corresponde a un único rival activo de batalla o bandera y vuelve a comprobarlo al soltar el botón. Para otras traducciones se conserva el diario.

## Pruebas con el servidor local

QaAmber declaró desde Android. QaAzure aceptó desde un segundo cliente nativo. Ambos entraron como participantes por el canal 99. Cada gremio tenía un líder conectado y siete miembros de prueba desconectados.

- **Batalla** · [Entrada al mapa 110](build/qa286/party-battle-map.png), [marcador 0–0](build/qa286/party-battle-score.png) y [regreso al pueblo](build/qa286/party-battle-return.png). Sin combate en esta prueba. [Registro](build/qa286/battle.log).
- **Bandera** · En el [mapa 111](build/qa286/party-flag-map.png), QaAzure recogió la bandera de QaAmber y la llevó a su base. Android mostró [0–1](build/qa286/party-flag-capture.png) y [regresó al pueblo](build/qa286/party-flag-return.png). [Registro](build/qa286/flag.log) y [canal 99](build/qa286/flag-channel.log).

El rival se retiró deliberadamente. Al agotarse la espera antes de los cinco minutos, el servidor anotó un empate para cada gremio en cada prueba. El punto de bandera fue parcial. Se retiraron las cuentas, el acceso temporal de pruebas y la [base efímera](build/qa286/cleanup.txt).

## Rendimiento y alcance

Emulador Android 14 x86_64, 1 GB, 800 × 450. SurfaceFlinger midió la presentación con el personaje Android quieto, sin combate.

| Modo | Segundos | FPS medios | p95 (ms) | Máximo (ms) | Intervalos >100 ms |
|---|---:|---:|---:|---:|---:|
| Batalla | 60,068 | 59,98 | 19,315 | 32,337 | 0 |
| Bandera | 60,466 | 59,75 | 18,654 | 65,929 | 0 |

[490 pruebas de regresión](build/qa286/regression.log) y [prueba nativa del cliente](build/qa286/ctest.log) superadas. El APK incluye arm64-v8a y x86_64. SHA-256 4b03328e42490a5c6de8c38abded843fccab4a2eb48ae79f2df4a185965b4698

La cámara apareció muy cerca del personaje al entrar en bandera. La captura inicial no permite confirmar que el modelo de la bandera se vea correctamente. Quedan la captura táctil desde Android, el combate en batalla, la victoria por puntos y la comparación con PC en teléfono físico. El área PvP conserva 3/4.
