# Hito 346 · Prueba de presentación adaptativa

[Mediciones](build/qa347/pacing.json) · [Gráficas](build/qa347/informe.html) · [Entrega](HITO-347.md)

En Jade 1.0.303 se pidió una hora de presentación solo cuando el juego enviaba dos imágenes con menos de medio periodo de refresco entre ellas. La protección se basó en el número de fotogramas dibujados. El emulador produjo más imágenes de las que llegó a presentar, de modo que la protección no evitó la caída del rendimiento visible.

| Mapa | FPS | Intervalo p95 | Más de 25 ms |
|---|---:|---:|---:|
| Bahía Arena Negra | 48,72 | 32,35 ms | 188 de 590 |
| Monte Trueno | 46,86 | 32,26 ms | 213 de 571 |

En una segunda ventana de diagnóstico, el proceso de prueba de Windows solicitó temporalmente un temporizador de 1 ms y liberó la solicitud al terminar. Las medias fueron [50,75 FPS en Bahía](build/qa346b/route-301-10101/host-clock.json) y [45,61 FPS en Monte Trueno](build/qa346b/route-302-10104/host-clock.json). No se obtuvo una mejora consistente. Este ensayo se excluyó de la comparación principal.

Se retiraron las solicitudes de hora de presentación. La siguiente versión conserva la presentación habitual de EGL y filtra el paso del tiempo de la cámara y las animaciones.

**Avance del port · 96 % (+0).** Se descartó la 1.0.303 como entrega.
