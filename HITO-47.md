# Hito 47 — Reconexión al cambiar de mapa

Al recibir un traslado del servidor, Android comprueba que las coordenadas correspondan a un mapa incluido. Muestra la carga, limpia el estado del mapa anterior y abre una conexión cifrada con el canal de destino. Recupera el mismo personaje y espera las coordenadas confirmadas antes de cargar su terreno. Ya dentro del mapa vuelve a habilitar los controles.

La reconexión admite la misma dirección del servidor y los puertos de juego configurados. Mantiene la clave de sesión en memoria hasta salir de la cuenta. La contraseña sigue borrándose tras la autenticación. Si la cuenta aún figura conectada al canal anterior, se realizan hasta cuatro reintentos dentro del plazo del traslado.

Por ahora Android tiene los recursos de las tres ciudades iniciales. Un traslado a un mapa sin recursos muestra un aviso. El personaje puede quedar guardado en ese destino por decisión del servidor. En ese caso se puede entrar desde PC. La incorporación de Ciudad 2 y la reanudación de la ruta de misión tras el portal quedan pendientes.

## Compilación y prueba

Desde `proyecto-multiplataforma`:

```powershell
python -B herramientas/build.py core
python -B herramientas/build.py pc
python -B herramientas/build.py android --apk
python -B herramientas/verify_python_artifacts.py
python -B -m unittest discover -s herramientas -p 'test*_*.py'
python -B herramientas/portal_live_smoke.py --timeout 45
```

La prueba cifrada simula dos canales de la misma dirección. Verifica que el cliente espere la comprobación de recursos, limpie el mapa de origen, vuelva a seleccionar el mismo personaje y complete la entrada en el destino. También comprueba el rechazo de una redirección a otra dirección.

La prueba LAN prepara un personaje temporal junto al portal real del mapa 3 a Shinsoo. El núcleo compartido recibe el traslado, abre una segunda conexión cifrada y entra en Shinsoo en `(450300, 905000)`, las coordenadas que anunció el servidor. El portal del servidor y sus configuraciones no se modifican. La cuenta y el personaje temporales se retiran al terminar.

Compilan PC y Android ARM64/x86_64. Pasaron 70 pruebas del núcleo, 410 de Python con una omitida y la auditoría de 116 bibliotecas Android. La prueba LAN verifica el protocolo y el atlas valida los tres destinos empaquetados. Falta comprobar la pantalla de carga y la llegada en el Samsung.
