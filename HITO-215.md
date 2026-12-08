# Hito 215 · Identidad del objetivo durante el acercamiento

Android 1.0.175 conserva la generación del actor elegido para una habilidad ofensiva. Si el actor desaparece o el servidor reutiliza su identificador durante el acercamiento, el cliente cancela la orden. Los impactos por área también descartan al sustituto del objetivo principal durante el lanzamiento.

El Guerrero conserva ocho habilidades utilizables. Corte de tres maneras y Rociada siguen disponibles para aprendizaje; su lanzamiento y presentación están pendientes.

En los archivos MSA del parche de PC, ambos modelos de Guerrero tienen tres eventos con procesamiento de impacto en Corte de tres maneras para cada uno de los cuatro grados. Los ocho archivos equivalentes de Rociada tienen cero. La rama IsChargeSkill de char_skill.cpp aplica la carga y calcula el impacto sobre la víctima en el servidor.
