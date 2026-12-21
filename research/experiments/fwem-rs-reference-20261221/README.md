# FWEM-RS — plan de implementación de referencia independiente en Rust

**Fecha de auditoría:** 2026-12-21  
**Estado:** RESEARCHED / DESIGN PROPOSAL — no implementation, training, benchmark or engine integration is claimed.  
**Autoridad:** este expediente define la propuesta inicial y sus gates; cualquier cambio sustancial de alcance o aceptación requiere dirección humana conforme a HDAE.

## 1. Objetivo

Diseñar e implementar fwem-rs, una referencia Rust independiente y clean-room de Fast Weight External Memory (FWEM), basada en el paper original y contrastada con el repositorio de los autores:

- Paper: https://arxiv.org/abs/2612.27029 (alphaXiv alias: https://www.alphaxiv.org/abs/2612.fwem).
- Código de los autores: https://github.com/sdkyuanpanda/FWEM.
- Pesos publicados: https://huggingface.co/sdkyuan/FWEM-Qwen3.5-4B-v1.
- Repositorio SGF-RS, usado como referencia de metodología y disciplina de integración: https://github.com/robertosantosx2/sgf-rs.

La implementación de referencia debe hacer explícitas las ecuaciones, invariantes, formatos, estados y límites numéricos de FWEM, permitir pruebas deterministas y servir como oráculo independiente para futuras implementaciones optimizadas. No debe convertirse en una copia Rust del código PyTorch ni depender de TensorFold, Strata o LLM.asm.

## 2. Qué se reproduce

FWEM añade a un LM preentrenado una memoria episódica externa de tamaño fijo, implementada como MLP residual:

M(x) = x + W2M GELU(W1M x)

con W1M ∈ R^(n×d) y W2M ∈ R^(d×n). Los pesos de este MLP son fast weights y cambian mediante actualizaciones generadas por el modelo; no se actualizan con gradientes durante inferencia.

### Escritura

Para un chunk desalojado c[1..L]:

1. Concatenar la representación del chunk con los embeddings de los pesos de memoria actuales.
2. La proyección compartida WeightProj: R^(2d) → R^d convierte cada par de vectores de neurona en un embedding.
3. Un proveedor del LM procesa [chunk, weight_embeddings] en orden causal y devuelve los estados finales z_i de las posiciones de memoria.
4. El FWP aplica dos capas Transformer (self-attention multi-head y SwiGLU) y una proyección de salida para producir Δw_i ∈ R^(2d).
5. Aplicar la escritura residual a las filas de W1M y columnas de W2M, con la escala indicada por el paper.

### Lectura

1. Calcular el score de la compuerta lineal s_t = W^G h_t + b^G.
2. Comparar con el umbral τ (el paper usa 0 como default): generación normal o lectura de memoria.
3. Proyectar q_t = W^Q h_t.
4. Evaluar m_t = W^P(q_t + MLP(q_t)) y devolver el vector como siguiente input continuo del LM, no como token de vocabulario.
5. Respetar límites de lectura: máximo 64 consecutivas y 128 por respuesta en la configuración descrita.

La memoria por conversación/usuario debe estar aislada. Los memory tokens generados durante una respuesta son temporales y no se escriben de vuelta automáticamente en el estado episódico.

## 3. Parámetros de referencia y cautelas

El paper usa Qwen3.5-4B con hidden size d=2560 y n=10240=4d. El MLP de memoria contiene aproximadamente 52.4 millones de parámetros (dos matrices de tamaño n×d y d×n). La escritura añade 10,240 embeddings de pesos al procesamiento de cada chunk; el FWP aplica atención completa sobre esas posiciones. El coste de escritura no es trivial y debe medirse por separado del decode.

La configuración experimental descrita incluye ventana reciente de 8,192 tokens y chunks de escritura de hasta 4,096 tokens. El paper reporta 12.4 GB de pico GPU constante entre 16K y 1M tokens en una B200, pero eso es un resultado externo, no una expectativa transferible al MSI ni a otros motores.

