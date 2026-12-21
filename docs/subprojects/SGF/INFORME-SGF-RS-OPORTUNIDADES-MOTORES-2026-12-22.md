# SGF-RS: capacidades, oportunidades y fases pendientes

**Fecha:** 2026-12-22  
**Clasificación:** RESEARCH / ARCHITECTURE REVIEW. Las mejoras descritas son hipótesis, no resultados medidos.  
**Implementación:** https://github.com/robertosantosx2/sgf-rs  
**Paper:** Curtis Siemens, *Fixed Memory, Long Context: Semantic Gravity Fields for Unmodified Language Models*, arXiv:2612.17084 (2026-12-10).

## 1. Resumen ejecutivo

SGF-RS es un prototipo experimental en Rust que explora memoria semántica acotada para modelos de lenguaje. Su idea central es conservar una representación compacta del contexto relevante mediante campos semánticos o pozos de atracción (semantic wells), construidos a partir de representaciones y centroides ponderados. El objetivo es evitar que todo el historial deba permanecer en el contexto activo y permitir recuperar información histórica cuando una consulta la necesita.

SGF-RS no ha demostrado que pueda sustituir la memoria KV nativa de un motor de inferencia. Una representación semántica compacta puede preservar significado útil, pero no garantiza reconstruir exactamente los tensores KV originales ni reproducir la atención del modelo.

La oportunidad principal es añadir una capa de memoria semántica por encima de los mecanismos KV existentes: SGF decide qué información histórica merece recuperarse; el motor conserva la autoridad sobre KV exacta, páginas, buffers, transferencias, sincronización y reclamación.

## 2. Qué consigue SGF-RS hoy

- Proporciona una línea de investigación implementada en Rust, con separación entre campo semántico, almacenamiento y recuperación.
- Explora una representación de contexto mediante pozos semánticos y centroides ponderados.
- Establece una base experimental para estudiar memoria histórica acotada y recuperación selectiva.
- Permite comparar memoria semántica aproximada con técnicas que conservan bloques KV exactos.
- Cuenta con documentación de atribución, límites y fronteras arquitectónicas.

### Validación técnica conocida

