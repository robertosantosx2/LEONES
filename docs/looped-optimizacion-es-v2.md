# Looped Optimización — Estudio técnico (versión 2)

**Informe técnico y guía de decisiones de implementación** sobre optimización de modelos de lenguaje *looped* (profundidad recurrente / model-loop).

**Versión:** 2.0  
**Fecha:** 17 de diciembre de 2026  
**Estado:** estudio y propuesta de implementación; las hipótesis de rendimiento para Qwen4-35B-A3B Looped siguen pendientes de validación experimental en el hardware objetivo.

> **Relación con la versión anterior:** esta versión amplía y corrige el análisis con evidencia sobre qué computa realmente cada loop, cuándo la recurrencia ayuda al razonamiento y qué optimizaciones reducen latencia o presión de memoria. La versión 1 se conserva intacta en [looped-optimizacion-es.md](looped-optimizacion-es.md).

## 1. Resumen ejecutivo

Los modelos *looped* reutilizan un bloque de Transformer varias veces sobre el estado latente de cada token. Esto aumenta la profundidad de cómputo en inferencia sin multiplicar proporcionalmente los parámetros almacenados, pero añade coste por token, tráfico de memoria y, según la arquitectura, KV-cache adicional.

La evidencia nueva obliga a precisar una interpretación central: **un loop no equivale, en general, a un paso discreto de razonamiento**. En ocho modelos estudiados por Zhu et al., los loops posteriores conservan el token top-1 y refinan su probabilidad en el 42–68 % de los casos, mientras que cambian el top-1 en el 3–22 %. La recurrencia sí puede integrar información intermedia y mejorar tareas con presupuesto de tokens limitado, pero no sustituye universalmente a una cadena de razonamiento explícita.

Por tanto, la estrategia recomendada para LEONES no es maximizar el número de loops ni detenerlos por una supuesta convergencia del estado. Es **medir el valor marginal de cada loop y optimizar por separado calidad, latencia, throughput y memoria**:

1. Instrumentar logits/entropía/estado por loop y medir estabilidad de predicción, sin usarla por sí sola como criterio de parada.
2. Priorizar especulación desde loops tempranos con verificación posterior, empezando por un modo conservador y medible.
3. Evaluar KV-sharing como optimización de capacidad y throughput bajo un presupuesto de memoria explícito, con pruebas de calidad.
4. Mantener el razonamiento textual y las herramientas/verificadores como mecanismos complementarios; no asumir que más loops reemplazan CoT.
5. Tratar Final-Loop Mixtures como cambio de arquitectura que requiere entrenamiento/adaptación, no como una optimización de runtime aplicable directamente a un retrofit congelado.
6. Separar control de bucles improductivos y verificación de respuestas (LoopCD/Cortheon) de las optimizaciones del decoder; medirlas como una capa de agente.

## 2. Modelo mental: qué aporta realmente la recurrencia

Un modelo looped aplica repetidamente un bloque compartido de capas a una representación latente antes de emitir el siguiente token. Conviene distinguir tres magnitudes:

- **Profundidad recurrente:** número de pasadas internas por token.
- **Longitud de razonamiento visible:** tokens de CoT o explicación generados antes de responder.
- **Cómputo total:** FLOPs consumidos en prompt, pasadas recurrentes, CoT y respuesta.

No son intercambiables. Aumentar la profundidad puede mejorar el procesamiento latente por token, pero también encarece cada token generado. Aumentar CoT consume más tokens, aunque puede aportar contenido intermedio explícito que la recurrencia no reproduce necesariamente.

### 2.1 Refinamiento frente a sustitución de predicción

El estudio **Do Loops Count as Reasoning Steps?** analiza predicciones y estados ocultos después de cada loop en ocho modelos abiertos. En los tokens generados por los propios modelos:

