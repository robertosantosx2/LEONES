# LEONES — Auditoría comparativa del ecosistema PHOTON y arquitecturas relacionadas

**Fecha:** 2026-12-08 (actualizado 2026-12-08 con actividad X + inventario ampliado)  
**Estado:** investigación documental comparativa; no equivale a validación de ejecución ni a aceptación de integración.  
**Ámbito:** diez repositorios clonados en `~/LEONES/` + dos proyectos comunitarios con repo público + una mención sin repo.  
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

## 15. Auditoría de completitud: iniciativas, DAFO y activos aprovechables

Esta sección consolida las iniciativas identificadas en el trabajo de esta conversación. Distingue entre repositorios inspeccionados, proyectos comunitarios con código público y menciones sin código localizable. No convierte las afirmaciones de terceros en resultados reproducidos.

### 15.1 Registro maestro de iniciativas

| Iniciativa | Tipo / estado en esta auditoría | Función principal | Tratamiento recomendado |
|---|---|---|---|
| Lux | Repositorio clonado; revisión documental | Runtime e investigación de gestión/compresión KV | Extraer ideas de paginación, recuperación dinámica y prefetch; revisar licencia antes de reutilizar código |
| PHOTON Rebuilt | Repositorio clonado; revisión documental | Conversión GGUF a bundle PHOTON y runtime Shino | Evaluar conversor y empaquetado con modelos de prueba; no asumir calidad por smoke test |
| Recurloop | Repositorio clonado; revisión documental | Transformer recurrente con core compartido y feedback de estado | Mantener como línea de investigación arquitectónica separada |
| photon-experiment | Repositorio clonado; revisión documental | Implementación de referencia PHOTON | Usar para estudiar fidelidad conceptual y casos de prueba |
| verify-photon | Repositorio clonado; revisión documental | Harness de evaluación, baselines y medición | Adoptar como base de protocolo común, ampliando pruebas de memoria física y calidad |
| openphoton | Repositorio clonado; revisión documental | Framework Rust, conversión, entrenamiento e inferencia | Estudiar modularidad, interfaces y servidor OpenAI-compatible |
| photon-plugin | Repositorio clonado; revisión documental | Compresión piramidal y restauración selectiva con pesos congelados | Priorizar estudio de adaptadores, recuperación y recompute |
| OpenPHOTON | Repositorio clonado; revisión documental | Conversión y destilación experimental | Conservar como referencia de experimentación; no tratar sus checkpoints como producción |
| Photon-unofficial | Repositorio clonado; revisión documental | TurboQuant/Triton, sidecar KV y speculative decoding | Auditoría de código y reproducción independiente antes de considerar cifras o técnicas listas |
| mlx-photon | Repositorio clonado; revisión documental | Kernels de atención Metal/MLX y verificación numérica | Reutilizar metodología de pruebas; portar conceptos, no asumir portabilidad del código Metal |
| photon2 / IPC-PHOTON | Proyecto comunitario público; no forma parte de los diez clones | Caché jerárquica y restauración exacta k8v4 desde NVMe | Prioridad alta para evaluación aislada; confirmar requisitos, semántica y coste físico de la caché |
| qwen4-photon-decision | Proyecto comunitario público; no forma parte de los diez clones | Compresión de contexto query-guided para tareas de decisión | Evaluar como caso de uso acotado; no generalizar a chat, generación larga o razonamiento abierto |
| photon-nova | Mención comunitaria; sin repositorio público verificado | Se describe como conversor con aprendizaje combinado con parte del motor Shino | Mantener en vigilancia; no clonar, integrar ni atribuir capacidades no verificadas |

### 15.2 DAFO individual consolidado

#### Lux
- **Fortalezas:** amplitud de técnicas de gestión KV; recuperación dinámica, prefetch y optimizaciones que permiten estudiar el ciclo de vida de la caché.
- **Debilidades:** complejidad y riesgo de acoplamiento; las mejoras de rendimiento y calidad declaradas no están reproducidas en el entorno LEONES.
- **Oportunidades:** extraer contratos de paginación, selección y recuperación para experimentos independientes; comparar con photon-plugin y photon2.
- **Amenazas:** licencia Noncommercial No-Fee 1.2 declarada; riesgo de incorporar restricciones incompatibles con distribución comercial; posible degradación de calidad por recuperación incompleta.

