# LEONES — Auditoría comparativa del ecosistema PHOTON y arquitecturas relacionadas

**Fecha:** 2026-12-08 (actualizado 2026-12-08 con actividad X + inventario ampliado + hilos X)  
**Estado:** investigación documental comparativa; no equivale a validación de ejecución ni a aceptación de integración.  
**Ámbito:** quince repositorios clonados en `~/LEONES/` (diez iniciales + cinco incorporados el 2026-12-08), más PHOTON-JP como reproducción/model card externa y una mención sin repo público verificado.  
**Método:** GitHub-first, siguiendo HDAE de LEONES.  
**Pregunta:** qué hace cada proyecto, qué fortalezas/debilidades/oportunidades/amenazas presenta y qué activos concretos merece la pena aprovechar en Strata, TensorFold/LoopCD-Cortheon, LLM.asm y el laboratorio de investigación LEONES.

---

## 1. Resumen ejecutivo

Los proyectos no son implementaciones intercambiables de PHOTON. Cubren capas diferentes:

- **Motores y runtimes de inferencia:** Lux, PHOTON Rebuilt, openphoton, photon2.
- **Implementaciones de referencia y validación de PHOTON:** photon-experiment y verify-photon.
- **Conversión y destilación de modelos:** openphoton, OpenPHOTON; PHOTON Rebuilt aporta empaquetado GGUF.
- **Compresión KV para pesos congelados:** Lux, photon-plugin, Photon-unofficial, photon2.
- **Arquitectura Transformer recurrente no equivalente a PHOTON:** Recurloop.
- **Kernels de atención Metal/MLX:** mlx-photon.
- **Compresión de contexto para modelos de decisión:** qwen4-photon-decision.
- **Menciones comunitarias sin repositorio público verificado:** photon-nova.

**Conclusión:** no seleccionar un único ganador. Construir un mapa de componentes y contratos, preservar la separación entre arquitectura, compresión KV, conversión, runtime y kernels, y validar cualquier combinación con un protocolo común de calidad, memoria física y rendimiento.

### Decisiones preliminares

1. **Lux** es la fuente más amplia de ideas para gestión de KV, recuperación dinámica, prefetch y optimización de inferencia.
2. **photon-plugin** es una referencia enfocada en compresión piramidal, adaptadores y restauración selectiva con pesos base congelados.
3. **verify-photon + photon-experiment** deben formar el núcleo metodológico de validación PHOTON.
4. **openphoton** destaca como implementación modular Rust, conversor y servidor OpenAI-compatible.
5. **Photon-unofficial** merece auditoría de código prioritaria por sus técnicas de TurboQuant, sidecar y speculative decoding, pero sus métricas extraordinarias no deben aceptarse sin reproducirlas.
6. **Recurloop** es una línea arquitectónica independiente para investigar recurrencia; Parallel KV no implica reducción automática de memoria.
7. **PHOTON Rebuilt** aporta un flujo GGUF → bundle `.photon` y runtime Shino que merece estudiarse por separado.
8. **OpenPHOTON** es útil como laboratorio de conversión y destilación, no como modelo listo para producción.
9. **mlx-photon** aporta kernels y metodología de verificación, pero su código Metal no es directamente portable a CUDA/NASM.
10. **photon2** (IPC-PHOTON) es una implementación clean-room Apache-2.0 muy prometedora de caché jerárquica + restauración exacta k8v4 desde NVMe; prioritaria para evaluación.
11. **qwen4-photon-decision** aporta un caso de uso concreto (modelos de decisión / yes-no sobre reglas largas) con compresión de contexto a 384 slots.

---

## 2. Alcance, método y límites de evidencia

### 2.1 Qué se hizo

- Se confirmó la clonación de los diez repositorios en el entorno local LEONES.
- Se revisaron los README de los diez proyectos y documentación seleccionada.
- Se incorporaron photon2 y qwen4-photon-decision (repos públicos) y se documentó la mención de photon-nova.
- Se separaron las afirmaciones de los autores de las conclusiones de esta auditoría.