- Los loops 2…T refinan la predicción —mantienen el top-1, elevan su probabilidad y reducen la entropía— en el 42–68 % de los casos.
- Cambian el token top-1 en el 3–22 %.
- En respuestas matemáticas corregidas entre el primer loop y el último, solo el 2–16 % muestra primero un resultado intermedio de referencia como top-1; el patrón de refinamiento aparece al menos cuatro veces más a menudo. La fuerza estadística de este análisis varía por modelo.

La conclusión no es que los loops nunca razonen. En tareas de *lookup* multi-hop, por ejemplo, Inkling-V mejora del 32 % al 82 % en consultas de tres saltos tras tres loops. Las intervenciones sobre el estado del sujeto también muestran que loops posteriores pueden utilizar información que se transporta en la representación. El efecto, sin embargo, es dependiente del modelo y de la tarea.

**Implicación de diseño:** los loops tempranos pueden ser buenos predictores/drafters y los posteriores pueden actuar como refinadores/verificadores. No se debe asignar semántica fija de «paso de razonamiento 1, 2, 3» a cada iteración sin evidencia específica del modelo.

### 2.2 Más loops frente a más CoT

En la evaluación de Inkling-V sobre 128 preguntas GSM8K, tres loops superan a uno cuando el presupuesto de CoT es limitado: con límite de 192 tokens, resuelven 111 frente a 98; sin CoT, 64 frente a 44.

Pero al comparar configuraciones con cómputo igualado, nueve de diez configuraciones de tres o cinco loops son igualadas o superadas por una configuración más barata de un loop. La excepción reportada es tres loops sin CoT. El estudio es acotado —un modelo y 128 preguntas para esta comparación—, pero desaconseja la idea de que añadir loops sea siempre la mejor inversión del presupuesto de inferencia.

**Decisión:** la política de runtime debe optimizar una función objetivo explícita (calidad bajo límite de latencia, tokens o memoria), no maximizar profundidad. En tareas que admiten razonamiento explícito, comparar siempre «más loops» contra «más CoT» bajo el mismo presupuesto de cómputo.

### 2.3 La convergencia del estado no es un criterio de parada fiable

La estabilización del token top-1 y la convergencia del estado oculto son fenómenos distintos. El trabajo observa baja tasa de cambio top-1 al loop final en varios modelos, aunque sus dinámicas internas pueden converger, derivar u oscilar. Una regla que detiene el cómputo cuando el cambio de estado cae por debajo de un umbral puede detener todas las preguntas y aun así dejar muchas respuestas incorrectas, incluso a profundidades elevadas.

**Decisión:** no implementar *early exit* basado únicamente en norma de delta, similitud coseno, aparente convergencia o estabilidad del top-1. Cualquier parada dinámica debe calibrarse con datos etiquetados, medir falsos positivos y mantener un fallback al número de loops de referencia.

## 3. Mapa de técnicas y qué optimiza cada una

| Técnica | Eje | Beneficio buscado | Coste/riesgo principal | Tipo de cambio |
|---|---|---|---|---|
| 2DSD | Tokens + profundidad | Menor latencia de decode y mejor uso del trabajo entre loops | Scheduler/forks/verificación; complejidad de corrección | Runtime + posible distillation |
| Self-speculation desde loop temprano | Tokens dentro de la recurrencia | Usar predicción temprana como draft y verificar después | No reduce FLOPs por sí sola; saturación puede anular la ganancia | Runtime |
| Cross-loop KV-sharing | Memoria KV | Más throughput/capacidad con límite de memoria | Dependencia de arquitectura y posible variación de calidad | Runtime/cache |
| Final-Loop Mixture | Arquitectura | Gastar cómputo ramificando el último loop | Requiere entrenamiento o adaptación | Modelo |
| LoopCD | Control de generación | Cortar ciclos de pensamiento improductivos | Riesgo de truncar razonamiento útil | Runtime/agente |
| Cortheon | Verificación/herramientas | Aumentar fiabilidad mediante herramientas y verificadores | Coste de herramientas y diseño de protocolos | Agente |
| CoT explícito | Tokens | Exponer pasos intermedios útiles | Más tokens y latencia | Prompt/modelo |