#### PHOTON Rebuilt
- **Fortalezas:** flujo GGUF a bundle .photon, conservación byte a byte de pesos originales y runtime Shino; facilita estudiar conversión y empaquetado.
- **Debilidades:** conversión no garantizada para todos los modelos; smoke test no equivale a benchmark ni valida calidad en documentos largos.
- **Oportunidades:** construir una batería de compatibilidad de modelos y comparar el bundle con GGUF original en paridad de logits y tareas.
- **Amenazas:** licencia Noncommercial No-Fee 1.2 declarada; divergencias entre configuración, conversión y runtime pueden producir resultados engañosos.

#### Recurloop
- **Fortalezas:** arquitectura recurrente explícita con core compartido y realimentación de estado; línea distinta de la compresión KV convencional.
- **Debilidades:** checkpoints pequeños frente a los modelos objetivo; Parallel KV mantiene cachés por pasada y no implica por sí mismo menos memoria.
- **Oportunidades:** investigar recurrencia, coste por pasada y persistencia de estado; contrastar con LoopCD/Cortheon sin confundir mecanismos.
- **Amenazas:** riesgo de comparar métricas no equivalentes con Transformers estándar; licencia no confirmada en el cribado actual.

#### photon-experiment
- **Fortalezas:** implementación de referencia útil para entender el algoritmo y detectar desviaciones conceptuales; v2 corrige aspectos de v1.
- **Debilidades:** escala experimental reducida; no reproduce el régimen de entrenamiento de cientos de millones/miles de millones de tokens del trabajo de referencia.
- **Oportunidades:** convertirlo en implementación de referencia para tests pequeños, reproducibles y deterministas.
- **Amenazas:** extrapolar resultados de modelos pequeños a escalas mayores; confundir fidelidad de implementación con reproducción de resultados publicados.

#### verify-photon
- **Fortalezas:** harness compatible con Transformers, baselines y métricas de evaluación; permite normalizar comparaciones.
- **Debilidades:** no ha reproducido el entrenamiento completo ni las métricas headline del paper; la cobertura de memoria física y escenarios reales requiere ampliación.
- **Oportunidades:** convertirlo en protocolo común de LEONES para calidad, KL, needle, latencia, memoria residente y recuperación.
- **Amenazas:** resultados sensibles a datasets, prompts, semillas y configuración; riesgo de convertir una suite parcial en sello de validez global.

#### openphoton
- **Fortalezas:** diseño modular Rust; integra autograd, conversión, runtime, CLI y servidor OpenAI-compatible; licencia BSD-4-Clause declarada.
- **Debilidades:** amplitud funcional aumenta la superficie de mantenimiento; claims de rendimiento/compatibilidad Metal no están reproducidos en MSI.
- **Oportunidades:** estudiar límites modulares, contratos de conversión y API de serving; comparar arquitectura con Strata y TensorFold.
- **Amenazas:** licencia BSD-4-Clause exige revisar sus condiciones; divergencia entre backend declarado y hardware disponible; riesgo de integrar demasiado pronto un stack completo.

#### photon-plugin
- **Fortalezas:** compresión piramidal, adaptadores externos con pesos congelados, restauración selectiva, recompute y soporte multi-turn; licencia MIT declarada.
- **Debilidades:** overhead en prompts cortos; recuperación dispersa puede perjudicar síntesis global y coherencia si faltan fragmentos relevantes.
- **Oportunidades:** prototipar compresión/restauración como módulo desacoplado y medir calidad frente a KV completa.
- **Amenazas:** degradación silenciosa por selección incorrecta; coste de reconstrucción y latencia puede anular el ahorro de memoria.

#### OpenPHOTON
- **Fortalezas:** PoC de cirugía de capas y destilación por etapas; útil para estudiar conversión estructural de modelos.
- **Debilidades:** calidad RecGen insuficiente y checkpoint experimental; no es un modelo listo para producción.
- **Oportunidades:** extraer scripts, metodología y métricas para experimentos controlados de destilación.
- **Amenazas:** pérdida de capacidades al reducir/cambiar capas; licencia MIT no elimina la necesidad de respetar licencias y procedencia de los pesos base.

