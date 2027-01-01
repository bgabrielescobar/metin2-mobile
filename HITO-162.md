# Hito 162 · Destello al recibir una mejora

Android muestra un destello de menos de un segundo cuando el servidor añade una de las doce auras del hito anterior a un jugador cercano. El efecto aparece sobre quien recibe la mejora y conserva el color de su aura. Si llegan varias mejoras juntas, cada una tiene su propio tiempo de inicio.

Al aparecer un jugador con mejoras activas se dibujan sus auras persistentes. El destello nuevo requiere un cambio de estado en una actualización del servidor. Si se repite la misma actualización o se renueva una mejora sin cambiar el estado, el destello conserva su tiempo original. Si el servidor retira la mejora, se cancela el destello.

Las pruebas de red cubren aparición con una mejora, aplicación, repetición y retirada. Queda pendiente la prueba visual con dos jugadores en el Samsung.

[APK de Android 1.0.62](entregas/Metin2-Base-Android.apk)