### 2.2 Qué no se hizo

- No se ejecutó código, compilación, entrenamiento, inferencia ni benchmark de ninguno de los proyectos.
- No se reprodujeron las cifras publicadas ni se midió consumo físico de VRAM/RAM, ancho de banda, TTFT o tokens/s.
- No se ha aprobado ni implementado integración en Strata, TensorFold, LoopCD/Cortheon o LLM.asm.

Por tanto, este documento es **REVIEWED — documental**, no **TESTED**, **MEASURED** ni **ACCEPTED**.

### 2.3 Reglas de interpretación

- Reducción de slots KV no equivale a reducción de memoria total del proceso.
- Contexto indexado, contexto recuperable, estado comprimido, tokens activos y KV residente son magnitudes diferentes.
- Tokens/s con speculative decoding, aceptación de propuestas, reutilización de prefijos o cachés no son comparables directamente con decode autoregresivo convencional.
- Un smoke test de arranque/generación no demuestra calidad, rendimiento ni escalabilidad.
- Compatibilidad declarada con una arquitectura/modelo no equivale a ejecución validada con pesos reales.
- Una implementación fiel a una arquitectura no reproduce automáticamente los resultados del paper original.

---

## 3. Inventario de repositorios y evidencia local

### 3.1 Repositorios originales (clonados)

