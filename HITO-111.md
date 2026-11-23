# Hito 111 · Separación de números de daño

Cuando coinciden varios golpes, el cliente busca un hueco cerca del impacto para mostrar cada número. El número conserva su desplazamiento mientras sube y se desvanece, incluso cuando desaparecen otros golpes de la ráfaga.

Los críticos mantienen su tamaño mayor y el daño recibido se distingue con el signo menos y tonos rojos. **Ajustes → Números de daño** controla qué cifras aparecen.

La prueba local comprobó ocho cifras simultáneas sin solapamiento en el escenario de prueba, la incorporación de otro golpe, la estabilidad al vencer otras cifras y la colocación cerca del borde. Pasó la prueba del HUD y pasaron 421 pruebas de Python, con una omitida. Se verificaron la firma, la versión, el SHA-256 y las bibliotecas ARM64 y x86-64. La revisión visual en el Samsung queda pendiente.

[APK de Android 1.0.11](entregas/Metin2-Base-Android.apk)
