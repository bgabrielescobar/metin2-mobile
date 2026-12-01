# Hito 205 · Prioridad de precarga en los cruces

Android 1.0.165 ordena las celdas vecinas pendientes por su distancia al punto donde la ruta o el joystick prevé que el personaje cruce el borde. La lectura de terreno, sombras, tintes y agua respeta ese orden. La GPU sigue la misma prioridad.

Cuando sobra presupuesto tras completar una celda, la precarga puede empezar la siguiente durante el mismo fotograma. El turno mantiene el tope conjunto de 2 MiB. La prioridad se calcula al iniciar la precarga y se mantiene mientras siga apuntando a la misma celda. Si el personaje llega antes de que termine, el cruce puede completar de forma síncrona los bloques pendientes.

La biblioteca ARM64 se compiló y enlazó con el NDK. Quedan pendientes el APK y la medición en Samsung.
