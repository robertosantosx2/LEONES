# SGF — Semantic Gravity Fields: investigación y prototipo independiente

**Estado:** RESEARCH + PHASE 1 PROTOTYPE; el código Rust se ha independizado en [robertosantosx2/sgf-rs](https://github.com/robertosantosx2/sgf-rs) bajo GNU AGPL v3.0. GitHub CI está verde; MSI, hardware, modelo y TensorFold siguen sin validarse.  
**Rama de investigación LEONES:** `research/semantic-gravity-fields-2026-12-14` · **Código:** [repositorio independiente SGF-RS](https://github.com/robertosantosx2/sgf-rs)  
**Paper de referencia:** [Fixed Memory, Long Context: Semantic Gravity Fields for Unmodified Language Models](https://arxiv.org/abs/2612.17084) (arXiv:2612.17084, 10-12-2026).  
**Objetivo:** evaluar y, si los resultados lo justifican, implementar un subsistema de memoria de contexto de tamaño residente acotado para LLMs locales, conservando recuperación verificable de información histórica.

> **Regla de evidencia:** los resultados publicados por el autor del paper son claims externos, no resultados reproducidos por LEONES. La cifra de 19 MB describe el estado residente SGF comunicado en el paper, no el consumo total del proceso, los pesos, buffers temporales, almacenamiento orbital ni el coste de E/S.

## 1. Pregunta de investigación

¿Puede LEONES conseguir una memoria residente prácticamente acotada, cuyo coste no crezca linealmente con el historial, manteniendo una recuperación suficientemente fiel y verificable de detalles históricos, sin reentrenar los pesos del modelo?

La hipótesis se considerará útil solo si supera simultáneamente cuatro dimensiones:

1. **Memoria:** crecimiento residente medido y separado por RAM, VRAM, scratch y almacenamiento persistente.
2. **Recuperación:** precisión de recuperación literal y semántica, con trazabilidad al fragmento fuente.
3. **Rendimiento:** latencia de ingestión, consolidación, recall y generación; I/O y coste de reconstrucción incluidos.
4. **Calidad:** tareas long-context y conversaciones extensas frente a baselines comparables.

No se presupone que una representación comprimida permita reconstruir exactamente todos los K/V originales. La recuperación exacta debe medirse por separado de la recuperación semántica.

## 2. Alcance y no-objetivos

### Incluido

- Investigación documental y análisis de los algoritmos descritos en el paper.
- Diseño de una implementación independiente, con componentes sustituibles.
- Prototipo de referencia en LEONES, inicialmente desacoplado de un motor concreto.
- Adaptador experimental para un único modelo/arquitectura tras cerrar el prototipo.
- Comparación reproducible con KV completo, ventana deslizante y recuperación externa tipo RAG.
- Evaluación posterior de integración nativa en TensorFold, solo cuando exista evidencia suficiente.

### Fuera de alcance en esta fase

- Cambiar pesos, entrenar o ajustar el modelo.
- Afirmar compatibilidad universal con arquitecturas, RoPE, GQA, MoE o atención híbrida.
- Reemplazar KV en TensorFold antes de definir y probar el contrato del backend.
- Usar resultados sintéticos como sustituto de validación real.
- Reproducir literalmente código no disponible o asumir que el paper concede derechos de implementación/comercialización.

## 3. Lectura técnica del método de referencia

El paper describe tres planos funcionales:

- **Resident Semantic Gravity Field:** representación residente compacta y de tamaño objetivo acotado, construida a partir de agrupaciones/centroides ponderados de información de atención.
- **Orbital Memory:** persistencia externa para conservar material histórico que no cabe en el estado residente.
- **Orbital Recall:** recuperación selectiva y reintroducción de información histórica cuando una consulta lo requiere.

La descripción implica cambios en la gestión de atención/KV del runtime. «Sin reentrenar» significa que no se modifican los pesos; no significa que pueda añadirse como middleware transparente sin intervención del motor. La compatibilidad depende de cómo se extraen, agrupan, posicionan, almacenan y rehidratan K/V, incluyendo el orden respecto a RoPE y los detalles de cada arquitectura.

### Precauciones de interpretación

- Estado SGF residente ≠ memoria total del proceso.
- Historial de millones de tokens ≠ millones de tokens simultáneamente presentes en el KV convencional.
- Persistencia orbital implica almacenamiento, indexación, I/O, política de retención y recuperación.
- Rehidratar un resumen/centroide no garantiza recuperar el K/V original ni la posición exacta.
- Los resultados RULER y de conversación descritos por el autor deben reproducirse con configuración, modelo, prompts, semillas y harness fijados.

El PDF del paper incluye la indicación **“patent pending”**. Antes de publicar una implementación derivada o distribuirla comercialmente, se requiere revisión de propiedad intelectual, jurisdicción, licencia y alcance de las reivindicaciones. Esta investigación inicial se limita a análisis independiente y experimentación; no presupone libertad de explotación comercial.

## 4. Arquitectura de referencia propuesta para LEONES

La primera implementación debe separar el algoritmo de memoria del backend de inferencia:

```text
Conversation / Token Stream
          |
          v
   SGF Ingest API
          |
          +------> Recent Window (exact, bounded)
          |
          +------> Semantic Aggregator
          |              |
          |              v
          |       Resident Field
          |
          +------> Orbital Store (append-only records + index)
                         |
                         v
                  Recall Planner
                         |
             query + provenance + budget
                         |
                         v
                Recall / Rehydration
                         |
                         v
                Runtime Adapter API
                         |
                         v
                 Model / Attention
```

### Componentes y contratos

| Componente | Responsabilidad | Invariante inicial |
|---|---|---|
| Ingest API | Recibir tokens, posiciones, metadatos y límites de sesión | No perder orden ni identidad de origen |
| Recent Window | Mantener contexto reciente literal | Ventana exacta y acotada |
| Semantic Aggregator | Crear unidades comprimidas y ponderadas | Cada unidad conserva referencias a sus fuentes |
| Resident Field | Mantener estado compacto en RAM/VRAM | Presupuesto explícito y observable |
| Orbital Store | Guardar registros históricos y payloads | Durabilidad, checksums y esquema versionado |
| Recall Planner | Seleccionar unidades relevantes | Presupuesto de recall y razones auditables |
| Rehydration | Reconstruir contexto utilizable | Diferenciar original, aproximado y resumido |
| Runtime Adapter | Conectar memoria con el motor | Contrato versionado; backend KV clásico disponible |

La persistencia inicial debe ser append-only y versionada, con registros verificables. No se debe borrar ni compactar el único original hasta demostrar que la copia consolidada es recuperable y que existe una política de retención aprobada.

### Estados de fidelidad

Cada elemento recuperado llevará uno de estos estados:

- `EXACT_SOURCE`: texto/tokens originales recuperados desde almacenamiento.
- `EXACT_KV`: K/V original conservado y reintroducido, si el adaptador puede garantizarlo.
- `APPROX_RECONSTRUCTED`: reconstrucción aproximada desde representación comprimida.
- `SEMANTIC_SUMMARY`: resumen o representación semántica, no equivalente al original.

Nunca presentar los dos últimos como recuperación exacta.

## 5. Secuencia de trabajo y gates

### G0 — Investigación y especificación (fase actual)

- [x] Confirmar que LEONES no tiene todavía una línea SGF documentada.
- [x] Crear rama aislada desde `main`.
- [x] Establecer objetivo, alcance, riesgos, arquitectura y criterios de aceptación.
- [ ] Completar extracción del algoritmo desde el PDF: estructuras, fórmulas, pseudocódigo y supuestos.
- [ ] Inspeccionar implementaciones/candidatos externos sin asumir equivalencia con SGF.
- [ ] Registrar mapa de propiedad intelectual/licencias y límites de redistribución.

**Salida:** especificación revisada y protocolo de experimento. No se inicia integración en TensorFold en G0.

### G1 — Prototipo de memoria independiente

- Implementar Recent Window, Orbital Store, índice, procedencia y API de recall.
- Añadir pruebas de persistencia, recuperación exacta de fuente, corrupción, reinicio y límites de presupuesto.
- Implementar al menos un agregador semántico experimental, separado del almacenamiento exacto.
- Añadir métricas de bytes residentes, bytes persistidos, I/O, latencias y tamaño del índice.

**Gate:** tests automatizados reproducibles; ninguna pérdida silenciosa de registros; presupuesto y procedencia verificables.

### G2 — Adaptador de modelo

- Elegir una arquitectura de referencia según disponibilidad de código, pesos, pruebas y documentación.
- Estudiar atención, RoPE, GQA/MQA, posiciones, máscaras y layout K/V del modelo elegido.
- Mantener backend KV completo como baseline y fallback.
- Verificar paridad funcional en contextos cortos antes de probar contextos largos.

**Gate:** pruebas diferenciales y de recuperación con salida reproducible; sin regresiones no explicadas en el baseline.

### G3 — Evaluación comparativa

Comparar, con mismos pesos, hardware, prompts y protocolo:

1. KV completo.
2. Ventana deslizante.
3. RAG/recuperación externa sin modificación del KV.
4. SGF experimental.

Métricas mínimas:

- RAM/VRAM máxima y curva frente a tokens históricos.
- Tamaño residente SGF y almacenamiento orbital por separado.
- Prefill, decode, TTFT, p50/p95 de recall y latencia total.
- Exact Match para consultas literales, F1/recall para recuperación de hechos y evaluación de respuestas con referencias.
- Longitud de contexto efectiva y tasa de omisión/alucinación.
- Coste de ingestión, consolidación, reinicio y recuperación en frío.
- Resultados por longitud y tipo de consulta, no solo una media global.

**Gate:** protocolo, datos, configuración, artefactos y scripts versionados; resultados etiquetados como MEASURED solo cuando procedan de una ejecución identificable.

### G4 — Decisión de integración TensorFold

Solo tras G3:

- Revisar el estado upstream de TensorFold y su API real de atención/KV.
- Definir backend opcional `sgf`, sin cambiar el default.
- Diseñar flags, persistencia, límites, telemetría y fallback.
- Abrir PR pequeño con tests y benchmark A/B; no portar código experimental sin revisar licencia/IP.

**Gate:** revisión de arquitectura, CI, benchmark comparativo y validación física específica. La integración no se considera aceptada por compilar.

## 6. Protocolo de benchmark y baselines

El protocolo debe usar conjuntos públicos con licencias verificadas y versiones fijadas. RULER es una referencia del paper, pero no la única medida: se complementará con tareas de recuperación literal, multi-hop y consultas sobre conversaciones sintéticas con respuestas/orígenes conocidos.

Cada ejecución registrará:

- commit del runtime y del harness;
- hash del modelo, tokenizer y dataset;
- arquitectura, contexto, batch, precisión y configuración de atención;
- hardware, driver y backend;
- tokens ingeridos, ventana reciente, tamaño de resident field y orbital store;
- RSS/VmHWM, memoria GPU, scratch y pico de I/O;
- latencias y resultado de cada consulta;
- errores, timeouts, consultas sin respuesta y recuperación incorrecta.

No se compararán cifras de distintos modelos o configuraciones como si fueran un A/B controlado.

## 7. Riesgos y decisiones abiertas

| Riesgo | Consecuencia | Mitigación |
|---|---|---|
| Pérdida de detalle al comprimir | Respuestas históricas incorrectas | Fuente original persistida, estados de fidelidad y exact-match |
| Recall selectivo insuficiente | El dato correcto no llega al modelo | Medir recall@k y falsos negativos; fallback configurable |
| Coste de disco/I/O | Latencia alta o saturación | Índices compactos, batching, cache de lectura y medición |
| Incompatibilidad de atención | Corrupción semántica o crashes | Adaptadores por arquitectura y pruebas diferenciales |
| RoPE/posiciones mal reconstruidas | Atención a posiciones incorrectas | Contrato explícito de posición y pruebas por arquitectura |
| Patent pending | Riesgo de redistribución/explotación | Revisión legal/IP antes de publicación de código derivado |
| Métricas no comparables | Conclusiones falsas | Harness, modelos y protocolos fijados |

Decisiones que no se cierran sin evidencia: tamaño del resident field, política de consolidación, frecuencia de recall, formato de persistencia definitivo, algoritmo de clustering/ponderación y modelo inicial.

## 8. Fuentes y candidatos externos

- Paper: https://arxiv.org/abs/2612.17084
- PDF: https://arxiv.org/pdf/2612.17084
- Hugging Face Daily Papers: https://huggingface.co/papers/2612.17084 (indexación del paper; no equivale a disponer de modelo, dataset o Space).
- Investigación autónoma que anuncia una reimplementación/ablación en curso: https://github.com/MusaedMusaedSadeqMusaedAl-Fareh225739/research-agent. Es un agente de investigación, no una implementación SGF validada.
- Implementación inspirada parcialmente en centroides/compresión KV: https://github.com/shanedertrain/inkling-cmp-engine. Candidato de inspección; no asumir que implementa el método completo.
- Runtime objetivo para una fase posterior: https://github.com/ashhart/TensorFold y https://tensorfold.dev/.

La existencia de estos enlaces no implica revisión, compatibilidad, licencia aprobada ni reproducción.

## 9. Checkpoint HDAE

- **Autoridad:** dirección humana del proyecto LEONES; esta ficha no altera prioridades globales.
- **Fase activa:** G0 — investigación y especificación, con un prototipo clean-room Phase 1 ya publicado en el repositorio independiente SGF-RS.
- **Rama:** `research/semantic-gravity-fields-2026-12-14`.
- **Base:** `main` en el momento de crear la rama.
- **Cambios permitidos:** documentación de investigación, especificación, scripts y prototipo independiente dentro de esta línea.
- **No autorizado por esta gate:** cambios en TensorFold upstream, releases, distribución comercial o claims de compatibilidad general.
- **Condición de parada:** antes de integrar un algoritmo sujeto a patente/licencia incierta; antes de cambiar el runtime objetivo; o si el diseño exige descartar datos originales.
- **Siguiente paso:** validar SGF-RS en MSI con el script de bajo impacto; después ejecutar barridos de error sintético y diseñar un adaptador de modelo solo si los resultados lo justifican.

**Estado honesto:** investigación documentada y prototipo matemático independiente Phase 1 publicado en [robertosantosx2/sgf-rs](https://github.com/robertosantosx2/sgf-rs); CI GitHub PASS; algoritmo original no reproducido; MSI/hardware/model benchmarks no ejecutados; TensorFold no modificado.


## 10. Profundización algorítmica y clean-room

La revisión detallada está en [ALGORITHM-REVIEW.md](ALGORITHM-REVIEW.md). Amplía:

- aproximación de centroides ponderados y significado matemático de ln(mass);
- diferencia entre equivalencia exacta en grupos de claves idénticas y aproximación con dispersión;
- agregación pre-RoPE, frame posicional acotado y riesgos de alterar distancias relativas;
- diseño experimental de merge cost, surprisal/write gates y recall scoring sin atribuirlos al paper;
- distinción entre recuperar texto, recalcular KV y restaurar KV causal original;
- persistencia orbital, procedencia, integridad, privacidad y retención;
- auditoría pendiente de data2json/sgf, incluida la cautela sobre sus cifras en capas globales de un modelo híbrido;
- microbench matemático, modelo denso de control, modelo híbrido y carga agentiva;
- criterios concretos para promover el backend a TensorFold.

**Candidato prioritario comunicado:** https://github.com/data2json/sgf. El repositorio no ha podido inspeccionarse mediante la conexión GitHub en esta sesión; SPEC.md, código, licencia, commits y cifras permanecen USER-REPORTED / UNVERIFIED. No se reutilizará código ni se citarán sus benchmarks como evidencia hasta verificar el commit y sus artefactos.

**Corrección de rigor:** la hipótesis de mass bias ln(M_i) tiene una justificación exacta solo si las claves representadas por un well son idénticas (y el representante de valores preserva la combinación correspondiente). Con claves distintas, el centroide aproxima la suma de atención; la dispersión y la consulta determinan el error. El documento algorítmico propone medirlo, no afirma que sea la fórmula completa del paper.


## 11. Repositorio independiente SGF-RS

El workspace Rust y la documentación de implementación se mantienen en [github.com/robertosantosx2/sgf-rs](https://github.com/robertosantosx2/sgf-rs), licenciado bajo GNU AGPL v3.0. Este subproyecto de LEONES conserva el análisis, los criterios de evidencia y el seguimiento de integración; el código no se mantiene duplicado aquí. La migración no implica que la implementación haya superado validación MSI, hardware, modelo o integración TensorFold.


## 12. SGF-RS engine opportunities and execution plan

The consolidated report explains current SGF-RS capabilities, the potential roles in llm.asm, Strata, TensorFold and other inference engines, and the boundary between semantic memory and exact engine-owned KV:

- [Informe técnico en español — SGF-RS, oportunidades y fases pendientes](INFORME-SGF-RS-OPORTUNIDADES-MOTORES-2026-12-22.md).
- [English report — SGF-RS capabilities, engine opportunities and remaining work](INFORME-SGF-RS-ENGINE-OPPORTUNITIES-2026-12-22-EN.md).
- [Immediate execution plan — Phases 1 and 2](PLAN-FASES-1-2-EJECUCION-INMEDIATA-2026-12-22.md).

The plan prioritizes semantic retrieval validation and a deterministic joint-memory simulator before runtime adapters. These documents are research plans and architecture analysis, not evidence that the proposed experiments or integrations have been executed.


## Phase 1 execution checkpoint

The Phase 1 corpus, native adapters, and evaluation harness are now integrated in SGF-RS. The cross-project evidence boundary and remaining semantic evaluation gates are recorded in [Phase 1 Semantic Validation Status](PHASE1-SEMANTIC-VALIDATION-STATUS-2026-12-22.md). The infrastructure smoke tests pass, but pinned-model semantic evaluation and adversarial held-out testing remain pending.


The full held-out Phase 1 campaign can now be started from [SGF-RS GitHub Actions](https://github.com/robertosantosx2/sgf-rs/actions/workflows/phase1-semantic-evaluation.yml). It uses the pinned multilingual-e5-small encoder and uploads the corpus, embeddings, manifests, per-query results, and field-capacity sweep as an artifact. It is prepared but not yet dispatched.
