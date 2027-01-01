# Android 0.60.0 — Combate con armas de dos manos

**Atacar** usa el arma equipada para elegir el combo del guerrero y la guerrera. Con un arma de dos manos se puede iniciar el combate al entrar en alcance y pulsar de nuevo durante cada golpe para preparar el siguiente, hasta cuatro. Cada impacto usa su propio tiempo. El servidor confirma el daño y la vida del enemigo. Si cambia el arma equipada, se cancela la secuencia activa.

Los recursos provienen de los cuatro archivos \`twohand_sword/combo_*.msa\` y sus animaciones de PC para cada guerrero. Android carga el movimiento del cuerpo y la posición del arma del mismo fotograma. Las pruebas de recursos reconstruyeron las 16 apariencias del guerrero con 16 animaciones cada una. El mayor conjunto de poses ocupa 51.384.480 bytes, dentro del límite de 64 MiB.

El trabajo de este hito cubre el ataque normal del guerrero. Las habilidades con arma de dos manos y los ataques de las demás clases siguen pendientes.

## Comandos de compilación y verificación

Desde \`proyecto-multiplataforma\` con MSVC, Android SDK y los conversores locales disponibles.

\`\`\`powershell
python -B herramientas/combo_assets.py
python -B herramientas/build.py core
python -B herramientas/build.py pc
python -B herramientas/build.py android --apk
python -B herramientas/verificar_recursos_combo.py
python -B herramientas/verify_python_artifacts.py
python -B -m unittest discover -s herramientas -p 'test*_*.py'
\`\`\`

El contrato cifrado recorre los cuatro golpes con cada tipo de arma. La prueba rechaza el impacto anticipado y el cambio de modo en medio del combo. El verificador compara los archivos fuente con los paquetes de PC, los recursos convertidos con la APK y los fotogramas reconstruidos con el modelo original. La APK conserva 2.200 recursos anteriores, actualiza el catálogo de combate y agrega 16 archivos de animación y de posición del arma.

En el Samsung se instaló la 0.60.0 y se equipó la Guja en un personaje temporal. Una pulsación de Atacar inició el primer golpe. Se comprobó un envío de ataque, un evento de daño confirmado por el servidor y la sincronización entre el cuerpo y el arma. La prueba cerró el objetivo, volvió al menú y retiró las dos cuentas temporales, sus personajes y la entrada de diagnóstico. La secuencia completa se comprobó en el núcleo compartido.

Pasaron 70 pruebas de CTest y 421 de Python, con una omitida. Compilaron PC, Android ARM64 y Android x86_64. [Informe de verificación](verificacion/hito-60.json).