## 4. Especulación y decodificación: 2DSD y predicciones tempranas

### 4.1 2DSD: especulación bidimensional

**2DSD: Two-Dimensional Speculative Decoding for Looped Language Models** amplía la especulación clásica en tokens con un segundo eje: la profundidad recurrente.

- **Eje de tokens:** un drafter por bloques (por ejemplo, DFlash/DFlash-2) propone varios tokens futuros.
- **Eje de loops:** las predicciones de loops tempranos permiten adelantar trabajo de tokens posteriores.
- **Verificación:** el schedule usa revisión, bifurcación ante desacuerdo y verificación final. El objetivo es preservar exactamente la distribución del modelo objetivo (greedy y sampling), no aceptar aproximaciones silenciosas.
- **Memoria:** incorpora KV-sharing del último loop con una ventana local para tokens todavía en vuelo.

El trabajo reporta speedups de hasta 7,64× de media geométrica en sus configuraciones H100 y resultados también en L40S/A100. Son resultados de sus modelos, hardware y benchmarks; no deben trasladarse como promesa de rendimiento a Qwen4, a una GPU de 4 GiB o a una implementación distinta.

### 4.2 Self-speculation con loops tempranos

Zhu et al. encuentran que las predicciones de loops tempranos ya contienen una buena parte de la decisión final. En self-speculative decoding, el loop temprano propone y el loop posterior verifica. Reportan una reducción mediana del tiempo por token del 8–37 % en una sola petición.

La mejora no implica menos cómputo total: el trabajo especulativo se sigue ejecutando. Bajo concurrencia alta, cuando la GPU ya está saturada, algunos modelos empeoran entre un 6–12 % y otros solo mejoran un 2–8 %. Es una optimización de latencia/planificación, no una reducción automática de FLOPs.

**Decisión de implementación:** introducir un modo de especulación temprana separado del decoder baseline, con contadores de propuestas, aceptaciones, rechazos, trabajo repetido, latencia por token y throughput por nivel de concurrencia. No activarlo por defecto hasta demostrar beneficio en el hardware y modelo concretos.

### 4.3 Relación entre 2DSD y self-speculation

Son enfoques relacionados, pero no idénticos. El resultado de self-speculation respalda la premisa de que las predicciones tempranas pueden servir de draft. 2DSD añade un scheduler bidimensional, manejo de dependencias entre tokens/loops y garantías de verificación. No se debe afirmar que una implementación simple de self-speculation hereda automáticamente las garantías ni los resultados de 2DSD.

## 5. KV-cache: compartir para ganar capacidad, no asumir que desaparece el coste

El estudio de Zhu et al. evalúa compartir claves y valores de un loop posterior para que los tokens siguientes los reutilicen. Bajo presupuestos de memoria iguales, reporta un aumento de throughput del 2–32 % en 23 de 24 combinaciones de modelo/presupuesto. En una evaluación GSM8K separada, los cambios de precisión abarcan de −3,8 a +1,0 puntos porcentuales en los siete modelos que resolvían esas preguntas.

2DSD también utiliza KV-sharing del último loop y observa ventajas crecientes en contextos largos en sus modelos.

**Interpretación:** KV-sharing es principalmente una palanca de memoria y throughput bajo una restricción de capacidad. No equivale a eliminar el KV-cache ni demuestra que toda forma de sharing sea exacta o inocua en cualquier arquitectura.

**Decisiones:**

1. Implementar primero una ruta de referencia sin sharing y una ruta experimental con sharing explícito.
2. Documentar qué loop produce cada K/V, qué posiciones pueden reutilizarlo y qué ventana local debe mantenerse para tokens en vuelo.
3. Medir memoria máxima, bytes transferidos, tokens/s, latencia p50/p95 y calidad en contextos cortos y largos.
4. Mantener un interruptor para desactivar sharing y comparar resultados reproduciblemente.
5. No mezclar cambios de KV-sharing con cambios de scheduler en el mismo experimento inicial: aislar variables.