#### Photon-unofficial
- **Fortalezas:** reúne ideas de TurboQuant/Triton, sidecar KV, speculative decoding y verificación de logits; licencia Apache-2.0 declarada.
- **Debilidades:** cifras extraordinarias requieren auditoría física; 504 tok/s es un pico de una tarea con speculative cascade, no decode normal; media reportada de cinco tareas ronda 290 tok/s y no debe compararse sin normalizar.
- **Oportunidades:** auditar kernels y protocolo de speculative decoding; contrastar tráfico real, ancho de banda efectivo y roofline.
- **Amenazas:** claims de marketing o benchmarks no reproducibles; confusión entre superar ancho de banda efectivo de una baseline FP16 y superar el límite físico del hardware.

#### mlx-photon
- **Fortalezas:** FlashAttention-2 en Metal/MLX, forward/backward, packed varlen y verificación FP64/diferencias finitas/Z3.
- **Debilidades:** no es runtime ni compresor KV; código Metal no es portable directamente a CUDA o NASM.
- **Oportunidades:** reutilizar patrones algorítmicos y, sobre todo, metodología de verificación numérica para kernels propios.
- **Amenazas:** coste alto de portar y mantener kernels específicos; riesgo de asumir equivalencia numérica entre backends sin tests.

#### photon2 / IPC-PHOTON
- **Fortalezas:** diseño clean-room, caché jerárquica de tres niveles, radix k8v4, NVMe y restauración exacta bajo demanda; licencia Apache-2.0 declarada.
- **Debilidades:** no se ha clonado ni ejecutado en el conjunto local de diez repos; hooks PyTorch/C11 y almacenamiento NVMe introducen requisitos y rutas de fallo.
- **Oportunidades:** evaluación prioritaria como referencia de caché persistente y recuperación exacta para pesos congelados.
- **Amenazas:** confundir exactitud de restauración con mejora de calidad/rendimiento; dependencia del almacenamiento y de la política de caché; claims de benchmarks aún no reproducidos por LEONES.

#### qwen4-photon-decision
- **Fortalezas:** objetivo delimitado y medible: decisión yes/no sobre reglas largas con compresión query-guided a 384 slots; sidecar ligero.
- **Debilidades:** especialización a tareas de decisión; no demuestra compresión general para generación libre ni razonamiento abierto.
- **Oportunidades:** benchmark de clasificación/decisión con gold labels, FN/FP, KL y pruebas adversariales de reglas.
- **Amenazas:** falsos negativos por descartar reglas críticas; sobreajuste al formato/dataset; extrapolación indebida a asistentes conversacionales generales.

#### photon-nova
- **Fortalezas:** la idea descrita combina conversión con aprendizaje y componentes de Shino, una posible vía de investigación interesante.
- **Debilidades:** no hay repositorio público verificado ni código inspeccionable; las capacidades son únicamente declaraciones comunitarias.
- **Oportunidades:** seguimiento de publicación, búsqueda de artefactos y evaluación independiente si aparece código.
- **Amenazas:** homónimos, atribución errónea o proyecto abandonado; riesgo de incorporar claims no verificables al mapa técnico.

### 15.3 Matriz cruzada: función × DAFO × aprovechamiento

| Iniciativa | Función aprovechable | Fortaleza que habilita | Debilidad / amenaza que limita | Activo que merece extraerse | Destino prioritario |
|---|---|---|---|---|---|
| Lux | Gestión KV, paginación, prefetch y recuperación | Cobertura amplia del ciclo KV | Licencia no comercial y calidad no reproducida | Ideas, contratos y experimentos independientes; no copiar código sin revisión legal | Laboratorio LEONES; evaluación conceptual para Strata |
| PHOTON Rebuilt | Conversión y empaquetado GGUF/.photon | Flujo de conversión y runtime Shino | Conversión/calidad no garantizadas; licencia no comercial | Matriz de compatibilidad y pruebas de paridad | Strata / laboratorio PHOTON |
| Recurloop | Estado recurrente y core compartido | Arquitectura alternativa | Escala pequeña; KV por pasada | Diseño experimental de recurrencia y coste por paso | Investigación LoopCD/Cortheon, sin integración directa |
| photon-experiment | Implementación de referencia | Claridad conceptual | Escala insuficiente | Casos mínimos y pruebas de fidelidad | Laboratorio PHOTON |
| verify-photon | Evaluación y baselines | Protocolo reutilizable | Cobertura de reproducción parcial | Harness y métricas normalizadas | LEONES como validación transversal |
| openphoton | Runtime, conversión y API | Modularidad Rust y amplitud | Superficie de mantenimiento y licencia | Interfaces, separación de módulos y patrones de serving | Strata / TensorFold como referencia arquitectónica |
| photon-plugin | Compresión y restauración selectiva | Pesos congelados y adaptadores | Overhead y pérdida de contexto global | Algoritmo y contrato de sidecar, tras pruebas de calidad | Strata / TensorFold / LEONES |
| OpenPHOTON | Destilación y cirugía de capas | Flujo de experimentación | Calidad de checkpoint insuficiente | Scripts y diseño de experimentos | Laboratorio LEONES |
| Photon-unofficial | KV cuantizada y speculative decoding | Técnicas de kernels y decodificación | Métricas extraordinarias no reproducidas | Kernels/protocolos para auditoría aislada | LLM.asm como investigación, nunca port directo sin validación |
| mlx-photon | Atención y verificación numérica | Tests rigurosos y kernels optimizados | Metal no portable | Casos de prueba, invariantes y metodología numérica | LLM.asm / laboratorio de kernels |
| photon2 | Caché persistente y restauración exacta | Arquitectura jerárquica y clean-room | Aún no ejecutado localmente; dependencia NVMe | Diseño de caché y tests de restauración | Prioridad de evaluación LEONES; posible Strata |
| qwen4-photon-decision | Compresión para decisión sobre reglas | Tarea concreta con métricas claras | Especialización y riesgo de FN | Dataset/protocolo de decisión y ContextChunker como baseline | Strata / TensorFold como experimento acotado |
| photon-nova | Conversión aprendida + runtime (según mención) | Hipótesis de integración interesante | Sin código ni evidencia pública | Ninguno hasta que haya artefactos verificables | Vigilancia, sin integración |