**No extrapolar:** el artículo demuestra recall útil en tareas y escalas concretas, no memoria ilimitada ni recuperación exacta. En RULER/random-string lookup la memoria FWEM cae al suelo de la ventana deslizante; las escrituras densas pueden interferir; el coste de escritura no se amortiza en flujos cortos. La implementación debe conservar estos casos negativos en su suite.

## 4. Arquitectura propuesta de fwem-rs

Separar el proyecto de SGF-RS: FWEM es un algoritmo neuronal de compresión episódica; SGF-RS es una capa de coordinación/política y sus adaptadores de runtime. La independencia evita convertir un prototipo de memoria neuronal en una dependencia del sistema de caché.

Workspace sugerido:

| Crate | Responsabilidad |
|---|---|
| fwem-types | Tipos validados, dimensiones, configuración, errores, identificadores y límites de lectura/escritura. |
| fwem-math | RMSNorm, GELU, SwiGLU, proyecciones y operaciones tensoriales de referencia con acumulación estable. |
| fwem-memory | MLP residual, inicialización, estado mutable, lectura y actualización residual. |
| fwem-writer | WeightProj, FWP y contrato del proveedor de hidden states del LM. |
| fwem-reader | Gate, query/projection heads, bucle de memory-token y límites de lectura. |
| fwem-checkpoint | Formato versionado de estado, metadatos de modelo/tenant, checksum, carga transaccional y validación. |
| fwem-oracle | Fixtures dorados, comparación numérica, pruebas de propiedades y referencia CPU determinista. |
| fwem-bench | Trazas reproducibles, coste de write/read, calidad de recall, uso de memoria y comparación de políticas. |
| fwem-cli | Herramientas de inspección, import/export y replay de experimentos. |

No es necesario que todos los crates sean públicos desde el inicio. La API debe ser privada por defecto y el estado mutable sólo puede cambiar mediante operaciones validadas.

### Contrato del modelo anfitrión

El core no debe implementar ni asumir un transformer concreto. Definir un trait conceptual HiddenStateProvider que acepte un batch ordenado de embeddings/posiciones y devuelva hidden states finales, junto con capacidades declaradas:

- hidden size y dtype;
- soporte de inputs continuos (embeddings que no proceden del vocabulario);
- causalidad y posición/RoPE;
- posibilidad de obtener hidden states intermedios/finales;
- límites de secuencia y batch;
- identidad del modelo, tokenizer, plantilla y revisión de pesos.

El primer backend puede ser un proveedor de fixtures deterministas. Un backend real se añadirá sólo después de validar el contrato. No simular hidden states reales con embeddings aleatorios y luego presentar el resultado como FWEM funcional.

## 5. Clean-room, licencias y procedencia

El repositorio original declara código AGPL-3.0-only y pesos MIT; el paper se publica bajo CC BY 4.0. El nuevo código debe derivarse de las ecuaciones, descripción, protocolos y resultados públicos del paper, con atribución clara. No copiar archivos, funciones, tests, comentarios ni estructura expresiva del repositorio Python. Antes de portar cualquier fragmento de código se exige revisión legal/licencia y una decisión explícita.

Propuesta inicial de licencia del proyecto: **AGPL-3.0-only**, coherente con la política de Rust experimental de SGF-RS y compatible con el carácter copyleft del código original, sin implicar que el nuevo código sea derivado de él. Los pesos MIT deben conservar su licencia y avisos propios; no mezclar sus términos con los del código. Mantener SBOM/procedencia de dependencias y no incorporar pesos ni datasets al repositorio Git.

## 6. Estándar de ingeniería Rust

Adoptar el flujo de SGF-RS:

- Beautiful Rust como estándar obligatorio; leer las guías rust-best-practices, rust-review y rust-port antes de implementar o portar.
- MSRV explícita y fijada; Rust seguro, sin unsafe en el core.
- Tipos que expresen invariantes; fallos esperados con Result; APIs públicas mínimas y documentadas.
- Dependencias pequeñas y justificadas; no introducir runtime ML pesado en el core de referencia.
- Validación CI: cargo fmt --all -- --check; cargo clippy --workspace --all-targets -- -D warnings; cargo test --workspace --locked; cargo doc --workspace --no-deps; cargo build --workspace --release --locked.
- Toda optimización debe compararse con la referencia numérica; primero corrección, después rendimiento.

