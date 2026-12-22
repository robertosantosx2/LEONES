# MemKernel — investigación de gestión de memoria semántica y su relación con KV

**Fecha:** 2026-12-22  
**Estado LEONES:** RESEARCH_ONLY / REVIEWED — análisis documental; no implementado ni validado.  
**Repositorio:** https://github.com/flufy3d/MemKernel  
**Versión observada:** v1.0.0; changelog fechado 2026-12-20.  
**Referencia:** main consultada el 2026-12-22. Los benchmarks corresponden al commit congelado 0423429 descrito por el autor, no a una reproducción LEONES.

> **Conclusión ejecutiva:** MemKernel no sustituye KVarN/K4V2, QSA, MTP KV, Q4Lite, paginación, snapshots ni políticas de residencia. Es memoria semántica persistente de agentes que selecciona hechos y contexto para el siguiente prompt. Complementa el KV de inferencia, pero no conserva ni reconstruye matrices K/V exactas. Puede servir como referencia, baseline o componente opcional de una capa superior. Para LEONES debe evaluarse junto a SGF-RS, no adoptarse como solución canónica ni duplicar la investigación semántica ya iniciada.

## 1. Resumen de decisiones

| Pregunta | Dictamen |
|---|---|
| ¿Sustituye las estrategias KV actuales? | **No.** Gestiona recuerdos semánticos, no páginas K/V de atención. |
| ¿Complementa KVarN/K4V2? | **Sí, en el plano de contexto.** Puede reducir tokens que llegan al prefill; el ahorro KV sería indirecto. |
| ¿Complementa QSA/paged KV? | **Sí, por desacoplamiento.** No debe controlar page tables, leases, refill ni liberación. |
| ¿Se puede fusionar? | **Arquitectura e interfaces, sí.** No fusionar formatos binarios, pools ni contratos de vida. |
| ¿Aporta a TensorFold? | Memoria de conversación/sesión opcional; requiere port y adaptación ARM64 para Android. |
| ¿Aporta a Strata? | Proveedor semántico desacoplado detrás de Orchestra/mem-layer; no tocar backends KV. |
| ¿Duplica SGF-RS? | Parcialmente en el objetivo semántico, pero con abstracción y método distintos. Comparación obligatoria antes de elegir. |
| ¿Adoptar código ahora? | **No.** Primero auditoría, baseline reproducible y comparación SGF-RS/RAG. |
| ¿Licencia? | MIT según el LICENSE consultado. Preservar avisos y revisar dependencias y procedencia antes de copiar o enlazar código. |

### Decisión recomendada

1. Mantener intactos los formatos y contratos KV existentes.
2. Tratar MemKernel como candidato de memoria de agente, no como backend KV.
3. Añadirlo como brazo comparativo en la evaluación semántica de LEONES, coordinada con SGF-RS.
4. Si supera gates, diseñar una interfaz neutral de memoria semántica; no acoplar los motores a la API de MemKernel.
5. Validar primero en Linux x86_64/CPU y después en el MSI si hace falta; Android ARM64 queda como port separado y no demostrado.

## 2. Alcance, fuentes y nivel de evidencia

### Fuentes primarias inspeccionadas