### 15.4 Líneas de trabajo de LEONES relacionadas y relación con esta auditoría

Estas iniciativas son **destinos o líneas de integración**, no nuevos repositorios PHOTON ni resultados que deban atribuirse a los proyectos auditados:

1. **Strata / Inkling 2 Mini GSQ-RCO:** evaluar si las ideas de compresión/restauración selectiva y caché jerárquica pueden adaptarse a un modelo recurrente/MoE, manteniendo separadas KV residente, estado recurrente, memoria de expertos y contexto recuperable. No asumir que una técnica PHOTON es compatible con Inkling sin contrato y prueba específica.
2. **TensorFold + LoopCD/Cortheon:** estudiar sidecars y recuperación como complementos de serving, sin confundir compresión KV con recurrencia LoopCD ni con routing/verificación Cortheon. La compatibilidad real depende del backend y de la interfaz del runtime.
3. **LLM.asm / Qwen3 FAST_Q8:** aprovechar principalmente la metodología de verificación numérica de mlx-photon y los conceptos de cuantización/speculative decoding de Photon-unofficial. No sacrificar el batched prefill ni el camino AVX-VNNI de 256 bits ya medido; cualquier kernel nuevo necesita benchmark pareado y evidencia reproducible.
4. **Laboratorio LEONES:** adoptar verify-photon como inspiración para un protocolo común: calidad de tarea, KL/logits, needle/recall, latencia, TTFT, tokens/s, RAM/VRAM física, tráfico NVMe y coste de reconstrucción. Registrar modelo, cuantización, hardware, contexto, batch, número de pasadas y modo de decodificación en cada resultado.
5. **HDAE y gobernanza de evidencia:** conservar estados separados REVIEWED, CLONED, TESTED, MEASURED, LICENSE-CLEARED e INTEGRATION-ACCEPTED. Una revisión documental no autoriza integración ni reutilización de código.

### 15.5 Orden recomendado de evaluación

| Prioridad | Iniciativa | Próximo paso verificable | Criterio de avance |
|---|---|---|---|
| P0 | verify-photon + photon-experiment | Normalizar un conjunto pequeño de tests y baselines | Resultados repetibles, métricas y configuración publicadas |
| P0 | photon-plugin | Medir calidad/latencia/memoria con y sin compresión | Ahorro físico neto sin degradación inaceptable |
| P0 | photon2 | Inspección profunda de código y pruebas de restauración exacta | Restauración demostrada y coste NVMe/CPU medido |
| P1 | Lux | Mapear subsistemas KV y revisar licencia | Componentes aislables y ruta legal clara |
| P1 | Photon-unofficial | Auditar kernels y reproducir una prueba acotada | Roofline y benchmark comparables, sin claims ambiguos |
| P1 | openphoton | Evaluar modularidad y contratos de conversión/serving | Interfaz reutilizable sin arrastrar runtime completo |
| P2 | PHOTON Rebuilt | Prueba de conversión y paridad en un modelo compatible | Bundle reproducible y paridad documentada |
| P2 | Recurloop | Experimento de recurrencia frente a baseline Transformer | Comparación con memoria y calidad equivalentes |
| P2 | qwen4-photon-decision | Replicar benchmark de decisión con FN/FP | Ganancia demostrada en tarea delimitada |
| P3 | OpenPHOTON | Revisar scripts de destilación y checkpoints | Calidad superior al baseline en evaluación independiente |
| P3 | mlx-photon | Extraer tests/invariantes para kernels no Metal | Suite numérica portable y aprobada |
| Watch | photon-nova | Esperar repositorio, código o artefactos verificables | Inspección pública antes de cualquier adopción |

