# Hito 196 · Carga inicial de habitantes por turnos

Android 1.0.156 usa el mismo preparador de modelos para los habitantes que se cargan antes de entrar y para los que se cargan bajo demanda. Durante la entrada se prepara un modelo a la vez en segundo plano y se suben su geometría, texturas y poses en bloques con un máximo de 2 MiB por turno. Los modelos ya publicados se conservan hasta completar el catálogo del mapa.

Los mapas configurados para cargar actores bajo demanda siguen entrando después de validar su catálogo. En los demás mapas, el cliente espera a que estén listos todos los habitantes previstos antes de iniciar la preparación final del personaje. Una entrada cancelada descarta el modelo parcial y los recursos del mapa.

La lectura inicial del catálogo sigue en el hilo principal, incluida la lectura de límites de catálogos antiguos. La recuperación gráfica de un mapa publicado conserva su carga habitual. La versión queda en código, con la compilación y la comprobación en Samsung pendientes. La última entrega firmada documentada es la 1.0.136.
