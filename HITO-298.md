# Hito 298 · Presupuesto del taller

[APK 1.0.255, código 357](build/qa298b/Metin2-Base-Android.apk) · [Firma](build/qa298b/apk-verify.log) · [SHA-256 instalado](build/qa298b/installed.sha256)

El taller calcula los intentos disponibles según el Yang y los materiales sin equipar. Muestra el primer material que falta o el déficit de Yang y bloquea Preparar si faltan recursos. El porcentaje corresponde a cada intento. Cada confirmación autoriza una sola fabricación.

En cinco sesiones del emulador de 1 GB se comprobó que el filtro conserva la selección, que una receta vecina queda bloqueada y que tras confirmar una vez y reconectar quedan materiales para otro intento y 100 000 Yang. La versión 1.0.254 cubrió 50813, 50814 y 50816. La 1.0.255 cubrió 50815 y 50816. Las dos primeras recetas produjeron una unidad cada una y las dos últimas produjeron 100 por intento.

[Recetas](build/qa298b/batch16/party-bench-recipes.png) · [Faltantes](build/qa298b/batch16/party-bench-shortage.png) · [Confirmación](build/qa298b/batch16/party-bench-quote.png)

Se sustituyeron 540 nombres Unknown Item por 90 nombres de cinturones con nivel y 450 referencias numéricas. Las pruebas nativas cubren cantidades exactas y faltantes para 107 recetas.

[Resultados y retirada de personajes](build/qa298b/summary.json) · [Comprobador](build/qa298b/check.py) · [533 pruebas](build/qa298b/regression.log) · [Dos pruebas nativas](build/qa298/ctest.log)

[Avance estimado](AVANCE-PORT.md) **85 %** (+0). Pendiente contrastar en Samsung y PC.