### 15.6 Cierre de completitud

Con esta ampliación quedan enumeradas las **13 iniciativas PHOTON relacionadas** identificadas en esta conversación: diez repositorios clonados, dos proyectos comunitarios con repositorio público y una mención sin repositorio verificado. Se incluyen sus funciones, DAFO individuales, matriz cruzada y relación con las líneas LEONES de Strata, TensorFold/LoopCD-Cortheon, LLM.asm y validación.

La inclusión en el inventario no significa que las trece iniciativas estén clonadas, ejecutadas, medidas, licenciadas para reutilización ni integradas. Los únicos diez clones son los de la tabla 3.1; photon2 y qwen4-photon-decision se registran como proyectos públicos externos y photon-nova permanece como mención no verificada.


## 16. Ampliación: proyectos japoneses, nuevos repositorios y auditoría de código (2026-12-08)

### 16.1 Estado de adquisición: no confundir repositorio público con clon local

Se han identificado cinco repositorios adicionales para incorporar al laboratorio:

| Proyecto | URL | Estado comprobable en esta actualización |
|---|---|---|
| IPC-PHOTON v1 | https://github.com/wrong-nebula/photon2 | Código y especificación revisados remotamente en GitHub; clon local no confirmado |
| PHOTON Decision Model | https://github.com/urawazakun/qwen4-photon-decision | README y `src/phase3_adaptive.cpp` revisados remotamente; clon local no confirmado |
| PHOTON-RepoRAG / photon-mlx | https://github.com/Kewton/photon-mlx | README, overview técnico e integración RAG revisados remotamente; clon local no confirmado |
| RelayKV | https://github.com/rinsakamo/relay-kv | README, estado actual y pipeline principal revisados remotamente; clon local no confirmado |
| kvq-bench | https://github.com/Minato-Hayakawa/KV-Cache-Quantization-Benchmark | README y microbenchmark C++ revisados remotamente; clon local no confirmado |

**Control de procedencia:** el comando de clonación secuencial de estos cinco repositorios se proporcionó en la conversación, pero no consta salida de MSI que confirme su ejecución ni HEAD locales. Por tanto, esta sección documenta una auditoría de código fuente remoto de GitHub, no una inspección de working trees locales. No se asigna el estado CLONED a estos cinco proyectos hasta verificarlo en MSI.

### 16.2 Auditoría de código: hallazgos por repositorio

#### A. IPC-PHOTON v1 — `wrong-nebula/photon2`

**Archivos revisados:** `README.md` y `SPEC.md`.

**Diseño declarado:** contrato de prefijo de cuatro zonas; radix cache de tres niveles VRAM/RAM/NVMe; Fork-on-Query; restauración selectiva de bloques KV `k8v4`; ABI C11 y hook GGML/llama.cpp; cifrado AES-256-GCM para backing NVMe.

**Hallazgos técnicos y riesgos:**
- La separación entre resumen jerárquico residente y bloques KV exactos recuperables es una arquitectura prometedora para lectura de contexto largo: evita asumir que una compresión aproximada puede contestar cualquier consulta de detalle.
- El contrato append-only y la alineación estricta de chunks son invariantes críticos para que las claves del radix cache sigan siendo reutilizables entre turnos.
- El propio README reconoce una limitación sustancial: en el ejemplo Qwen2.5-0.5B, la recuperación encuentra 8/8 needles cuando selecciona el bloque correcto, pero en preguntas parafraseadas el selector por valor/similitud encuentra el bloque correcto en 35/45 frente a 14/45 por términos compartidos. No es recuperación semántica resuelta.
- La cifra de compresión de hasta ~300× se refiere a resúmenes hot, no a una reducción equivalente del coste total de almacenamiento ni a una garantía de fidelidad de atención.
- La especificación describe varias capas, pero una especificación no prueba que todas estén conectadas en un único camino de serving. La ruta llama.cpp no dispone todavía de flags de CLI/servidor, y benchmarks multi-sesión 64K–128K aparecen como trabajo futuro.
- El proyecto declara separación clean-room y Apache-2.0, pero documenta límites de patentes de terceros. La licencia de código no debe interpretarse como autorización sobre métodos patentados.