| Proyecto | Repositorio | Directorio local | HEAD verificado |
|---|---|---|---|
| Lux | [Altena-Works/Lux](https://github.com/Altena-Works/Lux) | `~/LEONES/Lux` | `797e992c29d85b9091c99a7fd56deac0d1c3a99e` |
| PHOTON Rebuilt | [kiyo2010/Fujitsu-Kozuchi-PHOTON-Rebuilt-Ver](https://github.com/kiyo2010/Fujitsu-Kozuchi-PHOTON-Rebuilt-Ver) | `~/LEONES/Fujitsu-Kozuchi-PHOTON-Rebuilt-Ver` | `8fa8263bdae02f34e769a116f3dbd8101c2b895d` |
| Recurloop | [zgcagi/Recurloop](https://github.com/zgcagi/Recurloop) | `~/LEONES/Recurloop` | `7eeb4d84aa5f359cdac17a3511446d0c3871f0d0` |
| photon-experiment | [Chiytako/photon-experiment](https://github.com/Chiytako/photon-experiment) | `~/LEONES/photon-experiment` | `971d080ac8f8fd6ec1ce27a79db28644a7e3e889` |
| verify-photon | [arumada-5u/verify-photon](https://github.com/arumada-5u/verify-photon) | `~/LEONES/verify-photon` | `fdcd225a98d04b58d7f2802f790c1b44d7c84417` |
| openphoton | [miolini/openphoton](https://github.com/miolini/openphoton) | `~/LEONES/openphoton` | `b55bc05053ff037d3eae54e4b7e40b06d7da21a4` |
| photon-plugin | [kmizu/photon-plugin](https://github.com/kmizu/photon-plugin) | `~/LEONES/photon-plugin` | `e08d8d662fcbfe2752f26154cdc09b44b7290135` |
| OpenPHOTON | [nj-1015/OpenPHOTON](https://github.com/nj-1015/OpenPHOTON) | `~/LEONES/OpenPHOTON` | `30dd1651ff537374c841f1f5f6f902061d14d91c` |
| Photon-unofficial | [adybag14-cyber/Photon-unofficial](https://github.com/adybag14-cyber/Photon-unofficial) | `~/LEONES/Photon-unofficial` | `b7926bfeb0c20c4c5b85d5275c38f97252fd7039` |
| mlx-photon | [davedx/mlx-photon](https://github.com/davedx/mlx-photon) | `~/LEONES/mlx-photon` | `4b01f2379e62a96f8c690c4f7a715ce82438e623` |

### 3.2 Proyectos comunitarios con repositorio público (detectados 2026-12-08)

| Proyecto | Repositorio | Notas / Utilidad |
|---|---|---|
| **photon2** (IPC-PHOTON v1) | [wrong-nebula/photon2](https://github.com/wrong-nebula/photon2) | Clean-room Apache-2.0. Motor de caché implícito PHOTON: 4-zone prefix compiler, 3-tier radix k8v4 NVMe cache, PyTorch hooks, C11 kernels, restauración exacta bajo demanda. Muy alineado con la línea de pesos congelados + recuperación dinámica. Prioritario para evaluación. |
| **qwen4-photon-decision** | [urawazakun/qwen4-photon-decision](https://github.com/urawazakun/qwen4-photon-decision) | ContextChunker de 384 slots guiado por query para modelos de decisión (Qwen4-based). Compresión de reglas largas + sidecar. MIT. Caso de uso concreto (yes/no sobre documentos de reglas). Independiente, no afiliado a Fujitsu. |

### 3.3 Menciones comunitarias sin repositorio público verificado

| Proyecto | Fuente | Notas |
|---|---|---|
| **photon-nova** | X post de @QWEASDQWEA45925 (2026-12-08) | Descripción: reproducción experimental que fusiona un convertidor con aprendizaje + parte del motor de Shino (PHOTON Rebuilt). Afirma ser más ligero, mejor en long-context y más natural. **No oficial, sin relación con Fujitsu.** Tras búsqueda exhaustiva en GitHub, X y web (nombres photon-nova / photonnova / photon_nova + PHOTON), **no se ha localizado ningún repositorio público**. Se mantiene únicamente como mención a seguir. |

**Trazabilidad:** los commits de la tabla 3.1 son evidencia del estado local reportado al clonar el 2026-12-08. Los de 3.2 se añadieron a partir de actividad pública en X y GitHub el mismo día. La entrada 3.3 documenta una mención sin código público disponible.

---

## 4. Matriz funcional (extracto ampliado)

Se mantiene la matriz original de los 10 proyectos. Añadidos breves:

| Proyecto | Arquitectura / función central | Entrenamiento | Conversión | Inferencia | KV / contexto | Verificación |
|---|---|---|---|---|---|---|
| photon2 | IPC-PHOTON: caché jerárquica + restauración exacta k8v4 desde NVMe | No (pesos congelados) | No | Hooks PyTorch + C11 + gateway | Nativo: 3-tier radix, fork-on-query, layer-selective | Tests extensos (52+), benchmarks needle, KL, Zero-Breaker |
| qwen4-photon-decision | ContextChunker 384-slot query-guided para Decision Model | Sidecar ligero | No | C++ harness + GGUF | Compresión de contexto a 384 slots | Benchmarks gold/KL/FN-FP en tareas de decisión |
| photon-nova | Reproducción experimental (learning converter + Shino engine) | Parcial (convertidor) | Sí | Experimental | Long-context orientado | Solo declaración en X; **sin repo público** |

---

## 14. Actividad comunitaria reciente en X (dic 2026) y perfiles activos

- **photon2** y **qwen4-photon-decision** fueron agregados al inventario oficial el 2026-12-08.
- **photon-nova**: mención de @QWEASDQWEA45925. Tras búsqueda, **no existe repositorio público** conocido. Se documenta como mención pendiente.

**Nota metodológica:** las cifras de velocidad y “needle accuracy” de los hilos de X y de los nuevos repos son declaraciones de los autores bajo hardware específico. No se han reproducido aquí. El patrón más relevante para LEONES sigue siendo la **línea de pesos congelados + adaptadores ligeros de compresión KV** y las implementaciones clean-room con restauración exacta (photon2).

---

## 13. Estado HDAE del documento

- **REVIEWED:** revisión documental comparativa realizada + ampliación de inventario.
- **CLONED:** los diez repositorios originales clonados.
- **TESTED:** no ejecutado.
- **MEASURED:** no medido en hardware LEONES.
- **LICENSE-CLEARED:** no; cribado inicial, quedan comprobaciones (especialmente photon2 Apache-2.0 vs licencias Noncommercial de otros).
- **INTEGRATION-ACCEPTED:** no.
- **Siguiente checkpoint:** Fase 1 ampliada — auditoría profunda de Lux, photon-plugin, Photon-unofficial y **photon2**.

---

## 16. Hilos relevantes de X (comunidad, reimplementaciones e investigación) — 2026-12-08

Selección de hilos sustantivos sobre PHOTON (Fujitsu), reimplementaciones, discusiones de licencia e investigación comunitaria. Se priorizan análisis técnicos y debates de legitimidad sobre meros anuncios.

### 16.1 Análisis de limitaciones de las reimplementaciones personales

**URL:** https://x.com/rS_alonewolf/status/2130301877241954329

Hilo de @rS_alonewolf que analiza por qué las reimplementaciones personales de PHOTON enfrentan dificultades estructurales. El problema principal no es la implementación del código, sino el coste computacional del entrenamiento.

- El paper original preentrena modelos de 600M–1.2B con 8× H200 y ~134.2 mil millones de tokens. Incluso a 10k tokens/s en un PC personal tomaría ~155 días.
- En el paper, el PPL de PHOTON era peor que el baseline Transformer (23.79 vs 19.68 en 1.2B).
- OpenPHOTON (conversión de Qwen3-0.6B) logra 1/16 de KV cache pero el PPL empeora ~7×; el propio autor lo llama concepto de prueba.
- Fujitsu reporta conversiones de modelos grandes (Laguna S 2.1 → 11.4×, Inkling 2 Small 594B → 9.3×) manteniendo precisión. La diferencia real parece estar en el know-how de conversión no publicado y en los recursos de cómputo.
- Conclusión: el reto de los investigadores independientes es conseguir rendimiento sin grandes recursos de entrenamiento. Incluye enlaces al paper, OpenPHOTON y el anuncio oficial. Respuesta de @johndpope enlaza photon2, qwen4-photon-decision y PHOTON Rebuilt.

### 16.2 Defensa ética y de licencia de las reimplementaciones

**URL:** https://x.com/kusurichan_/status/2130261681356124426

Hilo de @kusurichan_ defendiendo la reimplementación de Shino (PHOTON Rebuilt). Argumenta que:

- Al desconocerse si Fujitsu ya tiene patente o solicitud en curso, publicar bajo licencia no comercial / investigación es la decisión correcta (no Apache-2.0).
- Criticar la publicación de un modelo es absurdo: verificar y reproducir métodos de un paper es práctica normal y ética de investigación.
- Genera debate: @urawazakun sugiere que si mucha gente hace versiones, Fujitsu acabará diciendo “no sé qué es esto… da miedo…”, y que es más divertido participar activamente.
- Otro usuario aclara que la licencia del código propio es independiente de posibles patentes de Fujitsu.

Es uno de los hilos con más engagement sobre la legitimidad de las reproducciones.

### 16.3 Reimplementación propia estilo PHOTON con pesos congelados (Inkling-2-Small 594B)

**URL principal:** https://x.com/yu_ichi_suzuki/status/2129932068402741601  
**Detalle técnico:** https://x.com/yu_ichi_suzuki/status/2129932244630520271

Hilo técnico de @yu_ichi_suzuki. Describe una implementación propia de estilo PHOTON sobre Inkling-2-Small (594B MoE) en un cluster de 4 máquinas DGX-Spark-compatibles.

Enfoque clave:
- No reentrena el modelo. Congela completamente los pesos del 594B.
- Añade adaptadores ligeros de compresión KV solo en las 8 capas de atención de largo alcance (las otras 40 son locales/ventana).
- Usa destilación del propio modelo como profesor para entrenar los compresores (8 tokens → 1 slot).
- Define tres invariantes estrictas: ancla de prefijo fija, zona de cero degradación hasta 9.216 tokens, y compresión 8:1 solo más allá.
- Pipeline de 4 etapas 100 % en GPU (routing de resúmenes, Top-K, restauración asíncrona desde NVMe, atención mixta).
- Resultados medidos: 1M tokens × 3 paralelos caben en 128 GB × 4; caché de conversación muy pequeña; recuperación de needles 5/5 en 32K–256K; latencia de segundo acceso muy baja.

Uno de los reportes más técnicos y honestos de una reimplementación real en hardware de alto nivel.

### 16.4 Actualización de licencia de PHOTON Rebuilt (Shino)

**URL:** https://x.com/Naritaasah1/status/2130279250465055023

Shino (@Naritaasah1), autor de PHOTON Rebuilt, anuncia la actualización de la licencia a la versión 1.3. Añade explícitamente que los derechos de autor de las contribuciones de terceros pertenecen a los contribuidores. Respuesta directa a las preocupaciones de licencia que circulaban en la comunidad.

### 16.5 Observación sobre la proliferación de reimplementaciones

**URL:** https://x.com/visionaidev/status/2130236818214019536

Observación breve de que ver tantas reimplementaciones personales de PHOTON demuestra hasta qué punto se ha democratizado (y “abaratado”) la tecnología de la información.

### 16.6 Hilos adicionales contextuales

| URL | Autor | Resumen breve |
|-----|-------|---------------|
| https://x.com/QWEASDQWEA45925/status/2130224414591795246 | @QWEASDQWEA45925 | Anuncia su experimento “photon-nova” (fusión de convertidor con aprendizaje + parte del motor de Shino). Sin repo público. |
| https://x.com/hazingvoid01/status/2130297622380581014 | @hazingvoid01 | Aclara la licencia del paper (CC BY-NC-ND 4.0) y que Fujitsu podría pedir que se retire una reproducción no comercial. |
| https://x.com/Naoki_Kouda/status/2130310688287637992 | @Naoki_Kouda | Elogio de la filosofía de diseño de PHOTON (reducción de KV y cómputo sin destilación). |

**Nota metodológica:** La conversación más activa se concentra en la comunidad japonesa (especialmente alrededor de Shino / PHOTON Rebuilt, kusurichan, rS_alonewolf y yu_ichi_suzuki). Hay relativamente poco debate técnico profundo en inglés todavía, más allá de los anuncios de medios. Las cifras y resultados citados en estos hilos son declaraciones de los autores bajo hardware específico y no han sido reproducidos en el entorno LEONES.


## 17. Strata — PHOTON v3 post-L2 prefill compression (rama `feat/add-photon-support`)

**Fuente primaria:** [`docs/PHOTON.md`]( https://github.com/rcmorano/Strata/blob/feat/add-photon-support/docs/PHOTON.md ) en [rcmorano/Strata](https://github.com/rcmorano/Strata), rama `feat/add-photon-support`. Esta línea es distinta de las propuestas PHOTON-Hopfield de decode/KV: implementa compresión del prefill después de Layer 2 para acelerar prompts largos. La documentación describe una ruta opt-in, sin modificar los pesos base, activada mediante `--photon <path.hfp>`.

### 17.1 Contrato y alcance

- Requiere un sidecar/adapter pre-destilado `.hfp`; Strata no genera el adapter. PHOTON v3 usa magic `HFP5` (versión 2 en el encabezado descrito) y v2 `HFP4` (versión 1). El ejemplo publicado es `photon_qwen4_adapter_v3.hfp` (~112 MiB) para geometría q4_lite de Qwen4-35B-A3B.
- El loader valida dimensiones y geometría (hidden size 2048, 4 streams, compresión 8×, chunk gate 256, refine 512, skip output 1152, 30 capas GDN y 10 QSA). No debe tratarse como adapter genérico para otros modelos.
- La ruta solo se activa cuando el prefill contiene al menos 8192 tokens frescos no cacheados. En serve, los turnos incrementales pequeños suelen permanecer en el camino stock; el beneficio se concentra en el primer prefill grande y prompts one-shot de RAG, resumen o QA de archivos extensos.
- Mientras PHOTON está armado, la documentación limita la ruta a una sola GPU y exige el camino de prefill no dividido (sin layer split). Convive con el drafter habitual (MTP/dflash2) y la configuración KV normal.

### 17.2 Distribución exacta del prompt

1. **Ancla inicial exacta:** primeros 512 tokens, para conservar BOS/attention sinks.
2. **Tramo central comprimido 8×:** ventanas alineadas a múltiplos de 8; L0–L2 exactas, chunker C=8 y barrido coarse de GDN/QSA desde la capa 3.
3. **Cola exacta:** últimos al menos 1024 tokens ejecutados por el camino stock, manteniendo taps del drafter y absorbiendo el resto de alineación.

La documentación advierte que no se debe comprimir el ancla: elimina los sinks que necesita la primera ventana de decode. También exige aplicar normalización L2 a las claves del coarse GDN tras la convolución y antes de `v_scale`; omitirla puede hacer divergir la recurrencia y producir logits no finitos (#879). Tras ambas correcciones, el autor informa paridad token a token en prompts cortos y el error de compresión habitual en prompts largos.

### 17.3 Rendimiento publicado y límites

En una tarjeta de clase V100, pack q4_lite GSQ-IQ3_XXS y prefill frío, la tabla del autor informa aproximadamente: 2K tokens 1750 stock / 1790 PHOTON; 4K 2320 / 1850; 9K 2850 / 4000; 32K 3050 / 7065. El punto de cruce se sitúa alrededor de 6–8K, coherente con el umbral fijo de 8192. Son cifras upstream no reproducidas por LEONES y no deben extrapolarse a RTX 3050 ni a otros modelos/backends. No bajar el umbral para prompts cortos: el overhead fijo puede hacerlos más lentos. Un resultado sospechosamente rápido exige comprobar que no haya logits no finitos o colapso del routing MoE.

### 17.4 Relevancia para LEONES / Strata

- **Activo aprovechable:** diseño de prefill híbrido con ancla y cola exactas, compresión por ventanas del tramo intermedio y gate por número de tokens frescos. Es una línea de aceleración de prefill, no una política general de offload RAM/VRAM/SSD ni un gestor de expertos.
- **Separar mecanismos:** este PHOTON post-L2 no es el mismo mecanismo que PHOTON-Hopfield/QSA residual de decode o GQA-shared Hopfield KV/offload descritos en PR #8511 y #8510. Comparten nombre y opt-in, pero actúan en fases diferentes.
- **Dependencias:** el adapter pre-destilado y su geometría específica son requisito. Sin un `.hfp` compatible, activar el flag no aporta compresión.
- **Gate antes de integrar:** identificar commit exacto y estado de la rama/PR; verificar compatibilidad del modelo y adapter; ejecutar pruebas de paridad token a token en prompts cortos, calidad/needle en largos, finite checks, TTFT/prefill y memoria física; probar umbral y fallback stock. Mantener el camino normal intacto.
- **Estado HDAE LEONES:** **UPSTREAM-DOCUMENTED / NOT TESTED / NOT MEASURED / NOT INTEGRATION-ACCEPTED**. No se afirma que la rama esté fusionada ni que la función se haya ejecutado en el hardware LEONES.

**Decisión:** añadir Strata PHOTON v3 post-L2 como candidato de investigación específico para acelerar prefill largo de Qwen4-35B-A3B/q4_lite. No incorporarlo todavía como solución general de KV, offload o gestión de expertos, y no trasladar sus cifras a nuestro hardware sin reproducción.
