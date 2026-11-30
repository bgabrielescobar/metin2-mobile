# Hito 199 · Recuperación de habitantes por turnos

Si Android recrea el contexto gráfico con una sesión activa, los mapas con catálogo precargado recuperan un modelo de NPC o monstruo a la vez. El mismo preparador que se usa al entrar al mapa decodifica los recursos en segundo plano y sube los datos a la GPU en bloques de hasta 2 MiB por turno. Los modelos aparecen conforme terminan de cargarse. Los mapas configurados para carga bajo demanda recuperan sus modelos cuando hacen falta.

El cliente usa el presupuesto de carga compartido con los demás modelos. Un traslado o cierre de sesión cancela la recuperación. El diagnóstico del mundo indica si la recuperación sigue pendiente. El terreno, el cielo y las sombras aún se reconstruyen de forma síncrona cuando se pierde el contexto. La compilación y la prueba en Samsung quedan pendientes. La última entrega firmada documentada es la 1.0.136.