La revisión del repositorio en el commit [a3dab5668bbffb67adb6a96a8621464f13bdc4f9](https://github.com/robertosantosx2/sgf-rs/commit/a3dab5668bbffb67adb6a96a8621464f13bdc4f9) superó:

- cargo fmt --all -- --check
- cargo clippy --workspace --all-targets -- -D warnings
- cargo test --workspace --locked: 252 tests, 0 failures.
- cargo doc --workspace --no-deps
- cargo build --workspace --release --locked
- Gate final de árbol de trabajo limpio.

Esto acredita la consistencia técnica de esa revisión y de esos comandos. No acredita inferencia GPU, calidad de recuperación, reducción de memoria en VRAM, latencia ni rendimiento. Tampoco constituye una reproducción de los resultados del paper.

## 3. Separación de capas de memoria

| Capa | Contenido | Función |
|---|---|---|
| Memoria activa | KV exacta del contexto en ejecución | Atención y generación inmediata |
| Memoria KV fría | Bloques KV exactos fuera de VRAM | Recuperación de estados computacionales, si son compatibles |
| Memoria semántica SGF | Representaciones, relaciones, relevancia y referencias a fuentes | Encontrar conocimiento útil sin mantener todo el historial activo |

Los centroides SGF no son páginas KV exactas. Los registros de Orbital Memory tampoco son snapshots KV. KVarN modifica la representación KV; QSA reduce tráfico de lectura de atención; CoRE/APP gestiona residencia y desalojo de bloques exactos. TensorFold, Strata y llm.asm deben seguir siendo propietarios de su asignación, sincronización, transferencia y reclamación de memoria física.

## 4. Oportunidades por motor

### 4.1 llm.asm

**Oportunidad:** introducir un controlador externo de memoria semántica, desacoplado del núcleo nativo.

Posibles usos:
1. Selección semántica de fragmentos históricos antes del prefill.
2. Planificación de recuperación de conversaciones y sesiones aparcadas.
3. Priorización de información para mantenerla o reconstruirla en el contexto activo.
4. Coordinación con el planificador de páginas y la memoria multinivel.
5. Evitar incorporar historiales completos cuando solo una fracción es pertinente.

**Mejora esperable, pendiente de medir:** menos tokens irrelevantes en prefill, menor recomputación en sesiones recurrentes y mejor aprovechamiento de memoria limitada.

**Restricción:** no introducir Rust, CUDA Runtime ni dependencias ajenas en el núcleo NASM/SASS. SGF debe operar como servicio auxiliar o componente externo mediante un contrato pequeño, versionado y de coste acotado.

### 4.2 Strata

**Oportunidad:** añadir memoria semántica de largo plazo complementaria a su gestión KV, streaming, residencia y persistencia de checkpoints.

Posibles usos:
1. Recuperar fragmentos relevantes de conversaciones aparcadas.
2. Proteger hechos, decisiones y dependencias importantes antes de compactar contexto.
3. Asociar resultados semánticos con referencias a bloques KV exactos cuando exista correspondencia verificable.
4. Compartir conocimiento semántico entre sesiones con aislamiento explícito.
5. Prefetch de información probable antes de que se convierta en cuello de botella.

**Mejora esperable, pendiente de medir:** continuidad entre sesiones, menor prefill repetido y menos pérdida de información durante compactación.

La caché exacta conserva estados computacionales reutilizables; SGF encuentra qué contenidos pueden ser útiles. No deben fusionarse ambas estructuras. El motor debe validar modelo, posiciones, layout, estado recurrente, máscara y demás condiciones antes de reutilizar KV.

### 4.3 TensorFold

**Oportunidad:** extender la recuperación desde prefijos idénticos hacia información histórica semánticamente relacionada, sin confundir similitud semántica con compatibilidad KV.

Posibles usos:
1. Memoria semántica persistente entre sesiones.
2. Selección de prefijos y segmentos candidatos que TensorFold pueda validar por sus propios mecanismos.
3. Construcción de contexto reducido antes del prefill.
4. Priorización de sesiones, documentos y conocimientos para almacenamiento persistente.
5. Presupuestos coordinados para contexto activo, caché exacta y memoria semántica.

**Mejora esperable, pendiente de medir:** mayor continuidad entre sesiones y menos trabajo repetido de prefill. El adaptador debe ser opcional y no introducir SGF como dependencia del motor.

### 4.4 Otros motores

El patrón es portable a motores como llama.cpp, vLLM y SGLang:
1. SGF mantiene un índice semántico persistente.
2. El motor consulta antes de construir el contexto.
3. SGF devuelve referencias, puntuaciones, procedencia y presupuesto.
4. El motor recupera el contenido original y construye su contexto normal.
5. El motor decide qué KV conserva, cuantiza, pagina o descarta.

La portabilidad exige una interfaz común y adaptadores específicos; no exige compartir implementaciones internas de KV.

## 5. Mejoras potenciales y condiciones

| Área | Mejora potencial | Condición |
|---|---|---|
| Prefill | Menos tokens históricos irrelevantes | Recuperación precisa y contexto más corto |
| Memoria GPU | Menos KV activa indirectamente | Menos contexto incorporado |
| RAM/almacenamiento | Persistencia mejor priorizada | Índice acotado, consolidación y retención |
| Sesiones largas | Mayor continuidad | Recuperación fiable y trazable |
| Agentes concurrentes | Menos duplicación de conocimiento | Índice compartido con aislamiento |
| Compactación | Menor pérdida de hechos importantes | Detección de hechos, decisiones y dependencias |
| Latencia | Menos trabajo total | Coste SGF inferior al trabajo evitado |
| Calidad | Mejor acceso a información pertinente | Recall preciso y evaluación contra contexto completo |

SGF no reduce automáticamente la KV de una conversación activa. La reducción indirecta requiere evitar contexto irrelevante, recuperar selectivamente, consolidar información y reutilizar KV exacta solo cuando el motor certifique compatibilidad.

## 6. Combinación con el portfolio KV

| Componente | Responsabilidad |
|---|---|
| SGF | Relevancia semántica y recuperación de conocimiento |
| CoRE/APP | Residencia y desalojo de bloques KV exactos |
| KVarN | Representación comprimida de KV |
| QSA | Reducción del tráfico de lectura de atención |
| TensorFold | Páginas, presupuestos y almacenamiento del motor |
| Strata | Planificación, residencia, streaming y sesiones |
| llm.asm | Asignación, paginación y control nativo de recursos |

Las combinaciones son hipótesis que requieren pruebas de compatibilidad. SGF puede seleccionar una conversación; CoRE/APP gestionar sus bloques residentes; KVarN cambiar su representación; QSA reducir lecturas. No se debe asumir que sus formatos, posiciones, índices o políticas son intercambiables.

## 7. Arquitectura objetivo

    Applications / agents / conversations
                     |
                     v
            SGF semantic memory layer
            - semantic index and wells
            - source records and provenance
            - retrieval and consolidation
            - explicit retention / forgetting
                     |
           versioned adapter contract
              /          |          \
             v           v           v
          llm.asm      Strata     TensorFold
             \           |           /
              v          v          v
       Engine-owned physical memory
       exact KV / compressed KV / pages /
       RAM / VRAM / storage / synchronization

La API conceptual podría incluir store, retrieve, consolidate, forget, explain y estimate. Toda respuesta debe incluir procedencia y estado de fidelidad: fuente exacta, KV exacta, reconstrucción aproximada o resumen semántico.

## 8. Fases pendientes

| Fase | Trabajo | Resultado exigible |
|---|---|---|
| 0. Fundamentos | Contratos, documentación y límites | Base documental consolidada |
| 1. Validación semántica | Precisión, recall, pérdida, estabilidad | Evidencia de recuperación útil |
| 2. Benchmark y simulador | Comparación de memoria y políticas conjuntas | Coste/beneficio cuantificados |
| 3. API común | Contrato independiente del motor | Interfaz versionada |
| 4. Simulador ampliado | Presupuestos, sesiones, recuperación y desalojo | Políticas comparables |
| 5. Primer adaptador | Integración con motor real | Inferencia funcional |
| 6. Adaptadores adicionales | TensorFold y llm.asm | Portabilidad demostrada |
| 7. Optimización conjunta | SGF + técnicas KV | Mejoras medibles |
| 8. Evaluación de producción | Concurrencia, fallos y larga duración | Evidencia reproducible de estabilidad |

### Fase 1 — Validación semántica

Construir un corpus de conversaciones largas con hechos únicos, repeticiones, contradicciones, decisiones que cambian, dependencias entre hechos distantes y consultas sin respuesta. Comparar:
1. Contexto completo.
2. RAG convencional.
3. SGF-RS.
4. SGF-RS con recuperación de segmentos originales.

Medir recall@k, precision@k, MRR, exact match, F1, procedencia, falsos positivos/negativos, tokens reintroducidos, coste de ingestión y latencia de recuperación. Evaluar también calidad de respuesta, pero sin confundirla con recuperación.

### Fase 2 — Simulador conjunto

Modelar presupuestos RAM/VRAM, coste de transferencia, tasas de recuperación, reutilización de KV, sesiones concurrentes, política de residencia y errores de selección. Comparar baselines: KV completo, ventana deslizante, RAG, SGF, y combinaciones SGF + CoRE/APP, KVarN y QSA. Las salidas del simulador deben etiquetarse como simuladas, nunca como medidas de hardware.

## 9. Orden de integración recomendado

1. Demostrar recuperación semántica y fidelidad en SGF-RS.
2. Construir el benchmark y simulador antes de tocar kernels o formatos de motor.
3. Definir un contrato común, read-only respecto a KV.
4. Probar primero un adaptador en Strata.
5. Llevar el contrato a TensorFold.
6. Integrar llm.asm mediante servicio auxiliar, sin contaminar su núcleo nativo.

## 10. Criterio de éxito

SGF-RS solo debe promocionarse como tecnología útil para inferencia si demuestra, con un protocolo reproducible, que mejora el coste total o la calidad de recuperación frente a baselines relevantes. La reducción de memoria GPU debe medirse en el motor real y no inferirse a partir del tamaño del índice semántico.

**Conclusión:** SGF-RS puede evolucionar hacia una capa común que decida qué conocimiento histórico merece volver al contexto activo. No es otra compresión KV ni un sustituto de los allocators de los motores: es una política de memoria semántica que debe coexistir con la gestión física nativa.

## Referencias

- Paper: https://arxiv.org/abs/2612.17084
- SGF-RS: https://github.com/robertosantosx2/sgf-rs
- llm.asm: https://github.com/robertosantosx2/llm.asm
- Strata upstream: https://github.com/Niko1221/Strata
- TensorFold: https://github.com/ashhart/TensorFold
- TensorFold observer discussion: https://github.com/ashhart/TensorFold/issues/11092
- Strata observer discussion: https://github.com/Niko1221/Strata/issues/10592

---
**Límite de evidencia:** la validación técnica de SGF-RS en el commit citado no demuestra calidad semántica, integración con modelos, ahorro de memoria GPU, latencia, throughput ni superioridad en benchmarks.