## 6. Final-Loop Mixtures: gastar profundidad en anchura

**Loop Deeper or Branch Wider? Final-Loop Mixtures for Looped Language Models** propone ejecutar los primeros L−1 loops una vez y ramificar el último loop K veces en paralelo, mezclando las predicciones con una compuerta aprendida. Con K=2, el coste de entrenamiento por token se compara con un modelo que añade un loop secuencial; el trabajo encuentra ventajas de calidad en sus configuraciones y menor tiempo por token en batch 1.

Esta técnica cambia la arquitectura y necesita parámetros aprendidos (offsets/gate). No es un simple cambio de scheduler y no puede activarse directamente sobre un adapter congelado sin entrenar o adaptar los componentes requeridos.

**Decisión para Qwen4-35B-A3B Looped:** mantenerlo como línea de investigación de segunda fase. Antes de plantear entrenamiento, medir el rendimiento marginal de T=2 frente a T=3 y estudiar si el formato del adapter permite representar ramas paralelas del último pass. No reemplazar un pass secuencial por dos ramas por intuición: hace falta checkpoint, entrenamiento/adaptación y evaluación pareada.

## 7. Control de razonamiento y verificación: LoopCD + Cortheon

LoopCD-Cortheon aborda un problema distinto del coste arquitectónico:

- **LoopCD-Logits:** intenta detectar y cortar ciclos internos de pensamiento o generación improductiva.
- **Gated Cortheon:** enruta tareas a verificadores/herramientas (Python, SymPy, Z3 o ejecución controlada).
- **Rescate de tool calls:** corrige pérdidas de llamadas a herramientas en el flujo de agente.

Su valor potencial está en reducir trabajo inútil y elevar la tasa de tareas resueltas, especialmente en coding/matemáticas. No debe confundirse con una mejora del throughput raw del modelo: el uso de herramientas añade latencia y el corte prematuro puede eliminar razonamiento útil.

**Decisión:** mantener LoopCD/Cortheon en la capa de agente, detrás de interfaces observables. Medir por separado: tasa de tareas resueltas, exactitud verificada, tokens generados, loops consumidos, llamadas a herramientas, tiempo de pared y falsos cortes. El control de bucles debe tener límites configurables y una ruta de continuación/fallback.

## 8. Aplicación al retrofit Qwen4-35B-A3B Looped

El objetivo considerado es el retrofit Qwen4-35B-A3B Looped, con adapter pequeño sobre un modelo base congelado y repetición de un tramo intermedio de capas. La arquitectura y el hardware de destino difieren de los entornos de los papers; por tanto, las cifras publicadas sirven como motivación y no como predicción cuantitativa.

### 8.1 Orden recomendado

**Fase A — caracterización, sin cambiar semántica**

- Registrar logits por loop, top-1, top-k, probabilidad del top-1, margen top-1/top-2 y entropía.
- Registrar hashes o estadísticas de estados ocultos por loop, sin almacenar datos sensibles de prompts.
- Medir latencia por loop, coste de prompt/decode, uso de KV y memoria GPU/host.
- Comparar T=1, T=2 y T=3 con prompts y seeds fijos.
- Separar tareas de conocimiento, razonamiento multi-hop, matemáticas y coding.

**Fase B — especulación conservadora**

- Usar un loop temprano como draft y el loop final como verificador.
- Comenzar con un token especulativo y ampliar el bloque solo cuando la tasa de aceptación lo justifique.
- Verificar contra el comportamiento de referencia; conservar fallback exacto.
- Medir batch 1 y concurrencia creciente: una mejora de latencia individual puede desaparecer cuando la GPU se satura.

