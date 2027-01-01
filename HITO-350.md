# Hito 350 · Recuperación en POCO M5

**96 % estimado (+0)** · Jade 1.0.306, compilación LAN 408 ARM64, Android 14, 2408 × 1080. Se usó el teléfono físico por ADB inalámbrico.

| Muestra | PSS | Memoria gráfica | Estado |
| --- | ---: | ---: | --- |
| [Acceso inicial](build/qa350/startup.log) | 221,1 MiB | 59,4 MiB | Recursos cargados. La prueba de recreación posterior no concluyó. |
| [Reapertura](build/qa350/recovery.json) | 132,2 MiB | 0,7 MiB | Proceso nuevo, recursos cargados, 10 comprobaciones del entorno superadas. La aplicación ya estaba en segundo plano al medir. |

Android registró LOW_MEMORY para el proceso 25313 a las 11:45:32, con importancia 400 y PSS de 133 MB. Tras abrir la aplicación de nuevo, el proceso 30439 alcanzó la pantalla de acceso. Las muestras corresponden a estados distintos y no demuestran ahorro de memoria ni una fuga. Falta repetir dos recreaciones consecutivas en primer plano.

## Pruebas de mundo pendientes

El servidor de prueba permitió crear y borrar personajes desde PC. En Android, Bahía Arena Negra no recibió los datos de prueba y Monte Trueno no confirmó la autenticación. El segundo intento se interrumpió antes de ejecutar las rutas. No hay mediciones de FPS en el mundo en este teléfono.

Ambas pruebas retiraron las cuentas, personajes, índices y accesos de prueba. Al limpiar el intento interrumpido se verificaron cero cuentas y cero personajes en la base temporal. Se cerró el contenedor de QA y se comprobó que el registro de procesos quedó vacío.

Para repetir la medición, mantener el juego visible desde la carga hasta el final del recorrido. Comparar memoria en el mismo mapa, posición y estado de la aplicación. Separar los resultados del [emulador](HITO-349.md).
