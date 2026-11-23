# Android 0.65.0 — Controles, cámara y combo

El ataque normal queda abajo a la derecha como botón principal. A su izquierda quedan tres habilidades redondas en arco y arriba a la derecha está el selector de objetivo. Los botones usan los iconos y el marco de Metin2. Solo la zona circular acepta la pulsación. El número del botón de ataque indica la etapa del combo y los iconos de habilidad muestran los segundos de recarga.

Arriba a la izquierda están el nivel, la vida y el maná. Debajo aparecen las cuatro esferas y el porcentaje de EXP. La palanca queda abajo a la izquierda, dentro del área segura. Tocar el borde de la palanca comienza con el eje en reposo y permite usar el pulgar desde ese punto.

Arrastra con un dedo sobre el mapa para girar e inclinar la cámara. Separa o junta dos dedos para acercarte o alejarte. Al levantar uno de ellos, puedes seguir girando con el otro. La cámara interpola giro, inclinación y distancia. Acorta el recorrido inmediatamente frente a un obstáculo y recupera la distancia de manera gradual al dejarlo atrás.

El combo del guerrero conserva los archivos y tiempos de impacto de PC. Usa transiciones breves del cuerpo, arma y sombra al iniciar, encadenar un golpe o volver a reposo. Las animaciones dejan fuera el fotograma de cierre si repite el inicio. Una pulsación táctil temprana puede preparar el próximo golpe antes de su ventana habitual, que sigue siendo la que determina cuándo sale el ataque.

## Comandos

Desde `proyecto-multiplataforma`.

```powershell
python -B herramientas/build.py core
python -B herramientas/build.py pc
python -B herramientas/build.py android --apk
python -B herramientas/verify_python_artifacts.py
python -B -m unittest discover -s herramientas -p 'test*_*.py'
```

## Verificación

Las pruebas compartidas comprueban la geometría táctil, la captura del pulgar, el gesto de zoom, el giro al levantar un dedo, la recuperación de cámara, la ventana de entrada del combo y la última pose antes del reposo. El renderizador GLES dibujó las transiciones del guerrero y la guerrera con espada y guja. Los fotogramas de inicio de cada transición conservaron exactamente la imagen y la silueta de la pose anterior. La vista de la interfaz es una composición de referencia en proporción 20:9 con los recursos originales y las coordenadas del cliente.

[Vista previa de los controles](verificacion/hito-65-controles.png) · [Informe de verificación](verificacion/hito-65.json).

Queda la prueba táctil en el Samsung.