**Fase C — KV-sharing**

- Implementar como opción independiente.
- Validar equivalencia/variación de logits y calidad, además de memoria y throughput.
- Probar contextos crecientes y presión real de memoria; incluir el coste de la ventana local.

**Fase D — agente y verificación**

- Añadir LoopCD/Cortheon sin mezclarlo con el benchmark raw del motor.
- Evaluar coding/math con verificadores deterministas cuando sea posible.
- Registrar falsos positivos de corte y coste total de herramientas.

**Fase E — cambios de arquitectura**

- Estudiar Final-Loop Mixtures solo después de disponer de métricas fiables del retrofit.
- Exigir una receta de entrenamiento/adaptación, checkpoint reproducible y comparación pareada antes de considerarlo implementable.

### 8.2 Criterios de aceptación

Una optimización no se acepta por una cifra aislada de tokens/s. Debe superar el baseline en el objetivo declarado y no degradar silenciosamente las otras dimensiones.

| Dimensión | Métrica mínima | Condición de aceptación |
|---|---|---|
| Corrección | Exactitud/tasa de tareas resueltas y comparación de logits cuando aplique | Sin regresión no explicada; cualquier delta queda cuantificado |
| Latencia | p50/p95 por token y tiempo total por petición | Mejora repetible en el régimen objetivo |
| Throughput | tokens/s a batch 1 y bajo concurrencia | Medir punto de saturación, no extrapolar batch 1 |
| Memoria | pico VRAM/RAM y bytes de KV | Cumplir presupuesto con margen |
| Estabilidad | fallos, OOM, fallback, determinismo | Sin fallos nuevos; fallback probado |
| Reproducibilidad | commit, config, modelo, prompts, seeds, hardware y logs | Experimento repetible desde instrucciones documentadas |

No se fija de antemano un umbral universal de speedup: debe establecerse después de medir el baseline del equipo y el coste operativo aceptable.

## 9. Decisiones de implementación para LEONES

| Decisión | Estado | Justificación |
|---|---|---|
| Instrumentación por loop antes de optimizar | **Adoptar primero** | La evidencia indica que estabilidad de top-1, refinamiento y dinámica de estado no son equivalentes |
| Self-speculation temprana con verificación | **Prototipo prioritario** | Hay evidencia directa de reducción de latencia, pero no de ahorro de FLOPs |
| 2DSD completo | **Investigar después del prototipo** | Aporta scheduling bidimensional y garantías más fuertes; mayor complejidad de integración |
| Cross-loop KV-sharing | **Prototipo independiente** | Ganancia potencial de memoria/throughput; calidad y compatibilidad deben medirse |
| Early exit por convergencia del estado | **No adoptar como regla única** | Puede detener respuestas incorrectas |
| Aumentar loops como sustituto de CoT | **No asumir** | En cómputo igualado, CoT suele ser mejor en la evaluación publicada |
| Final-Loop Mixture | **Investigación de entrenamiento** | Requiere parámetros aprendidos; no es un parche de inferencia |
| LoopCD/Cortheon | **Línea separada de agente** | Optimiza comportamiento/verificación, no el decoder raw |

### 9.1 Matriz de experimentos mínima

1. **Baseline:** T fijo, sin especulación ni KV-sharing.
2. **Predicción temprana:** registrar cada loop sin modificar ejecución.
3. **Self-speculation:** activar draft/verificación, primero con bloque pequeño.
4. **KV-sharing:** activar solo sharing, manteniendo scheduler baseline.
5. **Combinación:** especulación + sharing únicamente después de validar ambos por separado.
6. **Agente:** LoopCD/Cortheon sobre el mismo conjunto de tareas, contabilizando herramientas y tiempo total.
7. **Arquitectura:** Final-Loop Mixture como experimento de entrenamiento separado.

Cada experimento debe publicar configuración, commit, modelo/hash, hardware, dataset/prompt set, número de repeticiones, métricas y logs. No presentar estimaciones como resultados medidos.

