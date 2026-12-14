# SGF — revisión algorítmica, hipótesis matemáticas y auditoría de implementación

**Estado:** análisis de diseño; no es una reproducción del algoritmo original.  
**Relacionado:** [README SGF](README.md) · [arXiv:2612.17084](https://arxiv.org/abs/2612.17084)  
**Candidato clean-room comunicado:** [data2json/sgf](https://github.com/data2json/sgf) (pendiente de inspección de fuentes; no se atribuyen aquí detalles no verificados).  
**Fecha de revisión:** 2026-12-14.

## 1. Qué afirma SGF y qué problema resuelve

En autoregressive decoding, el KV cache almacena para cada capa y posición las claves y valores producidos durante el prefill/decode. Para una arquitectura decoder densa, una aproximación habitual del coste es:

\[
B_{KV} \approx 2 \cdot L \cdot T \cdot H_{kv} \cdot D_h \cdot b
\]

donde L es el número de capas, T los tokens conservados, H_kv las cabezas KV, D_h la dimensión por cabeza y b los bytes por elemento. La fórmula no incluye alineación, allocator overhead, metadatos, bloques de paginación, scratch ni duplicados temporales.

SGF propone que el estado de atención residente deje de crecer linealmente con T. Conserva una ventana exacta reciente y resume historia más antigua en una representación de capacidad fija; por separado persiste detalles históricos que podrían necesitarse después. El método pretende que el modelo continúe atendiendo a una memoria condensada y que los datos puntuales se recuperen como estados KV cuando sean relevantes.

La afirmación de “unmodified model” se interpreta como pesos sin alterar. No implica que el runtime, la política de posiciones ni la construcción del estado de atención sean idénticos al baseline.

## 2. Campo residente: modelo conceptual

### 2.1 Ventana exacta y wells

La separación funcional que debemos implementar y medir es:

- **Recent/exact window:** posiciones más recientes retenidas en forma KV convencional, sin compresión.
- **Wells/centroids:** slots residentes que representan grupos de posiciones antiguas.
- **Mass:** número o peso efectivo de tokens representados por cada well.
- **Representative position:** posición asignada al well dentro del frame rotatorio permitido.
- **Provenance:** referencias a los tokens/segmentos originales de los que procede el well.

Un slot no debe ser solo un vector. Debe contener, como mínimo, K/V por capa o una referencia a la representación compartida, masa, posición, intervalo/fuentes, versión de algoritmo, estado de fidelidad y estadísticas de dispersión. Si la implementación agrega por capa, el layout debe reflejarlo explícitamente.

### 2.2 Centroides ponderados y bias de masa

Una hipótesis matemática natural para un grupo C_i de m_i claves es:

\[
\mu_i = \frac{1}{m_i}\sum_{j\in C_i} k_j,
\qquad
\nu_i = \frac{1}{m_i}\sum_{j\in C_i} v_j
\]

y una atención aproximada con logit ajustado:

\[
s_i(q) = q^T\mu_i + \ln(m_i)
\]

\[
\operatorname{Attn}_{SGF}(q) =
\frac{\sum_i e^{s_i(q)}\nu_i}
{\sum_i e^{s_i(q)}}
\]

El término ln(m_i) compensa que un slot represente múltiples tokens: si todas las claves del grupo fueran idénticas, la suma de sus contribuciones al softmax sería exactamente equivalente a añadir ln(m_i) al logit del representante. Para claves distintas, sustituir el conjunto por su centroide no es una identidad exacta: el error depende de la dispersión del grupo y de la consulta q. Por ello, mass bias no restaura la información perdida ni garantiza equivalencia de atención.

**Implicación de diseño:** registrar dispersión intra-well y medir error de atención frente al KV original. Los merges de grupos heterogéneos deben penalizarse o evitarse. El merge cost no puede reducirse a distancia euclídea sin validar geometría, capa, cabeza y distribución de consultas.

### 2.3 Merge cost: lo conocido y lo desconocido

El paper describe merges y centroides ponderados, pero no publica la función completa de coste ni todos los parámetros. No debemos inventar una fórmula y presentarla como la original.

Para una implementación experimental independiente, evaluar por ablación varios términos:

- distancia entre centroides K, normalizada por capa/cabeza;
- dispersión de claves y valores dentro de cada well;
- diferencia de posición/segmento y preservación de orden;
- masa de cada grupo y desequilibrio tras el merge;
- similitud de activación bajo un conjunto de consultas de calibración;
- impacto medido en atención/salida sobre un corpus de replay.

La política de merge debe ser determinista para una misma secuencia y configuración, o registrar semillas/orden de actualización. Debe soportar rollback desde el registro orbital si un merge degrada demasiado la calidad.

## 3. RoPE y frame de posiciones acotado

### 3.1 Pre-RoPE no es un detalle opcional

En arquitecturas RoPE, la rotación posicional se aplica a las queries/keys según la posición. Si se agrupan claves ya rotadas de posiciones distintas, el promedio mezcla vectores en marcos posicionales diferentes. El diseño descrito como pre-RoPE sugiere agrupar la representación de clave antes de aplicar la rotación de posición al representante.

Para un well con clave base mu_i y posición representativa p_i, el runtime aplicaría la transformación rotatoria correspondiente a p_i al materializar la clave en atención. La query continúa usando la posición del token actual. El valor normalmente no recibe la misma rotación RoPE, pero esto debe verificarse por arquitectura/backend.

### 3.2 El frame acotado y sus riesgos

Mapear millones de posiciones históricas a un rango rotatorio entrenado evita usar índices fuera del rango nominal, pero no hace que el modelo haya sido entrenado con esa historia comprimida. Además, el mapeo altera distancias relativas entre tokens/wells. RoPE codifica relaciones posicionales; limitar las posiciones exige definir:

- orden monotónico de los representantes;
- política de asignación de posiciones y colisiones;
- preservación de la ventana local exacta;
- separación entre posiciones recientes y wells históricos;
- comportamiento al llenar el frame y al consolidar nuevos grupos;
- tratamiento de escalados RoPE específicos (theta, scaling, YaRN/otros);
- máscaras causales y reglas de atención entre wells y ventana.

La compresión temporal no equivale a extrapolación posicional gratuita. Debemos probar tareas sensibles al orden, distancia, recencia y repetición, además de needle retrieval.

## 4. Orbital Memory: persistencia y escritura

### 4.1 Por qué surprisal no basta por sí solo

Surprisal de un token puede expresarse como:

\[
I_t = -\log p(x_t\mid x_{<t})
\]

Un gate basado en surprisal prioriza material inesperado para el modelo, pero “inesperado” no es sinónimo de “importante para el futuro”. Un número de factura puede ser poco sorprendente; una frase novedosa puede no volver a ser útil. El paper no publica todos los gates/umbrales de escritura.

Diseñar una política experimental separando señales:

- surprisal token/segmento;
- entidades, fechas, cantidades, identificadores y nombres propios;
- afirmaciones explícitas del usuario y preferencias duraderas;
- novedad frente a lo ya persistido;
- estabilidad/confianza y sensibilidad/privacidad;
- coste de almacenamiento y presupuesto de escritura.

No guardar secretos ni información sensible por defecto. La política de retención, cifrado, borrado y exportación es parte del producto, no un detalle de SQLite.

### 4.2 Registro orbital mínimo

Cada registro debería incluir:

- ID estable, sesión/conversación y rango de tokens;
- texto/token IDs originales cuando la política lo permita;
- hash/checksum y versión del tokenizer;
- timestamps y orden causal;
- capa/modelo/arquitectura/versión de pesos cuando se persistan KVs;
- payload exacto o referencia a archivo de KVs;
- señales de gate y razón de escritura;
- índices lexical/semántico y referencias de procedencia;
- política de expiración/retención y estado de borrado.

SQLite puede servir como catálogo/transacción/índice inicial; no debe asumirse que sea el formato óptimo para payloads tensoriales grandes. Comparar blobs, archivos append-only, mmap y formatos chunked, midiendo write amplification, fsync, recuperación y concurrencia.

## 5. Orbital Recall y rehidratación KV

### 5.1 Distinción crítica: texto exacto frente a KV exacto

Hay tres operaciones diferentes:

1. Recuperar el texto/token IDs originales desde disco.
2. Recalcular KVs con los pesos originales.
3. Recuperar los mismos KVs que se produjeron en el contexto causal original.

La primera es exacta si el registro está íntegro. La segunda no garantiza la tercera: las activaciones/KVs de un segmento dependen del contexto causal previo y de la arquitectura. Reprocesar el fragmento aislado puede producir KVs diferentes. Para una restauración realmente exacta se necesita almacenar los KVs originales (incluyendo capas, cabezas, posiciones y precisión), o conservar suficiente estado causal para reproducir exactamente el prefill original.

Si los KVs se guardan antes de RoPE, la rehidratación necesita también la semántica posicional original y el mismo esquema de rotación. Si se guardan después de RoPE, deben respetarse exactamente las posiciones/máscaras del runtime que los generó. Un KV no es intercambiable entre modelos, revisiones de pesos, tokenizers, layouts o configuraciones RoPE.

### 5.2 El scoring de recall es una incógnita importante

El paper no expone el scoring completo. Una política de recall independiente debe medir por separado:

- recall@k del fragmento correcto;
- precisión@k y falsos positivos;
- consultas ambiguas y entidades homónimas;
- latencia p50/p95 y coste de lectura;
- presupuesto de tokens/slots rehidratados;
- duplicados, contradicciones y actualización de hechos;
- efecto causal en la respuesta final.

Candidatos de señales para una heurística propia: similitud semántica, coincidencia lexical/entidad, tipo de consulta, intervalo temporal, prominencia del hecho, confianza/procedencia y coste de rehidratación. Mantener el scorer como módulo aislado y versionado.

### 5.3 Cómo se inyecta la memoria

El claim distintivo es que el recall reintroduce estados KV en vez de añadir un bloque de texto al prompt. Eso no es RAG clásico, pero sigue existiendo una búsqueda/selección sobre un almacén externo. La diferencia es la interfaz de integración: estados de atención en lugar de texto recuperado.

Hay que demostrar que la inserción respeta:
- layout y stride KV del motor;
- causalidad y máscara;
- posiciones RoPE;
- orden de secuencia;
- GQA/MQA y cabezas compartidas;
- cuantización/precisión y escalas;
- CUDA Graphs, paginación y buffers de scratch;
- sincronización CPU/GPU y vida útil de buffers.

Un recall que modifique KVs sin preservar estas invariantes puede compilar y generar texto, pero producir resultados semánticamente inválidos.

## 6. Auditoría del clean-room data2json/sgf

URL indicada: https://github.com/data2json/sgf

El usuario informa que el proyecto contiene PyTorch + Triton, SPEC.md, un módulo heurístico independiente, almacenamiento SQLite y pruebas con Qwen3.5-0.8B híbrido. Son pistas valiosas para una inspección prioritaria, pero **en esta revisión no se ha podido recuperar el contenido del repositorio a través de la conexión GitHub**. La búsqueda de código tampoco devolvió archivos. Por tanto, todos los detalles de implementación, licencia, métricas y commits permanecen **USER-REPORTED / UNVERIFIED** hasta inspección directa.

Auditoría obligatoria antes de adoptar código o cifras:

1. Confirmar repositorio, autoría, commits, fechas, tags y licencia en el árbol real.
2. Leer SPEC.md y mapear cada requisito a una función/test.
3. Leer heuristics.py y separar heurísticas propias de afirmaciones atribuidas al paper.
4. Inspeccionar kernel Triton, layout, dtypes, strides, sincronización y compatibilidad.
5. Confirmar qué significa “16.6 MB”: capas globales, solo tensores SGF, pico o steady-state, y si excluye otras capas KV.
6. Reproducir la medición flat-VRAM con baseline y profiler.
7. Determinar si Qwen3.5-0.8B usa atención híbrida y qué capas/paths cubre la cifra.
8. Ejecutar tests de exactitud, recall, reinicio, corrupción, concurrencia y degradación.
9. Verificar Apache-2.0 y avisos adicionales; revisar independencia respecto del texto/código patent-pending.
10. Registrar hashes y artefactos de las ejecuciones.

**No extrapolar** un resultado de capas globales en un modelo híbrido a todo el KV de un modelo denso. El número de bytes, capas cubiertas y tipo de atención deben figurar en cada resultado.

## 7. Interpretación de resultados publicados

Los valores aportados para Gemma 4 E2B (19 MB, RULER 87.1/86.3/80.7/82.4, conversaciones de 20.000 turnos y 71% en 424 preguntas) son resultados reportados por el autor del paper. Deben conservarse con el modelo, longitud, harness y condiciones exactas.

No mezclar:
- memoria residente SGF con RAM/VRAM total;
- score RULER con exactitud factual general;
- recuperación correcta del orbital store con respuesta correcta del modelo;
- longitud total histórica con contexto simultáneo del KV;
- una conversación sintética con un agente real que usa herramientas, cambia archivos y necesita estado operacional.

La cifra 333/424 se refiere, según el resumen proporcionado, a casos donde orbital recall entregó el valor correcto; el 71% es la tasa de respuestas correctas del modelo. Son métricas distintas y deben mantenerse separadas.

## 8. Plan experimental LEONES

### Fase A — Verificación del algoritmo

- Transcribir las operaciones descritas por el paper a pseudocódigo.
- Marcar cada elemento como PAPER-SPECIFIED, PAPER-UNDERSPECIFIED, CLEANROOM-IMPLEMENTED o LEONES-DESIGN.
- Identificar las decisiones no publicadas: merge cost, write gates, recall score, frame mapping, slot allocation y consolidación.
- No rellenar huecos silenciosamente.

### Fase B — Microbench matemático

Antes de conectar un LLM, comparar atención exacta con atención agrupada sobre tensores sintéticos y KVs capturados:
- grupos de claves idénticas: verificar el caso donde ln(m) produce equivalencia;
- grupos con ruido controlado: medir error frente a dispersión;
- grupos multimodales: medir cuándo un centroide colapsa clusters distintos;
- posiciones RoPE: medir error por remapeo;
- distintas masas y tamaños de ventana.

Esto permite aislar error algorítmico del error del modelo.

### Fase C — Prototipo de memoria

Implementar persistencia exacta y procedencia primero. El agregador aproximado no debe borrar el original. Construir un replay determinista para comparar atención/KV antes y después de consolidar.

### Fase D — Modelo y runtime

Elegir modelo denso y arquitectura de atención simple como primer control, y después modelo híbrido. No comenzar por el híbrido como único caso, porque complica atribuir qué parte del cache se ha comprimido. Para TensorFold, el port de PyTorch/Triton a Zig/CUDA no debe darse por trivial: reutilizar SPEC/fixtures si la licencia lo permite, pero diseñar una implementación nativa compatible con sus contratos y allocator.

### Fase E — Carga agentiva

Tras RULER y tests controlados, usar trazas reproducibles de agente: hechos de pasada, cambios de archivos, decisiones, nombres de herramientas, resultados de comandos y contradicciones/actualizaciones. Medir recuperación correcta y acción correcta por separado. Una memoria útil para agentes debe conservar provenance y estado operacional, no solo semejanza semántica.

## 9. Criterios de promoción a TensorFold

No integrar en upstream hasta demostrar:

- backend opcional; KV convencional sigue siendo default y fallback;
- ninguna pérdida silenciosa de contexto o persistencia;
- soporte explícito por arquitectura, no detección optimista;
- tests de RoPE, GQA/MQA, máscara causal y rehidratación;
- mediciones de memoria total y residente desglosadas;
- benchmark A/B con mismo modelo, prompts, tokens y hardware;
- degradación de calidad acotada y publicada;
- licencia/IP revisadas y atribución limpia;
- compatibilidad con scratch diferido, CUDA Graphs y allocator de TensorFold.

## 10. Registro de certeza

| Afirmación | Estado en LEONES |
|---|---|
| El paper propone campo residente, orbital memory y recall | PAPER-REPORTED |
| 19 MB en Gemma 4 E2B hasta 4M | PAPER-REPORTED; no reproducido |
| logit mass bias ln(M_i) | USER-SUPPLIED DETAIL; verificar en el texto completo y ecuaciones |
| clean-room data2json/sgf usa PyTorch/Triton/SQLite | USER-REPORTED; repositorio no inspeccionado |
| 16.6 MB en capas globales de Qwen3.5-0.8B | USER-REPORTED; benchmark no reproducido |
| Apache-2.0 del clean-room | USER-REPORTED; revisar LICENSE del commit exacto |
| Algoritmo de merge/write/recall completo | NO PUBLICADO / NO VERIFICADO |
| Integración TensorFold | NO IMPLEMENTADA |
| Compatibilidad Qwen/Gemma/Llama | NO DEMOSTRADA |

## Referencias

- Paper y PDF: https://arxiv.org/abs/2612.17084 · https://arxiv.org/pdf/2612.17084
- Clean-room indicado: https://github.com/data2json/sgf
- Paper indexado en Hugging Face: https://huggingface.co/papers/2612.17084
- TensorFold: https://github.com/ashhart/TensorFold
