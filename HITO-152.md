# Hito 152 · Apoyo del Chamán a aliados

Toca a otro jugador para seleccionarlo. Android muestra su modelo base, movimiento, sombra y nombre al seleccionarlo. Las armaduras y armas de otros jugadores quedan pendientes.

El Chamán puede usar **Curación, Bendición, Reflejar, Ayuda del Dragón, Rapidez y Ataque** sobre un jugador del mismo reino cuando el servidor confirma la selección. Bendición tiene 8 m de alcance y las demás tienen 10 m. Si hay un obstáculo o falta acercarse, el juego muestra un aviso. Puedes cerrar la selección para volver a lanzar el hechizo sobre tu personaje.

El destello aparece sobre el destinatario cuando se registra el gasto de maná del lanzamiento. El servidor procesa la curación, la retirada de estados y los efectos de apoyo.

Las pruebas de red verificaron que Curación y Bendición envían el identificador correcto del aliado, aplican los límites de reino y alcance y conservan intacta la vida del Chamán. Pasaron cinco suites nativas y 423 pruebas de Python. Una quedó omitida. La prueba en el Samsung con dos jugadores en el servidor queda pendiente.

[APK de Android 1.0.52](entregas/Metin2-Base-Android.apk)