**Dictamen:** prioridad P0 para revisión de implementación y protocolo de restauración exacta; no integrar todavía. La prueba decisiva es logits/attention equivalence tras restore, con consultas parafraseadas y bloques señuelo, seguida de estrés multi-turn y reinicio del proceso. No usar las cifras de resumen como si fueran compresión end-to-end ya medida en nuestro hardware.

#### B. PHOTON-RepoRAG — `Kewton/photon-mlx`

**Archivos revisados:** `README.md`, `docs/photon_technical_overview.md` y `baseline_reporag/photon_pipeline.py`.

**Hallazgos de implementación:**
- La frontera de módulos es razonablemente clara: `photon_mlx/` contiene modelo/runtime/training; `baseline_reporag/` conserva ingest, retrieval, generación y citas; `photon_pipeline.py` conecta el estado jerárquico PHOTON con la selección de evidencia.
- El pipeline no sustituye al retriever. Combina candidatos recuperados/rerankeados con score PHOTON, memoria de sesión, evidencia de turnos anteriores y controles de citas.
- El código incluye límites explícitos para carryover y evidencia histórica (por ejemplo, máximo de preguntas pasadas relacionadas y umbral de similitud), más heurísticas de follow-up en japonés e inglés. Esto es útil, pero introduce sensibilidad a umbrales, expresiones lingüísticas y deriva de sesión.
- La ruta MLX exige un dispositivo Metal; el archivo usa detección lazy para evitar que las rutas baseline importen MLX cuando no lo necesitan. Por tanto, el runtime PHOTON no es portable directamente al MSI Linux/CUDA.
- La integración contiene salvaguardas de citas y soporte de claims, pero la existencia de esas funciones no demuestra que la selección sea correcta: hacen falta conjuntos con evidencia contradictoria, preguntas elípticas y cambios bruscos de tema.

**Dictamen:** prioridad P1 como referencia de memoria conversacional/evidence routing. Reutilizar primero contratos, métricas y separación de módulos; no portar código MLX a CUDA/NASM sin rediseño y pruebas. Comparar baseline RAG vs PHOTON-RAG en exactitud de citas, evidencia omitida, evidencia irrelevante, latencia y tokens de contexto.

#### C. RelayKV — `rinsakamo/relay-kv`