- [Repositorio MemKernel](https://github.com/flufy3d/MemKernel)
- [README y benchmarks](https://github.com/flufy3d/MemKernel/blob/main/README.md)
- [Ring-0 mathematical engine v0.5](https://github.com/flufy3d/MemKernel/blob/main/docs/v05_ring0_math.md)
- [C11 API / embedding guide](https://github.com/flufy3d/MemKernel/blob/main/docs/c_api.md)
- [Public C ABI](https://github.com/flufy3d/MemKernel/blob/main/include/memkernel.h)
- [Changelog](https://github.com/flufy3d/MemKernel/blob/main/CHANGELOG.md)
- [MIT License](https://github.com/flufy3d/MemKernel/blob/main/LICENSE)

### Fuentes LEONES de contraste

- [Strata optimization master plan](https://github.com/robertosantosx2/LEONES/blob/main/docs/subprojects/Strata/STRATA-OPTIMIZATION-MASTER-PLAN-2026-12-16.md)
- [Strata mainline reconciliation 2026-12-20](https://github.com/robertosantosx2/LEONES/blob/main/docs/subprojects/Strata/STRATA-MAINLINE-RECONCILIATION-2026-12-20.md)
- [Strata KVarN/K4V2 design](https://github.com/robertosantosx2/LEONES/blob/main/docs/subprojects/Strata/KV-KVARN-K4V2-DESIGN-2026-12-14.md)
- [CoRE/APP — coordinated KV residency and adaptive prefix eviction](https://github.com/robertosantosx2/LEONES/blob/main/research/experiments/coordinated-kv-residency-adaptive-prefix-eviction-20261216/README.md)
- [TensorFold subproject record](https://github.com/robertosantosx2/LEONES/blob/main/docs/subprojects/TensorFold/README.md)
- [SGF project record](https://github.com/robertosantosx2/LEONES/blob/main/docs/subprojects/SGF/README.md)
- [SGF Phase 1 status](https://github.com/robertosantosx2/LEONES/blob/main/docs/subprojects/SGF/PHASE1-SEMANTIC-VALIDATION-STATUS-2026-12-22.md)
- [SGF Phases 1–2 plan](https://github.com/robertosantosx2/LEONES/blob/main/docs/subprojects/SGF/PLAN-FASES-1-2-EJECUCION-INMEDIATA-2026-12-22.md)

Este documento es una auditoría documental de código, API, documentación y planes LEONES. No se ha compilado MemKernel, ejecutado su test suite, reproducido sus benchmarks, integrado con TensorFold/Strata ni medido en MSI o Android. Las métricas son resultados publicados por su autor, no resultados medidos por LEONES.

## 3. Qué es MemKernel

MemKernel se presenta como un kernel de memoria semántica de tamaño físico configurable para agentes LLM. Sustituye el historial ilimitado y su compactación periódica por un almacén semántico acotado, con selección de recuerdos, consolidación y ensamblado de un prompt reducido.

El README describe:
- almacén de cinco zonas con capacidad configurada en bytes;
- motor de lectura/selección Ring-0;
- canalización de escritura y consolidación en segundo plano;
- persistencia .npz;
- ABI C11 para hosts C/C++/Python/Rust;
- integración opcional con llama.cpp para embedding y reranking;
- callbacks de host para tokenizer, detokenizer, embedding y reranking;
- prefetch especulativo y recall;
- procedencia U > T > A para usuario, herramientas/subagentes y asistente.

**No es una KV cache de inferencia.** Sus páginas semánticas almacenan registros/fragmentos y metadatos de memoria. No son páginas K/V por capa, cabeza, posición o token, ni constituyen una representación comprimida reversible de las matrices de atención.

### 3.1 Cinco zonas

La estructura reserva capacidad para índices, registros de items, entidades, aristas y páginas de tokens. La API expone mk_layout_t y funciones para calcular el layout, inspeccionar presión y verificar invariantes.

128 KB es el preset predeterminado destacado, no un límite universal. El README publica presets desde 32 KB hasta 4 MB. Esos bytes describen el almacén semántico configurado; no deben confundirse con RSS total, memoria de modelos auxiliares, CUDA context, buffers temporales, cachés del sistema ni almacenamiento persistente total.

### 3.2 Lectura Ring-0

La documentación v0.5 describe tres etapas:

1. **Coarse retrieval:** selección candidata mediante Log-Det incremental, difusión sobre entidades y BM25.
2. **Reranking y gate:** reranking de candidatos, gate epistemológico de abstención (zero-inject) y selección con Facility Location normalizada y un puente Max de un paso.
3. **Presupuesto:** ensamblado de recuerdos dentro de un presupuesto de tokens.

El objetivo no es reconstruir todo el historial, sino escoger un subconjunto que cubra información semántica, entidades y temporalidad bajo un presupuesto.

### 3.3 Escritura, consolidación y expulsión

El write path ingiere turnos de usuario/asistente/herramientas, extrae o actualiza hechos, marca elementos supersedidos y puede ejecutar consolidación/sleep en segundo plano. La expulsión se formula como dual de la selección Log-Det, con contribución marginal por byte y un shadow price de capacidad.

Es interesante para memoria de agentes porque intenta evitar que un hecho antiguo o duplicado domine la selección solo por frecuencia o recencia. Sin embargo, depende de la extracción, embedding, reranker, resolución de entidades, procedencia y calidad de consolidación.

### 3.4 Procedencia U > T > A

La API representa MK_SRC_U, MK_SRC_T y MK_SRC_A y las operaciones de escritura/supersede aplican reglas de prioridad de fuente. Esto es **aislamiento lógico y de aplicación**, no aislamiento impuesto por hardware de memoria/MMU. La etiqueta “hardware-enforced” del marketing no debe interpretarse como garantía de hardware contra prompt injection.

La política ayuda a impedir que una salida de herramienta o texto del asistente sobrescriba una regla atribuida al usuario, pero no resuelve autenticación de origen, spoofing de etiquetas por el host, instrucciones maliciosas en contenido legítimo, autorización de herramientas, secretos, sandboxing, permisos o corrupción de persistencia. LEONES debe mantener un modelo de amenazas y pruebas adversariales independientes.

## 4. Auditoría de arquitectura e interfaces

### 4.1 ABI C11

include/memkernel.h define una API C con handles opacos, enums, structs de configuración, códigos de estado, funciones de store, lectura, persistencia y sesiones. Permite tres modos de proveedor:
- callbacks del host para tokenización, detokenización, embeddings y reranking;
- punteros llama_model prestados por el host, cuya vida sigue siendo responsabilidad del host;
- rutas GGUF para que MemKernel cargue y gestione sus modelos mediante llama.cpp.

Esta flexibilidad es el punto de integración más valioso. No obstante, compartir llama_model* no significa que scheduler, allocator, streams CUDA, contextos de ejecución o políticas de memoria sean automáticamente compatibles. Hay que auditar ownership, thread-safety, lifetime, CUDA context, sincronización y errores de backend.

El ABI C11 es consumible desde Rust mediante FFI, pero eso no convierte el núcleo en Rust ni demuestra seguridad de memoria en el lado C++. Un wrapper Rust debería encapsular handles, ownership, errores, callbacks y cierre de sesión; unsafe debe quedar confinado y documentado.

### 4.2 Concurrencia y latencia declarada

La documentación declara lecturas concurrentes, escritura FIFO asíncrona, prefetch, pause/resume, prioridad de stream y afinidad CPU. El diseño sugiere que recall no espera a la cola de escritura.

Hay que probar cierre durante trabajos pendientes, cancelación, callbacks reentrantes, errores de modelo, escrituras simultáneas, snapshot durante actividad y vida de punteros prestados. La API no elimina la necesidad de contratos de concurrencia en el host.

### 4.3 Persistencia .npz

.npz es compatible con NumPy según el proyecto y se utiliza para guardar el almacén semántico; no es snapshot de KV de un runtime.

Antes de usarlo como formato durable compartido se deben comprobar atomicidad ante crash/falta de espacio, checksum e integridad, compatibilidad y migraciones, protección frente a archivos truncados/manipulados, locking multi-proceso, cifrado/control de acceso y consistencia con trabajos asíncronos pendientes.

### 4.4 Plataformas

v1.0.0 declara soporte nativo Windows x64 y Linux/WSL2 x86_64, CPU AVX2 y builds CUDA. Los wheels listados son Python 3.12 para Windows x64 y Linux x86_64. El SDK CUDA se describe para CUDA 13.0 y arquitecturas SM86/SM120.

**No se ha encontrado soporte Android ARM64 declarado en los artefactos v1.0.0.** No asumir que compila en Android por tener ABI C11. Habría que resolver NDK, dependencias, filesystem, threads, backend, modelos auxiliares, cuantización y presupuesto de RAM.

## 5. Evaluación de benchmarks publicados

| Benchmark comunicado | Resultado MemKernel | Interpretación prudente |
|---|---:|---|
| LoCoMo full 10 diálogos, 1.986 QA | 77,09% reply=none; 78,15% reply=low | Resultado de memoria conversacional; Full Context reportado 82,02%. |
| LongMemEval-S full 500 | 67,80% | Memoria de largo plazo; no recuperación KV exacta. |
| SWE-Bench-CL pytest, 19 tareas | 12/19 (63,16%) | Iguala NoMem en tareas resueltas; reduce tokens en subconjunto común según el autor. |
| Recall coarse CPU | <0,2 ms puro C++ declarado | Microdato del camino de selección; no todo el coste end-to-end. |
| Recall GPU k=8 | 35,8 ms p50 en RTX 5080 Laptop | Equipo distinto del MSI; no extrapolar. |
| Prefetch cache hit | ~0,19 ms | Cache hit, no miss ni consulta completa. |
| Async ingest | ~2 µs declarado | Enqueue, no finalización de extracción/consolidación. |

### Qué sugieren

- Una memoria semántica estructurada puede reducir el historial reenviado al modelo.
- La selección bajo presupuesto puede reducir prompt tokens y evitar interferencia de estado obsoleto.
- La separación entre lectura y consolidación en segundo plano puede ser útil para agentes interactivos.
- Las pruebas de coding son relevantes para uso de herramientas, aunque no muestran más tareas resueltas que NoMem.

### Qué no demuestran

No demuestran compresión KV ni reconstrucción exacta K/V; reducción de VRAM de atención, páginas QSA, PCIe o pinned memory; mejora de decode tok/s; preservación universal de identificadores/detalles; reproducibilidad independiente; seguridad general frente a prompt injection; port Android ARM64; ni compatibilidad directa con TensorFold o Strata.

SWE-Bench-CL requiere lectura precisa: MemKernel resuelve 12/19, igual que NoMem. Su argumento principal es reducción de tokens/coste frente a Full Context y LRU-RAG, no incremento de tareas resueltas sobre el brazo sin memoria.

Reproducción necesaria: datasets/licencias/hashes, harness, modelo/revisión, prompts, semillas, configuración, logs por pregunta, scoring, resultados brutos, fallos y costes. Repetir con baselines idénticos y partición held-out. No promover cifras del README a MEASURED LEONES.

## 6. Relación con la arquitectura de memoria de LEONES

La distinción clave es entre **memoria semántica de agente** y **estado de atención del modelo**.

| Plano | Objeto que conserva | Recuperación | Exactitud requerida |
|---|---|---|---|
| MemKernel | hechos, episodios, entidades, fragmentos, procedencia | selección semántica + lexical + reranker | Fidelidad factual; no reconstruye K/V |
| SGF-RS | representaciones/campos semánticos y referencias a fuentes/orbital memory | recuperación semántica y rehidratación | Etiquetar exacto vs aproximado |
| KVarN/K4V2 | tiles K/V cuantizados y metadatos | reconstrucción a FP16 para atención | Golden/tolerancia acordada |
| QSA/paged KV | páginas K/V por posición/capa | page table, refill y atención | Semántica exacta del runtime |
| CoRE/APP | residencia/reutilización de bloques KV | coordinación de ubicaciones y eviction | Identidad y validez exactas |
| Snapshots KV | estado de inferencia versionado | restauración de estado | Exactitud contractual |

### 6.1 KVarN/K4V2

KVarN reduce bytes de K/V mediante cuantización por tiles. En el diseño LEONES, el tile KVarN de 128 tokens se mapea a 32 páginas QSA de 4 tokens. Tile canónico, metadatos, sink/tail, publicación, refill, snapshots y leases forman parte del contrato KV.

MemKernel no reemplaza esos elementos. Su contribución potencial es anterior al prefill: si recupera menos hechos/fuentes, el motor recibe menos tokens y genera menos K/V nuevo. Medir ahorro de tokens de entrada, bytes KV generados y tiempo de prefill. No llamarlo compresión adicional del KV existente.

### 6.2 QSA, MTP y Q4Lite

MemKernel no debe tener autoridad sobre page tables QSA, anillo circular MTP KV, Radix Paged Arena Q4Lite, allocator GPU/host pinned, generaciones de página y leases, fencing, readers activos, reclamación, transacciones de publicación/rollback, CUDA Graph ni estado especulativo.

La capa semántica emite texto/fuentes/IDs con procedencia; el motor decide tokenización, prefill y gestión física KV.

### 6.3 CoRE/APP

CoRE/APP aborda coordinación de residencia y expulsión de prefijos KV entre instancias/niveles. MemKernel no tiene esa función. Pueden compartir telemetría de workload o planificación superior, pero CoRE/APP necesita identidad canónica de bloque KV, localizaciones y referencias; MemKernel necesita IDs de recuerdo, entidades, hechos, versiones y relevancia. Sus decisiones de expulsión no son intercambiables.

Una memoria semántica no puede invalidar un bloque KV que tenga lectores; una política KV no debe eliminar una fuente semántica necesaria para trazabilidad.

## 7. MemKernel frente a SGF-RS

LEONES ya dispone de SGF-RS como línea de investigación y prototipo independiente. El estado registrado el 2026-12-22 indica infraestructura Phase 1 y CI smoke integradas, pero evaluación semántica real con embeddings fijados y datos adversariales held-out pendiente. No se han demostrado aún calidad semántica real, ahorros VRAM, latencia de inferencia ni integración con motores.

| Dimensión | MemKernel | SGF-RS |
|---|---|---|
| Abstracción | Memoria persistente de agente | Memoria de contexto/representación semántica acotada |
| Contenido | hechos, episodios, entidades, perfil, historial seleccionado | unidades/campos semánticos con procedencia y almacenamiento orbital |
| Uso primario | prompt assembly y continuidad de agente | memoria de contexto y recuperación de largo alcance |
| Recuperación | Log-Det, grafo, BM25, reranker, Facility Location | lexical/vectorial y estrategia SGF en desarrollo |
| Exactitud | hechos/procedencia; no K/V exacto | diferencia fuente exacta, K/V exacto, reconstrucción aproximada y resumen |
| Evidencia LEONES | ninguna reproducción | infraestructura Phase 1/CI; campaña held-out pendiente |

Hay solapamiento en memoria persistente acotada, selección de contexto histórico, recuperación bajo presupuesto, control de información obsoleta, procedencia, abstención y reducción de prompt tokens. No son idénticos: MemKernel está más cerca de un sistema completo de memoria de agente con extracción, consolidación, perfil, sesión y API; SGF-RS investiga una representación/campo semántico y su relación con contexto del motor.

### Decisión para evitar duplicación

No crear ahora otro subsistema LEONES que replique extracción, indexación y recall de SGF-RS.

Usar MemKernel como:
1. baseline externo de memoria semántica de agente;
2. referencia de Log-Det / Facility Location / rate-distortion;
3. candidato alternativo si supera SGF-RS en tareas de agente;
4. posible provider opcional detrás de interfaz neutral si encajan API y licencia.

La Phase 1 SGF-RS debe incluir un brazo MemKernel si puede ejecutarse con las mismas preguntas, tokenizer/modelo, presupuestos y protocolo. Si no es reproducible, registrar el motivo; no fabricar baseline equivalente.

La simulación conjunta SGF/KV puede modelar el ahorro de tokens/contexto inducido por MemKernel, manteniendo separados bytes semánticos residentes, almacenamiento original/orbital, bytes KV exactos/comprimidos, scratch/staging/pinned/VRAM, coste de embedding/reranking y tokens reintroducidos.

## 8. Integración propuesta en TensorFold

MemKernel podría ofrecer memoria persistente entre conversaciones/sesiones y recuperar hechos antes de construir el prompt. La KV del motor se genera normalmente a partir del prompt ya construido.

    UI / Session
        |
        v
    Semantic Memory Interface
        |-- MemKernel (candidate provider)
        |-- SGF-RS (candidate provider)
        |-- conventional RAG / fallback
        |
        v
    Context assembler + provenance
        |
        v
    TensorFold tokenizer / prefill
        |
        v
    TensorFold native KV + attention + decode

Diseño recomendado:
- MemKernel como dependencia opcional fuera del core de inferencia.
- Interfaz neutral: ingest, recall, flush, snapshot, restore, health y close.
- Resultado de recall con IDs, texto, fuente, timestamp, versión, score, motivo y fidelity class.
- Context assembler decide orden y presupuesto.
- TensorFold sigue siendo autoridad de tokenización efectiva, prefill y KV.
- Desactivar memoria debe devolver comportamiento base sin cambio de formato ni regresión.

### Restricciones Mi 9T Pro / Android

MemKernel v1.0.0 declara binarios Windows x64 y Linux x86_64; no Android ARM64. El port requeriría NDK y auditoría de dependencias. El proveedor de embedding/reranking 0,6B no debe asumirse viable en el dispositivo: README declara ~1,71 GB de VRAM dual-model en RTX 5080 para Q8_0, cifra que no se traslada a Snapdragon 855.

Primer prototipo móvil: retrieval lexical/metadata o embeddings pequeños; proceso de memoria separado; límites de RAM/latencia; modo sin reranker; persistencia privada; permisos/cifrado; sin CUDA; primero build/ABI ARM64, después E2E. No se propone modificar/flashear Android.

### Gates TensorFold

1. Auditar TensorFold actual e interfaz sesión/contexto; registrar SHA.
2. Build CPU Linux; después cross-build ARM64.
3. Test ABI C11 y wrapper mínimo; comprobar ownership/cierre.
4. Ingest, save, restart, recall, abstention y delete con política explícita.
5. Comparar contexto completo, ventana, RAG, SGF-RS y MemKernel.
6. Medir RSS, almacenamiento, CPU, latencia y tokens prompt.
7. TensorFold sin/con memoria, mismas preguntas y modelos.
8. Android ARM64 sólo tras gates previas.

No se autoriza todavía integración runtime en upstream TensorFold.

## 9. Integración propuesta en Strata

Strata debe consumir memoria semántica por encima del motor, preferentemente en Orchestra / mem-layer, no dentro de KVarN, QSA o allocators.

    Agent / Conversation / Tools
              |
              v
    Orchestra / mem-layer
              |
              +-- Semantic Memory Provider
              |      |-- MemKernel (experimental)
              |      |-- SGF-RS (experimental)
              |      |-- RAG / fallback
              |
              v
    Context + provenance + token budget
              |
              v
    Strata prefill
              |
              v
    QSA / KVarN-K4V2 / MTP KV / Q4Lite
              |
              v
    Attention / decode / scheduler

### Contratos de separación

MemKernel no puede publicar en page table KV, fabricar K/V desde texto/embeddings, invalidar páginas con readers/leases activos, modificar generaciones/fencing tokens, omitir checks de modelo/tokenizer/RoPE/posición/geometría, compartir allocator/formato con KVarN, ni alterar snapshots KV o commit/rollback.

El provider sí puede devolver recuerdos/fuentes, explicar selección, indicar supersede, proponer prioridad de contexto, solicitar prefetch semántico y exponer presión/coste.

Orchestra/mem-layer abstrae el provider. La API del motor no debe depender de mk_store_t ni de structs MemKernel. Se recomienda adaptador de borde con versión propia y capability negotiation. El scheduler puede coordinar prefetch semántico con refill KV a nivel de tareas, pero colas, presupuestos, ownership, cancelaciones, deadlines y errores deben ser independientes: uno recupera texto/records; el otro páginas de atención.

### Gates Strata

1. Revalidar interfaces Orchestra/mem-layer sobre SHA actual.
2. Prototipo standalone de provider, sin tocar QSA/KVarN.
3. Test de contexto con procedencia y supersede.
4. Comparar prefill/tokens con y sin recall.
5. Ejecutar regresiones KV actuales sin cambios.
6. Probar concurrencia, cancelación y degradación.
7. Sólo después, evaluar coordinación de prefetch semántico/refill KV.
8. Abrir PR runtime sólo si benchmark demuestra beneficio y el INDEX maestro lo prioriza.

El diseño KVarN mantiene formato experimental opt-in y runtime como autoridad de residencia. MemKernel no cambia esta regla.

## 10. Posibilidades de fusión

### Fusión recomendable: contratos y plano de control

Compartir interfaz abstracta de memoria semántica, esquema de procedencia, observabilidad, presupuesto de contexto y protocolo de benchmark.

Elementos potencialmente reutilizables: IDs de sesión/turno/fuente/segmento; USER/TOOL/ASSISTANT autenticado por host; estados CURRENT/SUPERSEDED/UNKNOWN; score y explicación; presupuesto tokens; abstención; checksums y esquema versionado; telemetría y coste.

### Fusión conceptual: políticas

Log-Det, Facility Location, contribución marginal por byte y shadow price pueden inspirar políticas de selección/eviction en SGF-RS o capa semántica común. No trasladar sin prueba:
- Log-Det puede ayudar a diversidad, no garantiza retener identificadores raros.
- Facility Location optimiza cobertura, pero puede descartar un dato singular esencial.
- Eviction semántica tolera pérdida/reconstrucción; KV exacto no.
- U > T > A es procedencia/autoridad de contenido, no sincronización ni aislamiento de memoria.

### Fusión no recomendable: almacenamiento físico

No fusionar páginas MemKernel con páginas KV, .npz con snapshots KV, índices de entidades con page tables, eviction semántica con leases KV, callbacks de embedding con kernels de atención ni almacén cinco-zonas con allocator GPU.

## 11. Riesgos y cuestiones abiertas

| Riesgo | Consecuencia | Mitigación |
|---|---|---|
| Extracción errónea | Recuerdo falso/incompleto | Ground truth, source spans y auditoría |
| Hecho supersedido | Estado obsoleto | Versiones, temporalidad y stale-fact rate |
| U/T/A mal etiquetado | Herramienta eleva autoridad | Host autentica fuente; spoofing tests |
| Facility Location omite dato raro | Pérdida de identificador | Literal recall y constraints |
| Reranker/modelos caros | Coste supera ahorro | Coste total; modo CPU/lexical |
| Prefetch concurrente | Contención CPU/GPU | Prioridad, cuotas, cancelación, fallback |
| Snapshot corrupto | Pérdida de memoria | Checksum, atomic write, backup, fuzz |
| Persistencia sensible | Exposición de datos | ACL, cifrado, retención y borrado verificable |
| ABI/lifetime | UAF, deadlock, callbacks tardíos | FFI ownership y stress tests |
| Port Android | Build/consumo inviables | NDK, ARM64, no-CUDA, RSS y E2E |
| Duplicación SGF-RS | Pipelines y métricas incompatibles | Benchmark común; interfaz neutral |
| Claims no reproducidos | Decisión basada en marketing | Reproducción independiente |

Preguntas abiertas: exportación de recuerdos con fuente/offsets; atomicidad .npz ante crash; multi-proceso; privacidad/cifrado/borrado; callback que falla o se bloquea; perfil obsoleto; precisión de rutas/commits/números/comandos; actualización de embeddings; dependencias/licencias transitivas; coste completo RAM/VRAM/CPU/almacenamiento.

## 12. Plan experimental LEONES

### Fase 0 — Auditoría estática y reproducibilidad

Fijar release/SHA MemKernel; inspeccionar árbol, CMake, dependencias, third-party, licencias y flags; ejecutar memkernel audit, ABI C11 y test suite en entorno limpio; verificar invariantes, serialización, transacciones y fallos; separar CPU/CUDA; guardar hashes y logs.

**Aceptación:** build/test/audit reproducibles o fallos clasificados, inventario de dependencias/licencias, sin claims de rendimiento.

### Fase 1 — Comparación semántica

Brazos mínimos: contexto completo; ventana deslizante; RAG sobre fuente original; SGF-RS lexical/vector; MemKernel; SGF-RS + source recall si existe; MemKernel + source audit si la API lo permite.

Reutilizar el diseño SGF Phase 1: mínimo 200 conversaciones y 1.000 queries sintéticas deterministas, split por sesión, casos exactos, paraphrase, temporal, multi-hop, contradicción, supersede, negación y ausentes. No mezclar sintético y corpus público.

Métricas: Recall@1/3/5/10, Precision@K, MRR; Exact Match de identificadores/rutas/commits/números/fechas; source-span resolution; provenance validity; stale-fact rate; contradiction resolution; abstention; tokens de contexto; bytes store/original y RSS; ingest/recall p50/p95 y CPU; coste embedding/rerank; answer quality secundaria.

**Aceptación:** no inferioridad declarada para facts exactos, trazabilidad completa de afirmaciones sustentadas y stale-fact/abstención dentro de márgenes fijados antes del held-out. Si falla exactitud o procedencia, no avanzar a motor.

### Fase 2 — Simulación semántica + KV

Sobre la línea de simulación KV existente, sin kernels reales: traces tokens/recuerdos; tokens evitados por recall; bytes KV teóricos evitados según geometría fijada; coste recall/embedding/staging/almacenamiento; escenarios contexto/hit-rate/churn/múltiples sesiones; comparar LRU/RAG/SGF/MemKernel.

**Regla:** simular KV que no se llega a crear por reducir prompt. No modelar compresión ni reconstrucción de páginas K/V ya generadas. Reportar coste semántico y KV por separado.

### Fase 3 — Adaptador TensorFold

Sólo tras Fases 1/2: interfaz neutral; providers MemKernel/SGF-RS intercambiables; fallback TensorFold base; sesión persistente; benchmark controlado de prefill/tokens/memoria/calidad; port Android separado.

### Fase 4 — Adaptador Strata

Sólo tras Fases 1/2: provider detrás de Orchestra/mem-layer; no modificar backends KV; test concurrencia/cancelación; regresiones KV verdes; medir prefill/calidad; después estudiar coordinación prefetch semántico/refill.

## 13. Criterios de decisión

| Criterio | MemKernel | SGF-RS | Decisión LEONES |
|---|---|---|---|
| Memoria semántica de agente completa | Sí, según diseño publicado | Parcial/en investigación | Comparar |
| Recuperación lexical y rerank | Integrada | Componentes en desarrollo | Mismo corpus |
| Representación orientada a contexto/KV | No directamente | Sí, objetivo de investigación | SGF más próximo a línea KV |
| Persistencia y sesiones | API y .npz | Orbital store/procedencia en diseño | Auditar garantías |
| Trust/provenance | U>T>A lógico | Source provenance/fidelity classes | Combinar ideas, no equivalencia |
| Android ARM64 | No demostrado | Rust portable potencial, no validado | Gate separada |
| TensorFold / Strata | No demostradas | No demostradas | No integrar antes de Phase 1 |
| KV exacto | No | No demostrado universalmente | Runtime conserva autoridad |
| Adopción inmediata | No | No | Sólo investigación |

**LEONES:** MemKernel como objeto de evaluación y baseline externo, comparado con SGF-RS. No dependencia canónica todavía.

**TensorFold:** candidato a memoria persistente de sesión/contexto con adaptador neutral y port ARM64 posterior. KV nativa intacta.

**Strata:** candidato a provider semántico vía Orchestra/mem-layer. No dentro de KVarN/K4V2, QSA, MTP ni Q4Lite.

**KVarN/K4V2:** ninguna sustitución ni modificación de formato. Medir ahorro indirecto por tokens de prefill evitados.

**CoRE/APP:** línea distinta de residencia/reutilización KV; no fusionar eviction con expulsión semántica.

**Looped:** explorar si selección semántica y recuperación iterativa mejoran uso de memoria, sin atribuir a MemKernel un mecanismo looped que no forma parte de su contrato básico.

## 14. Checkpoint y condición de parada

**Estado actual:** RESEARCH_ONLY / REVIEWED. Sólo análisis documental. No hay build, tests, benchmarks, port, integración ni mediciones LEONES.

Decisiones derivadas:
- no sustituir KV ni modificar contratos runtime;
- no copiar/acoplar código antes de auditar dependencias/licencia;
- no duplicar SGF-RS; primero comparación común;
- mantener providers desacoplados y fallback base;
- separar memoria semántica, fuente original y estado KV exacto.

**Siguiente gate recomendada:** auditoría estática/reproducibilidad de MemKernel y adición de un brazo MemKernel a la campaña SGF-RS, si puede ejecutarse bajo el mismo protocolo. No requiere MSI inicialmente.

**Condición de parada:** si la reproducción exige credenciales/costes no aprobados, modelos/hardware fuera de presupuesto o no se obtienen artefactos/licencias/datasets suficientes, registrar bloqueo y detener sin afirmar equivalencia.

Este expediente no altera prioridades ni aceptación de los INDEX maestros de LEONES ni autoriza cambios de runtime. Cualquier implementación sustancial debe pasar gates HDAE y mantener la aprobación humana sobre arquitectura, alcance y aceptación.

## 15. Referencias

1. MemKernel: https://github.com/flufy3d/MemKernel
2. v1.0.0 changelog: https://github.com/flufy3d/MemKernel/blob/main/CHANGELOG.md
3. Ring-0 math: https://github.com/flufy3d/MemKernel/blob/main/docs/v05_ring0_math.md
4. C11 API: https://github.com/flufy3d/MemKernel/blob/main/docs/c_api.md
5. C ABI: https://github.com/flufy3d/MemKernel/blob/main/include/memkernel.h
6. MIT license: https://github.com/flufy3d/MemKernel/blob/main/LICENSE
7. SGF LEONES: https://github.com/robertosantosx2/LEONES/tree/main/docs/subprojects/SGF
8. SGF-RS: https://github.com/robertosantosx2/sgf-rs
9. Strata KVarN design: https://github.com/robertosantosx2/LEONES/blob/main/docs/subprojects/Strata/KV-KVARN-K4V2-DESIGN-2026-12-14.md
10. CoRE/APP: https://github.com/robertosantosx2/LEONES/tree/main/research/experiments/coordinated-kv-residency-adaptive-prefix-eviction-20261216
11. TensorFold: https://github.com/ashhart/TensorFold
12. Strata upstream: https://github.com/Niko1221/Strata