## 7. Plan de ejecución por gates

| Gate | Trabajo | Criterio de salida |
|---|---|---|
| G0 — especificación | Congelar ecuaciones, convenciones de tensores, inicialización, normalización, límites, precisión y ciclo de vida. | Documento de especificación revisado; ninguna ambigüedad crítica sin registrar. |
| G1 — matemática | Tipos, matrices pequeñas, MLP residual, GELU, RMSNorm, inicialización y updates. | Golden vectors y pruebas de propiedades; identidad cuando W2=0; update residual correcto. |
| G2 — escritura | WeightProj + FWP de dimensiones pequeñas y contrato del LM hidden-state provider. | Replay determinista de chunk; actualización reproducible; fallo atómico ante NaN/Inf/shape mismatch. |
| G3 — lectura | Gate, query, memory head, memory token y bucle de lecturas. | Decisiones de gate exactas en fixtures; límites 64/128; memoria vacía; no contaminación entre turnos. |
| G4 — checkpoint | Serialización versionada, aislamiento por sesión, restauración transaccional y validación de identidad. | Round-trip bitwise donde el formato lo permita; incompatibilidad => miss/rechazo, nunca coerción. |
| G5 — referencia de inferencia | Conectar un proveedor real de hidden states y pesos FWEM compatibles. | Paridad numérica con fixtures/outputs de referencia del paper o del checkpoint; documentar cualquier desviación. |
| G6 — evaluación | Reproducir primero microcasos y después tareas de long-context; comparar no-memory, window-only y FWEM. | Reporte de calidad, reads, coste de escritura/lectura, memoria y límites con IC cuando proceda. |
| G7 — optimización | SIMD/GPU/backends sólo después de G5/G6. | Paridad con oracle y benchmark pareado; ningún resultado sintético se etiqueta como físico. |

Las gates se ejecutan secuencialmente; pueden abrirse ramas independientes para math, checkpoint y benchmark sólo cuando las interfaces estén congeladas. La convergencia se hace mediante PRs pequeños y CI exacto, no por merges ciegos.

## 8. Matriz de pruebas obligatoria

- Dimensiones cero, overflow de productos de dimensiones y tamaños de asignación.
- NaN/Inf en inputs, hidden states, parámetros y deltas; política fail-closed.
- RMSNorm con vectores pequeños y valores extremos; estabilidad de GELU/SwiGLU.
- W2=0 produce memoria residual identidad; estado vacío no inventa información episódica.
- Escritura repetida, chunks idénticos, chunks conflictivos y secuencias largas para observar interferencia.
- Lectura gate off/on, umbral y extremos; lecturas consecutivas 64/65 y totales 128/129.
- Memory token en espacio continuo, no redondeado al vocabulario.
- Reset/restore/clone y aislamiento entre tenants/sesiones.
- Checkpoint truncado, corrupto, versión desconocida, identidad de modelo incompatible y carga interrumpida.
- Differential contra el oráculo Python sólo mediante outputs/fixtures autorizados y legalmente revisados; no copiar su implementación.
- Exact lookup aleatorio y factual recall deben evaluarse por separado.

## 9. Métricas y protocolo

Separar métricas algorítmicas y de sistema:

- Calidad: exact match, F1/EM según benchmark, tasa de abstención, recuperación de hechos evictados, falsos recuerdos y sensibilidad a distractores.
- Acceso: reads por respuesta, lecturas consecutivas, gate activation rate, tokens/memory-token ratio.
- Escritura: latencia/chunk, tokens/s de ingestión, bytes de estado, operaciones de FWP y escalado con n.
- Decode: latencia/token con memoria vacía y no vacía, p50/p95 y overhead del gate.
- Memoria: parámetros, bytes por sesión, pico residente, tamaño checkpoint y coste de carga.
- Calidad de memoria: interferencia entre escrituras, olvido de datos antiguos, contaminación entre usuarios y retención tras reset/restart.