## 10. Límites y lectura crítica de la evidencia

- Los resultados de Zhu et al. cubren ocho modelos abiertos, pero no prueban que todos los retrofits looped se comporten igual.
- La comparación entre más loops y más CoT se apoya en una evaluación limitada de Inkling-V y 128 preguntas GSM8K; es una advertencia importante, no una ley universal.
- Los speedups de 2DSD se obtienen en hardware y arquitecturas concretos; no son extrapolables directamente a una GPU móvil o de 4 GiB.
- Self-speculation reduce latencia en ciertas condiciones, pero no el cómputo total y puede perder ventaja bajo saturación.
- KV-sharing ofrece mejoras de throughput bajo presupuestos de memoria, con variaciones pequeñas pero no nulas de precisión en la evaluación publicada.
- Final-Loop Mixtures necesita entrenamiento/adaptación; su compatibilidad con el retrofit Qwen4 no está demostrada.
- LoopCD/Cortheon debe validarse con un benchmark propio y no utilizarse para justificar una mejora de tokens/s del motor.

## 11. Referencias

| Recurso | Aporte utilizado | URL |
|---|---|---|
| **Do Loops Count as Reasoning Steps? On the Nature of Recurrence in Pretrained Looped Language Models** — Siqi Zhu, Zhanyang Jin, Suozhi Huang, Jiaxuan You (2026) | Refinamiento vs. sustitución, CoT vs. loops, parada, self-speculation y KV-sharing | https://www.alphaxiv.org/abs/2612.looped-language-models-reasoning |
| 2DSD: Two-Dimensional Speculative Decoding for Looped Language Models | Especulación en tokens y profundidad; verificación y KV-sharing | https://github.com/SqueezeAILab/2DSD |
| Paper 2DSD (PDF) | Diseño y resultados experimentales | https://github.com/SqueezeAILab/2DSD/blob/main/paper/2DSD.pdf |
| Hilo de Minseo Kim (2DSD) | Contexto técnico del trabajo | https://x.com/minseokim0525/status/2123533353823662556 |
| Loop Deeper or Branch Wider? Final-Loop Mixtures for Looped Language Models | Ramificación paralela del último loop | https://arxiv.org/html/2612.04683v1 |
| Final-Loop Mixtures (PDF) | Paper completo | https://arxiv.org/pdf/2612.04683v1 |
| LoopCD-Cortheon | Control de loops y verificación en agentes | https://github.com/Maxrio9/loopcd-cortheon |
| Qwen4-35B-A3B Looped (v2.2) | Retrofit objetivo de referencia | https://huggingface.co/sliderforthewin/Looped-Qwen4-35B-A3B |
| Colección HF 2DSD | Modelos y artefactos asociados | https://huggingface.co/collections/minseo25/2dsd |

## 12. Conclusión

La recurrencia es una forma valiosa de gastar cómputo en profundidad latente, pero no debe confundirse con una secuencia explícita de pasos de razonamiento. La evidencia favorece una implementación disciplinada: medir cada loop, aprovechar predicciones tempranas con verificación, compartir KV cuando el límite de memoria lo justifique y mantener CoT/verificación como recursos complementarios.

Para LEONES, el siguiente paso técnicamente defendible es construir primero un harness reproducible de caracterización por loop y, sobre él, probar self-speculation y KV-sharing como cambios independientes. Solo después debe abordarse 2DSD completo o una modificación de arquitectura como Final-Loop Mixtures. Ningún speedup publicado se considera resultado del proyecto hasta reproducirlo en el modelo, hardware y workload objetivo.

---

*Informe generado para LEONES — Local Ecosystem of Open Neural Expert Systems.*  
*La versión 1 permanece preservada en [looped-optimizacion-es.md](looped-optimizacion-es.md); este archivo constituye la versión 2 revisada.*
