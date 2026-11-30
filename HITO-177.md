# Hito 177 · Rendimiento, memoria y empaquetado en Android

La versión 1.0.137 reúne las mejoras del cliente Android en gestión de modelos y preparación de entregas.

- NPC, jugadores remotos, equipo, botín e invocaciones preparan sus recursos en segundo plano. Se admiten hasta dos modelos en preparación o con una subida pendiente. Los modelos grandes transfieren geometría, texturas y poses en bloques de hasta 2 MiB por turno.
- Cada subida parcial reserva espacio en su caché hasta que el modelo se publica o se cancela. El diagnóstico muestra por categoría el presupuesto, los bytes residentes y reservados, y los bytes que aún quedan por transferir. Las cifras corresponden a los datos de los modelos.
- Al pasar a segundo plano, se cancelan las preparaciones y se liberan las subidas parciales. Las cachés de NPC, equipo y botín pueden descartar modelos que quedaron fuera del último fotograma.
- Los diagnósticos se escriben en segundo plano. El informe periódico del mundo agrupa los cambios de red y conserva los informes inmediatos de eventos.
- El empaquetador verifica la firma antes de sustituir la entrega. Los archivos intermedios se guardan en una carpeta temporal y se retiran al finalizar. El cálculo de SHA-256 lee el APK por bloques.

## Entrega y validación

Se eliminaron 325 carpetas temporales de empaquetados anteriores, con 25.108.999 bytes de archivos. Solo se encontró un APK de Metin2, la entrega firmada 1.0.136, que se conserva con su firma y su suma SHA-256.

La 1.0.137 queda disponible como código. La compilación, el APK y la comprobación en el Samsung quedan pendientes.