Baselines mínimos: ventana reciente sola; ventana + FWEM sin reads; FWEM con gate entrenada; políticas fijas de lectura (sólo ablation); y, cuando el presupuesto lo permita, full-context oracle. Mantener el mismo modelo, prompts, seeds, token budget y protocolo.

## 10. Relación con SGF-RS, CoRE y APP

No fusionar sus responsabilidades:

- **FWEM:** memoria episódica neuronal de capacidad acotada; contenido comprimido y potencialmente con pérdida.
- **SGF-RS:** políticas y observación de memoria semántica y de identidad lógica; no debe almacenar los fast weights como si fueran KV.
- **CoRE:** ubicación/replicación de bloques KV exactos entre instancias; no identifica ni replica embeddings neuronales de FWEM salvo que se diseñe un namespace y contrato aparte.
- **APP:** política de retención/evicción de prefijos y sesiones; puede aportar señales sobre cuándo un estado FWEM de sesión deja de ser útil, pero no puede alterar matrices de memoria mientras haya inferencia activa.

La interfaz futura debe exponer eventos de sesión/chunk y estado lógico, nunca transferir tensores KV a FWEM ni declarar equivalencia entre memoria neuronal y KV exacta.

## 11. Riesgos y decisiones pendientes

1. **Entrenamiento:** los pesos del writer/reader/gate son específicos de modelo/arquitectura. La disponibilidad de checkpoint no elimina la necesidad de validar compatibilidad; entrenar desde cero requiere datos, GPU y protocolo separado.
2. **Coste FWP:** la atención completa sobre 10,240 embeddings puede dominar la escritura. CPU reference es oráculo de corrección, no promesa de rendimiento.
3. **Hidden-state API:** engines pueden no exponer hidden states ni embeddings continuos en puntos de inserción adecuados.
4. **Compatibilidad:** Qwen3.5-4B del paper no equivale automáticamente a Qwen4, TensorFold family variants o Qwen3-0.6B.
5. **Interferencia:** memoria fija no implica retención perfecta; evaluar olvido, colisión semántica y aislamiento.
6. **Privacidad:** estado FWEM puede codificar datos personales. Cifrado, borrado verificable, separación de tenants y política de retención son gates antes de uso real.
7. **Licencias:** revisión de código AGPL, pesos MIT y datos/benchmarks CC-BY o sus términos específicos antes de redistribución.

Decisiones propuestas para la primera fase: proyecto separado fwem-rs; referencia CPU pequeña/determinista; sin unsafe; sin dependencias de engines; sin entrenamiento de pesos ni GPU hasta completar G0–G4; AGPL-3.0-only con atribución al paper.

## 12. Estado de evidencia

- **REVIEWED:** paper arXiv v1 y README/repositorio de autores.
- **REVIEWED:** documentación de integración SGF-RS y estado de los tres motores a la fecha indicada en cada informe.
- **NOT IMPLEMENTED:** fwem-rs.
- **NOT TRAINED:** writer, reader y gate.
- **NOT REPRODUCED:** resultados del paper.
- **NOT MEASURED:** rendimiento en MSI, GPU, TensorFold, Strata o LLM.asm.
- **NOT INTEGRATED:** ningún engine.

## Referencias

1. Yuan, S.; Wang, H.; Benti, K. *Fast Weight External Memory*, arXiv:2612.27029, 2026-12-16. https://arxiv.org/abs/2612.27029
2. Repositorio de autores: https://github.com/sdkyuanpanda/FWEM
3. Pesos de autores: https://huggingface.co/sdkyuan/FWEM-Qwen3.5-4B-v1
4. SGF-RS: https://github.com/robertosantosx2/sgf-rs
5. LEONES HDAE directive: https://github.com/robertosantosx2/LEONES/blob/main/docs/engineering/HDAE-DIRECTIVE.md
6. Beautiful Rust: https://github.com/morganlinton/BeautifulRust

---
Este documento es un plan de investigación/ingeniería. No es una afirmación de reproducción del paper, implementación funcional, compatibilidad de runtime ni mejora de rendimiento.