**Archivos revisados:** `README.md`, `docs/current_status.md` y `scripts/run_relaykv_pipeline.py).

**Hallazgos de implementación:**
- Existe un pipeline PyTorch que separa KV caliente/frío, hace offload frío a CPU, crea bloques/metadatos, puntúa candidatos, recupera KV, ensambla un working set y compara la atención aproximada con full KV.
- El script carga modelos mediante Transformers y usa CUDA si está disponible; no es una integración de motor de inferencia ni un backend de atención optimizado.
- La documentación diferencia correctamente rol del bloque (`kv_class`), precisión (`precision_level`) y residencia (`residency_level`). Esa separación es un buen contrato para un futuro backend.
- Los documentos de estado/devlog indican que la política de selección/demotion aún no está conectada a mutación real del KV runtime, al backend de atención ni al scheduler. Parte del presupuesto VRAM y demotion sigue siendo dry-run/policy-level.
- El propio proyecto advierte que después de aplicar RelayKV bajo presión de VRAM no debe prometerse un fallback automático a FullKV si el camino FullKV ya no está disponible. Debe bloquear, degradar de forma segura o solicitar reducción de contexto.
- La generación de prompts sintéticos/repetitivos del pipeline limita la extrapolación a workloads reales. Es necesario usar prompts naturales y retrieval adversarial.

**Dictamen:** prioridad P0 para auditoría del algoritmo de scoring y fidelidad de atención, pero P2 para integración. No confundir un controlador de working set experimental con offload real ya conectado a vLLM/llama.cpp. En MSI, empezar con una prueba CPU pequeña y datos sintéticos controlados; medir transferencia y latencia antes de tocar GPU.

#### D. kvq-bench — `Minato-Hayakawa/KV-Cache-Quantization-Benchmark`

**Archivos revisados:** `README.md` y `core_cpp/bench_main.cpp`.

**Hallazgos de implementación:**
- Es una comparación didáctica de cuatro aproximaciones: TurboQuant simplificado, RotorQuant por bloques 3D, HyperQuant con Hadamard+D4 y UltraQuant FP4/E2M1.
- El README es explícito: no implementa PolarQuant+QJL fiel, calibración rotor completa, Rice coding ni integración hardware MFMA. Los `designed_bits` no equivalen a almacenamiento físico comprimido.
- La simulación PyTorch guarda tensores cuantizados como int8; el footprint publicado es analítico. La atención se calcula tras dequantización y no hay fused kernel que materialice ahorro de ancho de banda ni decode acelerado.
- El microbenchmark C++ crea 10.000 vectores gaussianos de dimensión 128, mide compresión/descompresión y similitud coseno/MAE. Es útil para medir coste local de operadores, pero no reproduce una distribución KV real ni mide atención/modelo.
- Los resultados del README deben leerse como evaluación de cuantización simulada y overhead, no como speedup de inferencia. El propio benchmark informa que todos los métodos cuantizados son más lentos que FP16 en esa ruta sin kernels fusionados.

**Dictamen:** prioridad P1 como banco de microkernels y pruebas numéricas. Puede ayudar a diseñar experimentos AVX2/AVX-VNNI, pero no copiar las cifras de compresión ni atribuir mejoras de decode. Antes de portar, inspeccionar los headers C++ de cada cuantizador y validar comportamiento en dimensiones no múltiplos, escalas, ceros, NaN/Inf y errores de ida/vuelta.

#### E. PHOTON Decision Model — `urawazakun/qwen4-photon-decision`

**Archivos revisados:** `README.md`, `DEPLOY_FOR_LLM.md` y `src/phase3_adaptive.cpp`.

**Hallazgos de implementación:**
- El código confirma un prefijo fijo de 384 slots, formado por tokens raw preservados en posiciones reales y vectores overview mean-pooled ubicados en centroides de spans, seguido por un sufijo raw intacto.
- El sidecar descrito es document-agnostic y el backbone permanece congelado. La calibración usa KL de logits teacher/student en posiciones de sondeo y validaciones separadas de dominio general y decisión.
- La mejor cifra publicada de Phase 3 (84.75 ± 2.17% en cuatro procesos) mejora frente a Phase 2, pero el teacher no comprimido queda en 94%; sigue habiendo una brecha de 9.2 puntos. Dual-Pass cambia el perfil FN/FP, no elimina errores.
- El README advierte que los datos, logits del teacher y fixtures no se redistribuyen; las métricas no tienen reproducción independiente. Es una tarea de decisión yes/no, no evidencia de compresión general para generación libre.
- La implementación usa llama.cpp y un backbone Qwen4-35B-A3B cuantizado. No debe inferirse que sus sidecars sean directamente reutilizables en otros modelos o arquitecturas.

**Dictamen:** prioridad P1 para experimento de compresión de contexto acotado y calibración de sidecars; mantenerlo separado de los benchmarks de KV cache. No utilizarlo como evidencia de calidad general ni como componente de generación libre.

### 16.3 Iniciativa japonesa en Hugging Face: PHOTON-JP small v4

**Modelo:** https://huggingface.co/ChiTako/unofficial-photon-repro-ja-250m-v4

La model card declara una reproducción independiente de PHOTON, no oficial, de 0.252B parámetros, 0.100B activos por token, jerarquía de dos niveles y contexto 1024. Declara KV de 0.945 KiB/token en HierGen y 0.195 KiB/token en RecGen (aprox. 4.8× de reducción), con 0.20B tokens de entrenamiento y 0.77 tokens por parámetro.

**Limitación decisiva:** la propia ficha reconoce que el modelo está deliberadamente subentrenado y es semánticamente incoherente pese a producir japonés superficialmente fluido. La ficha también corrigió métricas Wikipedia previamente contaminadas por datos de entrenamiento; las cifras actuales son held-out, pero no deben confundirse con calidad conversacional. Es una referencia de arquitectura y código de entrenamiento, no un modelo útil para inferencia de producción.

**Dictamen:** prioridad P1 para inspeccionar arquitectura, HierGen/RecGen y contabilidad KV. No descargar pesos en MSI hasta determinar si el código fuente y los tests son transferibles a nuestra investigación.

### 16.4 Matriz de valor para LEONES

| Proyecto | Categoría | Reutilización potencial | Principal impedimento | Prioridad |
|---|---|---|---|---|
| photon2 | Cache jerárquica + restauración exacta | Contrato de prefijos, radix, restore selectivo, ABI C | Riesgo de selector semántico y serving incompleto | P0 |
| RelayKV | Working set KV por presupuesto VRAM | Scoring, bloques, demotion, política de fallback | No conectado aún a mutación runtime/attention backend | P0 investigación / P2 integración |
| photon-mlx | Memoria de sesión y selección de evidencia | Contratos de sesión, scoring y evaluación de citas | MLX/Metal y heurísticas dependientes de dominio | P1 |
| kvq-bench | Cuantización KV | Operadores y microbench C++ | Simulación sin packing ni kernels fusionados | P1 |
| qwen4-photon-decision | Compresión para clasificación/decisión | Sidecar 384 slots y protocolo teacher/student | Datos no redistribuidos y tarea estrecha | P1 |
| PHOTON-JP small v4 | Arquitectura PHOTON japonesa | Referencia HierGen/RecGen y contabilidad KV | Subentrenamiento severo y contexto 1024 | P1 investigación |

### 16.5 Plan de validación y gates

1. **Gate documental:** verificar licencias, dependencias, estado de código, tests, datos y checkpoints. Licencia declarada no equivale a revisión legal de patentes.
2. **Gate de código:** clonar en directorios separados bajo `~/LEONES/`, registrar origin, branch, HEAD, árbol limpio y submódulos; no sobrescribir los diez clones existentes.
3. **Gate CPU ligero:** ejecutar primero tests unitarios y microbenchmarks pequeños. Nada de descargar modelos grandes ni iniciar servidores.
4. **Gate de fidelidad:** comparar FullKV vs método con logits, KL, cosine, top-1, atención y needle retrieval; añadir preguntas parafraseadas, distractores y cambios de tema.
5. **Gate de memoria física:** medir VRAM/RAM/SSD reales, bytes almacenados, metadatos, transferencias y picos; separar ratios analíticos de medidas físicas.
6. **Gate de rendimiento:** prefill y decode separados, warm/cold cache, contexto creciente y múltiples sesiones; publicar medianas y dispersión.
7. **Gate de integración:** solo después de superar los anteriores evaluar Strata/TensorFold/LLM.asm. No sacrificar batched prefill ni el camino AVX-VNNI 256-bit validado.

### 16.6 Fuentes primarias revisadas

- photon2 README: https://github.com/wrong-nebula/photon2/blob/main/README.md
- photon2 SPEC: https://github.com/wrong-nebula/photon2/blob/main/SPEC.md
- photon-mlx technical overview: https://github.com/Kewton/photon-mlx/blob/main/docs/photon_technical_overview.md
- photon-mlx RAG integration: https://github.com/Kewton/photon-mlx/blob/main/baseline_reporag/photon_pipeline.py
- RelayKV current status: https://github.com/rinsakamo/relay-kv/blob/main/docs/current_status.md
- RelayKV pipeline: https://github.com/rinsakamo/relay-kv/blob/main/scripts/run_relaykv_pipeline.py
- kvq-bench README: https://github.com/Minato-Hayakawa/KV-Cache-Quantization-Benchmark/blob/main/README.md
- kvq-bench C++ microbenchmark: https://github.com/Minato-Hayakawa/KV-Cache-Quantization-Benchmark/blob/main/core_cpp/bench_main.cpp
- Decision Model source: https://github.com/urawazakun/qwen4-photon-decision/blob/main/src/phase3_adaptive.cpp
- PHOTON-JP model card: https://huggingface.co/ChiTako/unofficial-photon-repro-ja-250m-v4

**Conclusión de esta ampliación:** los nuevos proyectos amplían el ecosistema en tres direcciones útiles para LEONES: restauración selectiva exacta (photon2), control del working set KV bajo VRAM fija (RelayKV) y selección de evidencia/memoria de sesión (PHOTON-RepoRAG). El banco kvq-bench es útil como referencia de operadores, con importantes límites de simulación. Ninguno está aceptado para integración. El estado CLONED de los cinco repositorios queda pendiente de verificación local.
