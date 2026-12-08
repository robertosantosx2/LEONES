# LEONES — Auditoría comparativa del ecosistema PHOTON y arquitecturas relacionadas

**Fecha:** 2026-12-08 (actualizado 2026-12-08 con actividad X + inventario ampliado)  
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


## 17. Auditoría de implementación de los cinco clones adicionales (2026-12-08)

### Evidencia de clonación y alcance

El usuario ejecutó la clonación secuencial en MSI y confirmó los cinco directorios bajo `~/LEONES/`. Los HEAD comunicados por el terminal son:

| Proyecto | HEAD local confirmado | Repo |
|---|---|---|
| photon2 | `9b4663b` | https://github.com/wrong-nebula/photon2 |
| qwen4-photon-decision | `5139548` | https://github.com/urawazakun/qwen4-photon-decision |
| photon-mlx | `a66fb67` | https://github.com/Kewton/photon-mlx |
| relay-kv | `9f8dc55` | https://github.com/rinsakamo/relay-kv |
| KV-Cache-Quantization-Benchmark | `88b6722` | https://github.com/Minato-Hayakawa/KV-Cache-Quantization-Benchmark |

La inspección de código se ancló a esos mismos commits abreviados. No se ejecutaron compilaciones ni tests en MSI en esta fase. La presencia de tests en un repositorio no se considera evidencia de que hayan pasado.

### A. photon2 / IPC-PHOTON — revisión de implementación

**Cambio respecto al análisis remoto anterior:** la revisión del commit local confirma que sí hay implementación sustancial, no solo README/SPEC.

Archivos examinados:
- `src/photon2/radix_cache.py`: árbol radix por namespace, nodos con resumen semigroup, snapshots DC, Byte-Engram, claves k8v4, RoPE layout, checkpoints recurrentes y estado de tier.
- `csrc/photon2_core.c`: kernels portables C11 para codec k8v4, transformaciones RoPE y primitivas semigroup/hash descritas en el propio código.
- `cpp/photon2_ggml_adapter.cpp`: adaptador C++17, layout binario PK8V4, serialización little-endian y operaciones de almacenamiento/lectura.
- `cpp/llama_photon2_hook.cpp`: puente de tensor GGML con validación de dimensiones/strides, soporte de layouts K row-major y V transpuesto, extracción de términos/engram y bias de máscara.
- `cpp/test_ggml_adapter.cpp`, `cpp/test_llama_hook.cpp`, `cpp/CMakeLists.txt`.

**Hallazgos favorables:**
1. El diseño tiene capas diferenciadas: núcleo C11, adaptador C++17 y hook específico de llama.cpp/GGML.
2. El código contempla strides GGML y no presupone tensores contiguos; la validación comprueba dimensiones y offsets antes de acceder.
3. Los tests C++ declaran casos sintéticos para spill NVMe/reload, parity de K/V, reutilización Pre-RoPE en posiciones desplazadas, integridad de padding mediante canaries, bias `log(m)`, concurrencia multi-thread y multi-secuencia.
4. CMake configura C11/C++17, warnings como errores y dos binarios CTest (`test_ggml_adapter`, `test_llama_hook`).
5. La caché Python implementa LRU VRAM/RAM, almacenamiento NVMe, manifiesto, fork por consulta y liberación de bloques promovidos; el código hace explícita la separación entre nodos compartidos y scratchpad de consulta.

**Riesgos y límites que siguen abiertos:**
- Los tests son pruebas sintéticas del adaptador/hook; su existencia no demuestra que la integración completa funcione con un modelo real, una revisión concreta de llama.cpp o una carga multiusuario prolongada.
- La integración se aplica mediante patch/script a una revisión de llama.cpp fijada por el proyecto. Hay que comprobar compatibilidad de esa base con la versión que se pretenda usar, y no asumir compatibilidad upstream universal.
- Las pruebas de fidelidad de codec deben ampliarse desde similitud de tensores a equivalencia de atención/logits y calidad de generación tras múltiples ciclos spill/restore.
- La semántica de checkpoints recurrentes depende del modelo y de la ubicación exacta de los estados; no es portable automáticamente a cualquier arquitectura Transformer.
- Los límites de memoria, overflow de tamaños, persistencia corrupta/interrumpida, cifrado/gestión de claves y recuperación tras crash merecen pruebas adversariales específicas.
- El scoring de evidencia y recuperación selectiva es distinto de la fidelidad numérica del KV; ambas dimensiones deben medirse por separado.

**Dictamen actualizado:** P0 de laboratorio. Es el candidato más cercano a una integración real con llama.cpp de los cinco nuevos repositorios, pero todavía no se debe integrar en Strata, TensorFold ni LLM.asm. Primero ejecutar CTest y luego un smoke aislado de llama.cpp con un modelo pequeño, baseline FullKV vs PHOTON, medición de logits/atención, latencia, RSS y bytes reales en VRAM/RAM/NVMe.

### B. qwen4-photon-decision — revisión del harness C++

Archivo examinado: `src/phase3_adaptive.cpp` (y referencias de implementación a `src/phase3_modes.inc`).

- El código describe y ejecuta modos de investigación Phase 3 (`p3sweep`, `p3rep`, `p3dual`, entre otros) sobre llama.cpp.
- El contrato central usa un prefijo de 384 slots: conserva `R_raw` tokens seleccionados en sus posiciones originales, resume el resto mediante vectores mean-pooled ubicados en centroides de spans y mantiene intacto el sufijo raw.
- El archivo contiene lógica de harness, muestreo de GPU y evaluación; no debe confundirse el comentario de diseño del sidecar/entrenador con una implementación de entrenamiento general y lista para producción.
- El objetivo experimental sigue siendo acotado: decisión Yes/No sobre documentos/reglas extensas. La compresión de contexto no prueba capacidad general de generación ni una mejora universal del backbone.
- El sampler tiene rutas específicas de plataforma (NVML en Windows y fallback a `nvidia-smi`); conviene comprobar el comportamiento de la ruta Linux antes de confiar en los metadatos de GPU.

**Dictamen:** P1 para experimentos reproducibles de clasificación/decisión. No mezclar con el KV cache jerárquico de photon2: son mecanismos y métricas diferentes. Validar primero un conjunto held-out y reproducir teacher/student con el mismo backbone, posiciones y configuración.

### C. photon-mlx / PHOTON-RepoRAG — revisión del pipeline

Archivo examinado: `baseline_reporag/photon_pipeline.py`.

- El pipeline integra recuperación híbrida, expansión de consultas, expansión de grafo, paquetes de evidencia, estado de sesión, seguimiento de carryover y postprocesado de citas.
- Incluye guardas explícitas de soporte de claims/citas y límites para carryover entre turnos; por tanto, el valor transferible no se limita al modelo PHOTON, también está en los contratos de evidencia y control de memoria conversacional.
- La disponibilidad de MLX/Metal se comprueba de forma diferida; la ruta PHOTON de inferencia requiere dispositivo Metal. La ruta baseline intenta evitar importar MLX cuando no se usa.
- No es un backend portable directamente a MSI Linux/CUDA/NASM. La reutilización razonable es conceptual o de lógica Python desacoplada, no un port directo de kernels.

**Dictamen:** P1 como referencia de arquitectura RAG, trazabilidad y guardas de citas; P3 para portar el runtime MLX al MSI. Medir precisión de citas, evidencia irrelevante, omisiones, carryover incorrecto y latencia por etapa.

### D. RelayKV — revisión del pipeline real

Archivo examinado: `scripts/run_relaykv_pipeline.py`.

- La ruta de experimento carga un modelo causal con Transformers, genera un prompt de prueba, ejecuta forward con `use_cache=True`, divide el KV en hot/cold, blockifica, construye metadata, puntúa bloques y compara salidas de atención.
- El pipeline expone por separado working/retrieval/recent/anchor budgets, selección de bloques y políticas de VRAM/demotion.
- La resolución de target de demotion está explícitamente condicionada por `demotion_policy_mode == "dry_run"`; el código no demuestra una política de expulsión conectada al scheduler/runtime de producción.
- Si se pasa un target explícito por CLI, el propio resultado marca `vram_budget_to_demotion_connected=False`; si se deriva de la decisión de presupuesto, indica conexión de la decisión al target, pero eso no equivale por sí mismo a mutar el KV del motor de inferencia.
- El pipeline es un harness de investigación con Transformers/PyTorch, no un backend de llama.cpp, Strata o TensorFold.

**Dictamen:** P0 para investigar scoring y fidelidad de atención; P2 para integración. Separar tres experimentos: calidad de selección, error de atención frente a FullKV y coste de movimiento CPU/GPU. No afirmar que RelayKV ya libera VRAM de forma operativa.

### E. KV-Cache-Quantization-Benchmark — revisión del microbenchmark C++

Archivo examinado: `core_cpp/bench_main.cpp`.

**Limitación metodológica confirmada en el código:** el bucle que imprime `Dec Time(ms)` vuelve a llamar a `compress_fn` dentro de la región cronometrada antes de llamar a `decompress_fn`. Por tanto, el valor etiquetado como tiempo de decode incluye encode + decode, no mide decode aislado. El bucle de encode sí mide compresión por separado.

Otras limitaciones:
- Dataset sintético gaussiano determinista (`mt19937`, seed 42), 10.000 vectores de dimensión 128.
- Mide cosine similarity y MAE de reconstrucción, no error de atención ni calidad de generación.
- Las representaciones comprimidas son las estructuras de los headers de este proyecto; estos números no prueban kernels fused ni ahorro de ancho de banda real en un motor.
- El benchmark no ejecuta un modelo ni una secuencia KV real.

**Dictamen:** P1 como colección exploratoria de codecs y microbench, pero las cifras de decode publicadas desde este harness deben tratarse como encode+decode hasta corregir el cronometraje. Recomendación técnica: precalcular los buffers comprimidos fuera de la región cronometrada, medir decode aislado, repetir con warm-up y reportar distribución/percentiles, bytes físicos y fidelidad de atención con KV real.

### F. Priorización conjunta tras la revisión de código

| Prioridad | Proyecto | Acción recomendada |
|---|---|---|
| P0 | photon2 | Ejecutar CTest; después smoke llama.cpp aislado y paridad FullKV/restore |
| P0 | RelayKV | Reproducir selección y error de atención; verificar si alguna ruta muta realmente el cache |
| P1 | qwen4-photon-decision | Reproducir Phase 3 held-out para tarea Yes/No, sin extrapolar a chat |
| P1 | KV-Cache-Quantization-Benchmark | Corregir medición de decode antes de aceptar comparativas |
| P1 | photon-mlx | Extraer patrones de RAG/citas/memoria; no portar MLX a MSI |

### G. Puerta de entrada a validación MSI

No ejecutar todavía una batería combinada. Secuencia mínima, aislada y con logs:
1. photon2: compilar CMake y ejecutar solo los dos CTest; sin modelo ni descarga de pesos.
2. Si pasa, construir/aplicar el patch sobre la revisión de llama.cpp fijada por el repo en un worktree separado; no tocar clones de trabajo existentes.
3. Smoke con modelo pequeño y contexto corto: baseline FullKV vs PHOTON, medir logits/atención, latencia, RSS, VRAM/RAM y bytes de NVMe.
4. RelayKV y qwen4-photon-decision solo después de revisar requisitos de dependencias/modelo y estimar memoria. No ejecutar modelos grandes en la RTX 3050 de 4 GiB.
5. Corregir el microbenchmark KVQ en una rama/copia de investigación antes de comparar cifras.

**Estado de validación:** revisión estática del código remoto anclada a los HEAD locales confirmados. No se ha compilado ni ejecutado ninguno de los cinco repositorios en esta actualización.


## 18. Auditoría profunda de photon2: radix cache, restore y hook llama.cpp (2026-12-08)

### Base auditada y reproducibilidad documental

- Repositorio local comunicado por el usuario: `~/LEONES/photon2`.
- HEAD local: `9b4663b74322000308447770e3548c1cf7662466`.
- El commit incorpora el selector adicional por similitud de valores V para consultas parafraseadas.
- La integración llama.cpp está fijada a `ggml-org/llama.cpp` commit `882eca0e008e73a3f475e86416c10d59c6c0ca90`, fecha 2026-12-08.
- El workflow `.github/workflows/llama-cpp-patch.yml` verifica aplicación del patch, build de `llama`, presencia del símbolo `llama_context::init_photon2_cache` y E2E con `stories15M-q4_0.gguf`. Push/PR usan el commit pin; el schedule semanal prueba `master`. Esta auditoría inspeccionó la definición del workflow, no una ejecución de Actions, por lo que no se registra CI PASS independiente.
- El mensaje del commit declara 13/13 suites C++17 y ASan/UBSan/TSan limpios, además de validación del patch en cuatro configuraciones. Son resultados declarados por el autor en el commit; deben contrastarse con los logs de CI y reproducirse antes de aceptarlos como evidencia independiente.

### 18.1 Radix cache Python: estructura y comportamiento

Archivo: `src/photon2/radix_cache.py`.

**Lo que sí implementa el código:**
1. Árbol radix de prefijos left-aligned por namespace, con hijos indexados por rolling hash.
2. Nodos que conservan rango de tokens, zona, hashes, padre, resumen semigroup, snapshot DC, índice Byte-Engram, clave k8v4 y layout RoPE.
3. LRU separado para Tier 0 VRAM y Tier 1 RAM, con presupuesto y democión lógica a Tier 2 SSD.
4. Match limitado por `total_tokens - trailing_window`, floor `min_prefix_tokens` y comprobación de que el objeto SSD siga vigente.
5. Fork de índices Byte-Engram y scratchpad de consulta, con bloques raw promovidos separados de los nodos compartidos.
6. Codec frío k8v4 y variantes, contenido direccionado para Pre-RoPE/NoPE y rotación al offset de destino cuando procede.
7. Persistencia del árbol en manifest JSON + arrays NumPy, y reconstrucción del árbol en warm start si el backing k8v4 sigue disponible.

**Hallazgos de corrección y robustez:**
- El algoritmo de coincidencia es prefijo causal estricto; no es una búsqueda de cualquier subcadena. El reuso independiente de posición se limita a bloques Pre-RoPE/NoPE y requiere tratamiento distinto.
- El código de persistencia sustituye primero el NPZ temporal y luego el JSON temporal. Cada fichero se renombra atómicamente por separado, pero el par no se publica como una transacción única: un crash entre ambos reemplazos puede dejar manifest y tensores de generaciones distintas.
- El loader valida dimensiones de modelo y que exista el backing k8v4, y poda descendientes sin ancestro; no se observa en este camino una validación de versión de manifest ni de integridad/shape/index de todos los arrays antes de reconstruir. El bloque general de excepción evita el crash, pero puede convertir corrupción en pérdida silenciosa del warm start.
- `block_text` se serializa en el manifest JSON. Activar cifrado del payload k8v4 no cifra por sí mismo ese manifest ni los textos/metadata; no se debe asumir cifrado completo de datos sensibles en reposo sin revisar el store y el modelo de amenaza.
- El tamaño RAM/VRAM del árbol se contabiliza mediante estimaciones de los objetos/resúmenes, no como una medición completa del overhead Python, diccionarios, postings, allocator y buffers temporales. Los presupuestos no equivalen automáticamente al RSS real.
- En el commit de nodos, si no hay SSD disponible, se conserva `ram_raw_fallback`; al agotar RAM el nodo puede quedar con tier SSD pero sin raw backing válido. El match comprueba el SSD y el restore puede fallar al intentar promover el raw. El fallback no es garantía de disponibilidad tras presión de memoria.
- La API Python modela hit, promoción y restauración en buffers NumPy. Por sí sola no prueba que un backend de inferencia externo esté usando esos buffers en atención real.

**Hallazgo crítico sobre checkpoints recurrentes:** cuando existe un milestone offset pero no se proporciona un tensor real en `recurrent_milestones`, el código crea el estado con `summary.k_summary.mean(axis=0).astype(np.float16)`. Ese vector derivado del resumen de K no es, por definición, un estado recurrente DeltaNet/Short-Conv válido. No debe contarse como checkpoint restaurable del modelo. Solo un estado real capturado por la arquitectura y asociado al offset correcto puede satisfacer ese contrato.

### 18.2 Restauración: qué significa “exacta” y qué no

Archivos: `cpp/photon2_ggml_adapter.hpp/.cpp`, `cpp/llama_photon2_hook.hpp/.cpp`, `cpp/test_ggml_adapter.cpp`, `cpp/test_llama_hook.cpp`, `cpp/llama_e2e/photon2_llama_e2e.cpp`.

**Contratos fuertes presentes en el código:**
- El adaptador define codecs K8V4, K8V4_FWHT_V, K4V4_FWHT_LUT y K4V4_KVLINC.
- La restauración produce buffers K/V contiguos por capa, slots de fondo semigroup, tokens raw promovidos y bias `log(m)`.
- La resta inclusión-exclusión elimina del resumen la masa/contribución de las hojas promovidas para evitar contar dos veces el mismo bloque.
- El hook reconstruye el layout de celdas con posición, token y bias; conserva el orden del prefijo y permite continuar el decode en la posición posterior al prefijo.
- Las pruebas sintéticas cubren layouts GGML con strides, F16/F32, V transpuesto, padding canary, promoción raw, bias y concurrencia.

**Distinción esencial: exactitud algebraica no equivale a restore KV bit-exacto.**
- La conservación de masa por inclusión-exclusión es un contrato algebraico que puede probarse exactamente dentro de la representación.
- Los bloques raw recuperados desde k8v4 se cuantizan y dequantizan; no son los bytes originales F16/F32. La propia integración reporta para el E2E tiny model mean KL 0.0144, max KL 0.0765 y top-1 agreement 83.3% cuando todos los bloques se restauran raw desde el codec. Por tanto, el restore raw es aproximado frente al KV original, aunque respete posiciones y el flujo de celdas.
- Las celdas pooled son aún más aproximadas: sustituyen varios tokens por resúmenes y usan `log(m)`; no preservan la información individual de cada token.
- En consecuencia, no describir el sistema como “restauración exacta del KV original”. La formulación correcta es: restauración estructural/causal del prefijo con conservación de masa del pooling y recuperación cuantizada de bloques seleccionados.

### 18.3 Hook llama.cpp: integración real y restricciones

Archivos: `cpp/patches/llama_cpp_photon2.patch`, `cpp/scripts/apply_to_llama_cpp.sh`, `cpp/patches/LLAMA_CPP_COMMIT`, `cpp/LLAMA_CPP_INTEGRATION.md`, `.github/workflows/llama-cpp-patch.yml`.

**Integración confirmada en el patch:**
- Añade `LLAMA_PHOTON2` a CMake y enlaza `photon2::ggml`.
- Añade miembros y hooks internos a `llama_context` y `llama_kv_cache`: init, commit, restore, captura/escritura K/V, registro de celdas y bias de atención.
- Convierte la metadata GGML (`ne[]`, `nb[]`) y soporta K row-major y V transpuesto.
- Usa el mask aditivo existente para inyectar `log(m)`, sin exigir un kernel CUDA/Metal nuevo.
- El workflow automatiza apply/build/symbol/E2E contra el pin indicado.

**Restricciones duras que el propio patch comprueba:**
- Solo una memoria `llama_kv_cache` única; rechaza memoria híbrida, recurrente o iSWA.
- Todas las capas deben compartir geometría K/V uniforme.
- K y V deben ser F16 o F32; no admite KV cache cuantizado.
- No admite K/V ya rotados por Hadamard, ALiBi, varias posiciones por token ni PLE.
- El hook integrado en llama.cpp solo acepta Post-RoPE.
- `critical_layers`/tiering por capa no se admite en el patch porque el mask/celdas son comunes a las capas.
- No hay flag de CLI ni de servidor ni API C pública; una aplicación debe invocar los miembros C++ privados añadidos.
- En backends donde los tensores no residen en host, el código documenta una ida/vuelta de tensor completo mediante `ggml_backend_tensor_get/set`; esto puede ser costoso y requiere medir transferencia y sincronización.
- Una secuencia con celdas pooled no se puede serializar con `llama_state_*`: el guard falla para evitar guardar un estado que perdería el bias. Es una limitación funcional relevante para prompt-cache persistente y sesiones.
- El hook de selección por similitud de valores decodifica primero la pregunta en la secuencia, extrae V y la elimina; esto sobrescribe logits anteriores y la pregunta se trunca a `n_batch`. El propio documento reporta 29–39 ms por restore en Metal y 83–86 ms en CPU en Qwen2.5-0.5B-Instruct.
- El índice ValueBlockIndex se mantiene en RAM: el documento informa 1.537 bytes por token en Qwen2.5-0.5B-Instruct (capas 6/24) y 2.690 bytes/token en SmolLM2-135M-Instruct (7/30). En MSI 16 GB esto merece un gate de memoria estricto.

### 18.4 Resultados publicados por el proyecto y sus límites

Según `cpp/LLAMA_CPP_INTEGRATION.md` y el commit `9b4663b`:
- E2E tiny model, 472 tokens, 448 tokens comprometidos: all-raw 448 celdas, mean KL 0.0144, max KL 0.0765, top-1 agreement 83.3%; sin prefijo mean KL 3.7775.
- Con pooling: 195 celdas, mean KL 0.5012, max KL 1.5155, top-1 agreement 75.0%; sin bias mean KL 0.6585. El documento advierte que el modelo diminuto se evalúa muy por encima de su contexto de entrenamiento.
- En dos documentos inventados, 45 preguntas parafraseadas: la selección por valor recoge el bloque que contiene el hecho en 35/45 frente a 14/45 por términos compartidos; respuestas correctas 14/45 frente a 7/45 con lexical-only, pero 20/45 con todos los bloques raw y 17/45 con el prefijo exacto.
- La propia evaluación confirma que selección puede fallar y que si el bloque no se selecciona, el hecho se pierde. No hay evidencia de calidad general de conversación ni de contextos largos/modelos grandes.
- Benchmarks publicados son Apple M1 Metal/CPU, no MSI x86/CUDA. No se debe trasladar latencia, memoria o rendimiento al RTX 3050/i7.

### 18.5 Dictamen y puertas de aceptación antes de MSI

**Dictamen:** mantener photon2 en P0 de auditoría, pero no conceder todavía P0 de integración. Es un prototipo de integración llama.cpp mucho más real que un simple paper/demo, aunque su contrato soportado es estrecho y la restauración KV es cuantizada/aproximada.

Antes de cualquier gasto en MSI, completar por GitHub:
1. Revisar línea por línea las rutas de error de `fork_and_restore`, carga/descifrado k8v4, validación de tamaños, overflow y ownership/lifetime de buffers.
2. Contrastar el patch con el commit pin exacto y revisar si el workflow más reciente tiene un run verde; distinguir CI del autor de reproducción independiente.
3. Auditar el formato de persistencia: atomicidad conjunta manifest/NPZ, validación de versión/shape/índices, recuperación ante crash, permisos y fuga de metadata en claro.
4. Revisar si hay tests que cubran corrupción/truncado, TTL/eviction bajo presión, disco lleno, fallo de restore parcial, cancelación y carreras entre commit/restore.
5. Diseñar protocolo de exact-prefix vs all-raw codec vs pooled, con logits y calidad, no solo cosine/KL de un tiny model.
6. Mantener el primer gate MSI como compilación CMake + CTest standalone; no descargar modelo ni compilar llama.cpp hasta cerrar la auditoría estática y confirmar recursos/dependencias.
7. No conectar con Strata, TensorFold ni LLM.asm en esta fase.

**Estado:** revisión estática ampliada en GitHub sobre el HEAD local confirmado. No se ha ejecutado build, CTest, benchmark ni validación MSI por esta auditoría.


## 19. Auditoría de implementación RelayKV (2026-12-08)

### Base auditada

- Repo: https://github.com/rinsakamo/relay-kv
- HEAD local comunicado: `9f8dc557493e4c875f5f05930fc9f28ce3440d66`.
- Archivos examinados: `scripts/run_relaykv_pipeline.py`, `relaykv/block_scoring.py`, `block_metadata.py`, `block_retrieval.py`, `candidate_kv.py`, `working_kv.py`, `attention_compare.py`, `demotion_policy.py`, `vram_budget.py`, `tier_manager.py`, `tests/test_demotion_target_resolution.py`, `docs/current_status.md`.

### 19.1 Qué hace el camino ejecutable

El pipeline carga un modelo causal con Transformers, ejecuta forward con `use_cache=True`, toma `past_key_values`, divide KV en ventana hot y bloques cold, mueve el cold KV a CPU, construye metadata, puntúa bloques, recupera los elegidos, concatena candidate + hot y compara una atención simplificada con la FullKV.

La implementación concreta confirma:
- Metadata: media de K/V y normas por bloque.
- Scoring: producto query·mean(K), variantes con norma y una ruta `query_to_block_max` que examina los K de cada bloque.
- Retrieval: selecciona bloques completos por (layer, block_id).
- Candidate: ordena bloques y hace `torch.cat`; conserva `selected_spans` y marca si son contiguos.
- Working KV: mueve hot K/V al dispositivo del candidate (normalmente CPU) y concatena candidate + hot mediante `torch.cat`.
- Comparación: mueve query, full KV y candidate KV a CPU float32 y calcula SDPA manual (QKᵀ/√d, softmax, PV) para una query de forma [1, heads, 1, head_dim].

**Conclusión:** es una prueba de aproximación de atención sobre tensores PyTorch. No es aún un controlador de slots/páginas que reduzca el KV residente en un motor de inferencia. El propio `working_kv.py` lo declara explícitamente: la ruta es solo para comparar atención y no modela la implementación final SGLang, que debería seleccionar índices de páginas/slots en lugar de concatenar tensores.

### 19.2 Riesgos de la evaluación y del scoring

- El score `mean_only` resume un bloque entero con mean(K), por lo que puede borrar claves raras/locales; `query_to_block_max` es más expresivo pero recorre K de todos los bloques y copia query/K a CPU float32, con coste lineal y transferencias.
- La comparación es una sola query vectorial y una SDPA simplificada; no mide una secuencia decode real, kernel fusionado, scheduler, paginación, concurrencia ni latencia end-to-end.
- La ruta de candidate concatena bloques seleccionados, pero la función de atención de comparación no incorpora explícitamente un mapa de posiciones originales, máscara causal general, offsets de página ni un backend de atención productivo. Los spans se conservan como metadata, no son una implementación de paginación.
- El pipeline usa prompts sintéticos/repetitivos/prosa/estructurados; sirven para control experimental, no sustituyen cargas de conversación/documentos reales.
- El movimiento de tensores a CPU y las concatenaciones pueden dominar el coste, así que las medidas de error no implican que el sistema ahorre tiempo o VRAM.
- La documentación actual del repo es más amplia que RelayKV: RelayMEM, RelayCTX y RelayStack tienen schemas, artefactos, probes y dry-runs; el propio `docs/current_status.md` clasifica como no implementados el runtime RelayCTX, el servidor OpenAI-compatible, la materialización real de KV en motor, ejecución en backend productivo, política runtime completa GPU/RAM/SSD, KV comprimido y adaptadores vLLM/SGLang operativos.

### 19.3 Presupuesto VRAM y demotion

- `vram_budget.py` calcula bytes teóricos por token como `2 * dtype_bytes * layers * kv_heads * head_dim`, multiplica por block_size y divide el presupuesto global entre concurrencia (`equal_share`). Esto deriva un número de bloques; no consulta allocator, fragmentación, activaciones, pesos, workspace, paginación ni reserva real de memoria.
- `demotion_policy.py` crea listas keep/drop y razones; el dataclass declara por defecto `dry_run_only=True` y `demotion_applied=False`.
- `run_relaykv_pipeline.py` solo resuelve el target si `demotion_policy_mode == "dry_run"`. Un target explícito se marca `vram_budget_to_demotion_connected=False`; un target derivado del presupuesto conecta la decisión de presupuesto con el target, pero sigue siendo dry-run.
- La política actual solo implementa estrategia `oldest`, protege recientes, frontera y prefijo según parámetros; no realiza mutación del KV real ni coordina scheduler/backend.
- El propio estado del proyecto advierte que después de aplicar RelayKV bajo presión VRAM no se debe prometer FullKV fallback: si FullKV ya no cabe, se necesita safe-degrade, bloqueo o reducción de contexto.

**Dictamen:** mantener RelayKV como P0 de investigación sobre scoring/fidelidad y P2 de integración runtime. No invertir MSI en un modelo grande. El paso futuro útil es un test sintético CPU pequeño para comparar mean-only vs query-to-block-max y cuantificar error por capa, antes de explorar un adapter real. La puerta de integración requiere selección de slots en un backend, máscara/posiciones correctas, transferencia asíncrona y métricas de VRAM efectiva.

---

## 20. Auditoría de microkernels kvq-bench (2026-12-08)

### Base auditada

- Repo: https://github.com/Minato-Hayakawa/KV-Cache-Quantization-Benchmark
- HEAD local comunicado: `88b6722`.
- Archivos examinados: `core_cpp/bench_main.cpp`, `core_cpp/include/common.hpp`, `turbo_quant.hpp`, `rotor_quant.hpp`, `ultra_quant.hpp`, `lattice_quant.hpp`, `rope_tq.hpp`, y README.

### 20.1 Hallazgo P0: el cronometraje de decode es incorrecto

En `bench_main.cpp`, el bloque de encode cronometra `compress_fn`. Pero el bloque etiquetado como decode vuelve a llamar a `compress_fn` dentro del intervalo cronometrado y después ejecuta `decompress_fn`. Por tanto, `Dec Time(ms)` mide encode + decode, no decode aislado. No usar estas cifras como rendimiento de dequantización.

Corrección metodológica propuesta: precalcular todos los buffers comprimidos y escalas fuera del cronómetro; warm-up; cronometrar únicamente `decompress_fn`; medir encode en otro tramo; repetir múltiples rondas y reportar mediana/percentiles.

### 20.2 Implementaciones concretas y diferencia frente a los papers

- **TurboQuant:** `TurboQuant` genera una matriz ortogonal densa a partir de hasta ocho reflexiones Householder aleatorias, aplica cuantización uniforme simétrica por vector y devuelve `vector<int8_t>`. No implementa PolarQuant ni QJL. Aunque se configura como 3-bit, cada coordenada ocupa físicamente un byte en el vector C++.
- **RotorQuant:** el código aplica pares 2D Givens a 45° dentro de bloques configurables y escala global por vector. No implementa un rotor Clifford 3D calibrado como el método de referencia descrito por el README. Devuelve también un `vector<int8_t>`, no un flujo bit-packed de 3 bits.
- **UltraQuant:** aplica FWHT normalizada y mapea a una tabla E2M1 de 16 valores. El índice se almacena como `uint8_t` por coordenada, es decir, un byte por valor, no dos nibbles empaquetados por byte. No hay decode fused ni uso de instrucciones FP4/MFMA.
- **LatticeQuant:** aplica FWHT, redondeo y corrección de paridad por grupos de cuatro para aproximar una retícula D4. No implementa Rice coding; sus puntos se devuelven como `int16_t`, por lo que el tamaño físico tampoco corresponde a 3 bits/valor.
- **RoPEAwareTurboQuant:** `rope_tq.hpp` declara constructor, compress, decompress y apply_rope, pero en el árbol de este commit no se encontró definición de esos métodos. `bench_main.cpp` instancia y llama a la clase. La búsqueda de código no encontró implementación adicional: el target C++ no debe darse por compilable/linkable hasta que se aporte esa implementación o se retire temporalmente esa fila del benchmark.

El README del proyecto reconoce que son reimplementaciones simplificadas, que los datos almacenados no están bit-packed y que la huella es analítica. La inspección de headers confirma esas limitaciones y detecta además la diferencia entre el Rotor descrito y el kernel escrito.

### 20.3 Qué mide realmente el microbenchmark

- 10.000 vectores gaussianos sintéticos, dimensión 128, seed 42, configuración nominal 3-bit para varios métodos.
- Métricas: cosine similarity y MAE tras quantize/dequantize.
- No hay KV de modelo real, distribución por capa, RoPE real con posiciones variables, atención, logits, PPL ni generación.
- El benchmark no mide footprint físico real de los buffers como ratio de compresión, ni ancho de banda ahorrado por atención.
- Sin kernel fused, la atención se ejecuta tras dequantización a float; por diseño no puede atribuirse speedup de decode de LLM al microbenchmark.
- La ruta TurboQuant construye y aplica una matriz densa de dimensión 128; no es una implementación optimizada de baja complejidad tipo FWHT ni una medición de kernel GPU.

**Dictamen:** P1 como material educativo/prototipo de quantize-dequantize y P0 para corregir validez del benchmark antes de comparar resultados. No integrar los headers en LLM.asm ni extrapolar los tiempos. El siguiente paso de software sería arreglar el cronometraje, empaquetar realmente los bits, implementar o retirar RoPEAwareTurboQuant, añadir tests round-trip y comparar bytes físicos/MAE/cosine; solo después medir atención con KV real.

---

## 21. Resultado consolidado y orden de trabajo

La secuencia solicitada queda auditada en GitHub:

1. **photon2 — auditoría estática profunda terminada:** radix, persistencia, restauración, hook y limitaciones llama.cpp. Sigue sin build/CTest local.
2. **RelayKV — auditoría estática terminada:** scoring, materialización candidate/working, atención simplificada, presupuesto y demotion dry-run. No hay runtime de paginación real.
3. **kvq-bench — auditoría estática terminada:** headers de quantizers y benchmark; decode cronometrado de forma incorrecta, almacenamiento no bit-packed y clase RoPE-aware sin implementación visible en el commit.

### Gating antes de MSI

- **No descargar modelos ni ejecutar inferencia.**
- Si decidimos validar photon2, primera operación MSI será únicamente CMake + CTest standalone, sin patch llama.cpp ni pesos. Después se inspeccionarán los logs.
- RelayKV: solo pruebas CPU/sintéticas tras cerrar primero la revisión de los artefactos y decidir una métrica de error por capa.
- KVQ: no ejecutar el benchmark como está. Corregir primero el cronometraje y resolver el símbolo RoPE sin implementación.
- Ninguno de estos proyectos se integra todavía en Strata, TensorFold/Cortheon o LLM.asm.

**Estado global:** tres auditorías de código estáticas completadas y documentadas en GitHub, ancladas a los HEAD locales confirmados. No se ha compilado ni ejecutado ninguno de los tres en MSI en esta fase.


## 22. photon2: verificación real de Actions y auditoría de rutas de fallo (2026-12-08)

### 22.1 Estado real de CI en el HEAD auditado

Base: `wrong-nebula/photon2` HEAD `9b4663b74322000308447770e3548c1cf7662466`.

Ejecuciones consultadas directamente en GitHub Actions:

- **llama.cpp patch check:** SUCCESS, run [48115294696](https://github.com/wrong-nebula/photon2/actions/runs/48115294696). El log demuestra checkout del commit pin `882eca0e008e73a3f475e86416c10d59c6c0ca90`, dry-run correcto, aplicación del patch, build de `llama` con `LLAMA_PHOTON2=ON`, guard del símbolo `llama_context::init_photon2_cache` y E2E `ALL CHECKS PASSED` en tres configuraciones: default, `--kv-unified` y `--flash off`. Modelo de prueba: `stories15M-q4_0.gguf`, SHA-256 verificado por el workflow. Esto valida el camino CPU/CI contra el pin, no el rendimiento en MSI ni backend GPU.
- **Build & Publish Wheels:** SUCCESS en el mismo HEAD (run 48115294639).
- **CI general:** run [48115294377](https://github.com/wrong-nebula/photon2/actions/runs/48115294377) terminó FAILURE en el segundo intento. Ubuntu 3.11/3.13, macOS 3.13, ASan/UBSan y TSan terminaron SUCCESS. El único job no verde fue macOS 3.11, cancelado sin ejecutar steps; también figura cancelado en el intento 1 tras unos 15 minutos. No hay evidencia en los logs consultados de un fallo de código de ese job, pero el check suite global sigue siendo FAILURE y no debe presentarse como CI completamente verde.
- El workflow CI exitoso en Ubuntu/macOS 3.13 incluye build C11, tests ABI C++17, CMake+CTest, pytest y smoke CLI. Los jobs sanitizers ejecutan los tests C++ bajo ASan/UBSan y TSan. El workflow de patch llama.cpp no ejecuta el modo `--reverse`; ese comportamiento existe en el script, pero no queda demostrado por ese run.

**Conclusión CI:** integración real y reproducida por el autor con señal positiva fuerte: patch-check y wheels verdes, tests completos y sanitizers verdes en los jobs completados. Mantener anotada la matriz CI como parcialmente incompleta por cancelación persistente de macOS 3.11. No es una reproducción independiente nuestra.

### 22.2 Persistencia radix: consistencia y validación de manifest

Archivos: `src/photon2/radix_cache.py` (save_manifest líneas 336-420; _load_manifest 422-515).

- La escritura crea `_radix_tensors.tmp.npz` y lo reemplaza sobre `_radix_tensors.npz`; después escribe y reemplaza `_radix_manifest.json`. Cada reemplazo individual es atómico en el mismo filesystem, pero el par no lo es. Un crash entre ambos reemplazos puede dejar manifest de una generación y NPZ de otra. No hay ID de generación común, checksum del par, journal ni recuperación de generaciones anteriores.
- El manifest escribe `version: 1`, pero el loader no comprueba ese campo. Comprueba `n_kv_heads` y `head_dim`, pero no valida previamente que `idx` esté dentro de los límites de K/V/DC arrays, que los tres arrays tengan mismo número de nodos, ni shapes esperadas por nodo antes de indexar y reconstruir.
- El loader cierra el NPZ en `finally`, pero los errores de índice/shape/metadata que ocurran durante el bucle pueden propagarse desde la inicialización; no se convierten todos en un warm-start miss controlado.
- El manifest contiene `block_text` en claro. El cifrado AES-GCM de los blobs k8v4 no cifra este JSON ni el índice SSD. En despliegues con documentos sensibles se debe considerar metadata/texto en claro como dato persistente.
- El milestone real se serializa en NPZ y se recupera si existe su clave, pero el fallback de commit que construye un `state_tensor` desde la media de `k_summary` cuando solo se pasa un offset sigue siendo un falso checkpoint recurrente. No es un estado DeltaNet/Short-Conv válido.

### 22.3 Store k8v4: cifrado, corrupción y errores de lectura

Archivo: `src/photon2/k8v4.py`.

- AES-256-GCM usa AAD asociado a namespace/key y nonce aleatorio de 12 bytes. La prueba de reinicio cifrado existente suministra explícitamente la misma `encryption_key` a los dos procesos simulados; esa ruta está cubierta.
- **Riesgo de configuración:** con `encrypt=True` y `encryption_key=None`, el constructor genera `os.urandom(32)` en memoria. Tras reiniciar el proceso, se genera otra clave y los blobs anteriores no pueden descifrarse. La API permite esa combinación sin advertir que la persistencia cifrada no será recuperable entre procesos. Debe exigirse clave estable o declarar explícitamente el modo efímero/no recuperable.
- `get()` propaga errores de framing desconocido, ausencia de clave y fallo de autenticación GCM; no los traduce a miss/error tipado recuperable. La capa superior debe capturarlos y degradar a recompute sin tumbar la petición.
- El índice SSD carga `rel_path` desde JSON y lo concatena con `cache_dir` sin comprobar que el path resuelto permanezca dentro del directorio ni que no atraviese symlinks. Es un riesgo de hardening local si el índice o el directorio son modificables por un tercero; validar containment y permisos antes de leer.
- Los archivos de blobs e índices usan temporal + replace, pero no hay `fsync` explícito del archivo/directorio. No se debe equiparar replace atómico con durabilidad garantizada ante pérdida súbita de energía.

### 22.4 Hook llama.cpp: restore parcial y limpieza

Archivos: `cpp/llama_photon2_hook.cpp` y `cpp/patches/llama_cpp_photon2.patch`.

- El hook escribe K y V por capa; un error puede ocurrir después de que algunas capas hayan sido escritas. El wrapper llama.cpp reemplaza primero la secuencia mediante `photon2_set_cells`; si falla la inicialización de vistas o la escritura posterior, llama a `kv->seq_rm(seq_id, -1, -1)`, marca `hit=false` y devuelve el error. Es una protección concreta contra celdas que apunten a KV incompleto.
- La ruta de escritura standalone `LlamaPhoton2Hook::restore_prefix_for_slot` devuelve error y marca `hit=false` si falla `write_restored_kv`; no realiza por sí misma rollback de bytes K/V ya escritos. El llamador C++ integrado sí tiene el borrado de secuencia. Los consumidores del hook standalone deben tratar cualquier error como invalidación de toda la secuencia destino.
- La limpieza de `active_slot_biases_` se hace mediante `release_slot(seq_id)`; revisar que todos los caminos de eliminación/reutilización de secuencia llamen a esa API para no dejar bias asociado a un seq_id reciclado.
- El E2E CI confirma restore/decode normal, pero no fuerza fallo de escritura a mitad de capas, OOM tras `photon2_set_cells`, fallo de upload de vistas ni reutilización de seq_id después de un error parcial.

### 22.5 Script de integración: operación destructiva

Archivo: `cpp/scripts/apply_to_llama_cpp.sh`.

Antes de aplicar el patch, el script elimina `<llama.cpp>/third_party/photon2` si ya existe como archivo/symlink/directorio; el modo `--reverse` también lo elimina después de revertir el patch. No comprueba que el contenido existente sea propiedad de photon2 ni que el symlink apunte al repo esperado. Esto puede borrar datos preexistentes del usuario. Añadir comprobación estricta de destino, backup/rename y confirmación de ownership antes de `rm -rf`; evitar ejecutar el script sobre un checkout con ese path preexistente sin inspeccionarlo.

### 22.6 Cobertura de tests: lo que sí y lo que falta

Cobertura presente:
- `tests/test_persistence_and_parallel.py` incluye reinicio de una caché cifrada con la misma clave explícita y prueba de fan-out concurrente.
- `tests/test_k8v4_and_ssd.py` cubre AES-GCM, TTL/LRU, ZDR, codecs y round-trip; no prueba recuperación con clave ausente o rotada.
- `cpp/test_llama_hook.cpp` incluye concurrencia de cuatro slots/streams, layouts GGML, restore, bias y selección por valores.
- CI ejecuta tests C++ y sanitizers; los jobs completados en este HEAD están verdes.

Huecos de aceptación antes de MSI:
1. Crash injection entre replace NPZ y manifest; manifest/NPZ de generaciones distintas.
2. NPZ truncado, arrays con shape incorrecta, índices negativos/fuera de rango, claves milestone inexistentes y versión desconocida.
3. Blobs RAW1/ENC1 truncados, tag desconocido, nonce/tag GCM corruptos, clave ausente/rotada; comprobar recompute sin tumbar la petición.
4. Índice SSD con `../`, symlink externo, paths absolutos y permisos restrictivos.
5. Disco lleno/ENOSPC y fallos de escritura/flush/replace.
6. Fallo inducido en capa K/V intermedia, OOM tras reservar celdas, cleanup de seq_id y liberación de bias.
7. Script apply/reverse con `third_party/photon2` preexistente (directorio, symlink correcto y symlink ajeno), sin pérdida de datos.

### 22.7 Dictamen actualizado y siguiente puerta

- **CI del autor:** patch-check PASS contra el pin llama.cpp y E2E PASS en tres modos; CI general parcial por cancelación de macOS 3.11; jobs sanitizers PASS. Evidencia útil, no sustituto de validación independiente.
- **Riesgos P0/P1 antes de integrar:** manifest/NPZ sin generación transaccional; validación incompleta de arrays; clave AES efímera permitida con persistencia; errores de lectura corrupta que pueden propagarse; script de integración destructivo; contrato de rollback distinto entre wrapper llama.cpp y hook standalone.
- **P2/hardening:** containment de paths del índice SSD, fsync/durabilidad y política de metadata sensible.
- No ejecutar MSI todavía. Antes, abrir o verificar issues upstream para los defectos P0/P1 y comprobar si el autor ya tiene correcciones. Cuando se cierre esa revisión, primer gate MSI sigue siendo CMake+CTest standalone sin pesos ni patch llama.cpp. No conectar con Strata, TensorFold ni LLM.asm.

**Estado de esta ampliación:** inspección estática de código y lectura de logs de Actions desde GitHub. No se ejecutó código local ni se modificó photon2.


## 23. RelayKV: auditoría ampliada de working-set, identidad multicapa y RelayStack (2026-12-08)

### 23.1 Base y estado del repositorio

- Repo: https://github.com/rinsakamo/relay-kv
- HEAD GitHub verificado: `9f8dc557493e4c875f5f05930fc9f28ce3440d66`, coincide con el HEAD local comunicado. Último commit: 2026-05-18.
- La API de Actions no devuelve ejecuciones para este repositorio en la consulta realizada; no hay CI reciente que podamos calificar como verde.
- El árbol ha crecido desde la primera auditoría: ahora contiene `fixed_budget_working_set.py`, `fixed_budget_block_selection.py`, `memory_pressure.py`, `memory_pressure_summary.py`, `vram_reservation.py`, `relaymem_fast_recall.py`, `relaystack_final_decision.py` y nuevos tests/reportes.

### 23.2 Hallazgo P0 de contrato: identidad de bloque pierde layer/head-group

La implementación original de scoring/retrieval identifica bloques con la clave compuesta `(layer_idx, block_id)`:
- `relaykv/block_scoring.py` construye `block_map[(block.layer_idx, block.block_id)]`.
- `relaykv/block_retrieval.py` recupera usando la misma clave compuesta.
- `relaykv/block_metadata.py` y `BlockScore` conservan `layer_idx` junto a `block_id`.
- `block_index.py` reinicia `block_id = 0` al construir cada lista de bloques; por tanto, el ID no es global por diseño.

Sin embargo, la nueva cadena de presupuesto fijo cambia el contrato:
- `RelayKVBlockCandidate` declara `block_id`, `layer_id` y `kv_head_group`.
- `build_relaykv_fixed_budget_block_selection_decision()` mantiene `selected_ids: set[int]` y usa solo `candidate.block_id` en recent/anchor/retrieved, deduplicación, overflow y rejected.
- `pipeline_candidate_export.py` ordena por `block_id`; también calcula recent/anchor y los conjuntos de IDs explícitos usando solo `block_id`, ignorando `layer_id` y `kv_head_group` para identidad.
- El exportador deriva además el ID por defecto como `token_start // block_size`, que vuelve a producir los mismos IDs cuando las capas comparten el mismo rango de posiciones.

**Impacto:** si el input contiene bloques de varias capas o KV head groups con IDs locales repetidos, el selector puede colapsar bloques distintos como si fueran el mismo, subcontar candidatos, seleccionar una sola capa/grupo y emitir contadores/rechazos incorrectos. Esto contradice el contrato composite-key que usa el pipeline anterior. El defecto no prueba una corrupción del KV en runtime porque esta cadena nueva es dry-run y no materializa KV, pero invalida el resultado del plan cuando el input es multicapa.

**Cobertura ausente:** `tests/test_relaykv_fixed_budget_block_selection.py` prueba IDs sintéticos y pipeline-style con `layer_idx=0`; no hay caso con dos capas que reutilicen `block_id=0,1,…`, ni con varios `kv_head_group`. Las pruebas de unicidad verifican solo IDs enteros globales y, por tanto, no detectan el problema.

**Corrección requerida antes de confiar en el plan:** introducir una identidad tipada `(layer_id, kv_head_group, block_id)` (o un `logical_block_id` realmente global y validado) y usarla consistentemente en selección, deduplicación, overflow/rejected, ordenación, marcado anchor/recent y serialización. Añadir tests multicapa con IDs locales repetidos y verificar que cada capa/grupo conserva sus candidatos y el presupuesto se contabiliza sobre la geometría real.

### 23.3 Fixed working-set: presupuesto lógico, no memoria residente

- `RelayKVFixedBudgetConfig` distribuye tokens entre recent/anchor/retrieved y reserva transient; las proporciones se aplican al remanente después de los presupuestos explícitos.
- El plan redondea a bloques completos, distribuye restos con prioridad declarada y comprueba el total estimado. Los mínimos de recent/anchor pueden reequilibrar presupuestos derivados; un presupuesto explícito inferior al mínimo se conserva y se anota.
- `transient_budget_tokens` se reserva en el cálculo pero no se materializa. Los objetos de decisión declaran `dry_run_only=True` y `no_kv_materialization=True`.
- La selección de candidatos prioriza recent, anchor y retrieved, pero estima tokens como `n_blocks * block_size`; no consulta bytes reales, dtype, heads, capas, allocator, padding, fragmentación ni workspace.
- El selector no escribe páginas/slots, no cambia KV y no está conectado al scheduler. Sus outputs son un plan y un artefacto JSON.

### 23.4 Memory pressure y VRAM reservation: gates útiles, entradas no observadas

- `decide_memory_pressure_state()` mantiene comportamiento conservador: contexto corto deshabilita RelayKV; FullKV que cabe usa FullKV; sin labels, host backup, shadow compare o estabilidad suficiente se queda en SHADOW_ONLY; una comparación fallida exige fallback; net benefit insuficiente también bloquea apply.
- El estado `RELAYKV_ROUTED_READY` solo se alcanza cuando se han satisfecho los gates disponibles. La función no mide por sí misma presión real, calidad ni beneficio: recibe esos valores como argumentos.
- `RelayKVVramReservation` suma reservas declaradas (pesos, TTS, ASR, avatar, safety y other) y calcula residual. No consulta CUDA allocator, memoria libre real, fragmentación, activaciones, KV ya residente, CUDA graphs ni otros procesos. El resultado es un contrato aritmético sobre inputs, no telemetría de GPU.
- `relaystack_final_decision.py` bloquea RelayKV si el estado de presión no es `RELAYKV_ROUTED_READY`, si falta permiso o si se requiere aprobación; el gate es coherente como policy dry-run. No constituye un controlador de seguridad runtime hasta conectarlo con datos de motor y mecanismos efectivos de safe-degrade.

### 23.5 RelayMEM Fast Recall: baseline lexical, no backend semántico

- `search_relaymem_fast_recall()` es stdlib-only: tokeniza texto, calcula solapamiento de términos, añade prioridad fija por fuente y bonus de importancia.
- No llama embeddings, reranker, vector DB, modelo ni servicio externo; el docstring lo define como backend ligero para smoke/policy experiments.
- `recency_hint` se añade como evidencia, pero no interviene en la fórmula de score. La confianza se deriva de `score / 1.5` con clamp, sin calibración empírica mostrada.
- Por tanto, es un baseline determinista y útil para probar contratos, no recuperación semántica ni un sistema de memoria de producción. La prioridad fija por fuente puede superar diferencias de overlap y debe medirse con un corpus etiquetado antes de usarla como ranking de calidad.

### 23.6 Tests, CI y madurez real

Cobertura positiva:
- Tests unitarios para working-set fijo, distribución de presupuestos, límites de memoria, reservation arithmetic, gates de presión, scripts JSON, candidate export y reporting.
- Los tests prueban invariantes de presupuesto y decisiones deterministas con candidatos sintéticos; la cadena de selección multicapa no está cubierta.
- La primera ruta PyTorch de RelayKV aún sirve para comparar aproximación de atención con FullKV, pero mueve datos a CPU float32 y concatena tensores; no mide una implementación paginada de motor.

Límites declarados en `docs/current_status.md`:
- No hay materialización real de KV en un motor, ejecución routed en backend productivo, runtime RelayCTX, servidor OpenAI-compatible, adapter SGLang operativo ni adapter vLLM.
- No hay política end-to-end GPU/RAM/SSD en runtime, KV comprimido ni handling integrado de safe-degrade/block/context-reduction tras apply.
- No se puede asumir FullKV fallback después de aplicar RelayKV bajo presión; el diseño exige safe-degrade, bloqueo o reducción de contexto.

### 23.7 Dictamen y puertas siguientes

- **P0 de corrección de contrato:** identidad multicapa/head-group en fixed-budget selection/export; la cadena debe usar una clave compuesta o ID global inequívoco.
- **P1 de validación:** añadir casos multicapa, grupos KV repetidos, bloques parciales y candidato duplicado con identidades distintas; verificar que summary y presupuestos no pierden capas.
- **P1 de integración:** telemetría real de VRAM y KV, mapping a páginas/slots, máscara/posiciones y fallback/degrade efectivo antes de considerar un runtime adapter.
- **P2 de calidad:** evaluar Fast Recall con dataset etiquetado; calibrar confidence y medir el efecto de prioridad de fuente/recencia.
- No ejecutar MSI ni modelos para esta fase. El paso inmediato es corregir y probar por GitHub la identidad de candidatos; después diseñar una validación CPU pequeña. No conectar con Strata, TensorFold ni LLM.asm.

**Estado:** ampliación de auditoría estática desde GitHub, anclada al HEAD actual del repo. No se ejecutó el pipeline ni se materializó KV.


## 24. kvq-bench: auditoría ampliada de compilación y validez de microbenchmark C++ (2026-12-08)

### 24.1 Base y estado

- Repo: https://github.com/Minato-Hayakawa/KV-Cache-Quantization-Benchmark
- HEAD GitHub verificado: `88b67222c2f4662404c858b16c273a1b8de1ca7f`, coincide con el HEAD local comunicado.
- Último commit visible: 2026-08-28. No hay ejecuciones de GitHub Actions visibles ni carpeta de tests C++ dedicada.
- README reconoce explícitamente que las reimplementaciones son simplificadas, que el C++ microbenchmark está implementado pero aún no verificado, y que no hay fused kernels ni speedup de atención.

### 24.2 Bloqueos de build confirmados por inspección estática

1. El archivo raíz se llama literalmente `cMakeLists.txt` (C minúscula). En Linux, CMake busca `CMakeLists.txt` con mayúscula inicial exacta; `cmake -S .` no encontrará el archivo. Renombrarlo al nombre convencional es requisito para el flujo CMake multiplataforma.
2. `core_cpp/include/rope_tq.hpp` declara constructor, `compress`, `decompress` y `apply_rope`, pero el árbol `core_cpp` solo contiene `bench_main.cpp` y headers; no hay definición de los métodos de `RoPEAwareTurboQuant`.
3. `bench_main.cpp` instancia `RoPEAwareTurboQuant` y llama a `compress/decompress`; incluso corrigiendo el nombre de CMake, el ejecutable queda con referencias sin definición y no puede enlazar hasta implementar el método o retirar el caso RoPE-TurboQuant.

### 24.3 El cronometraje C++ sigue midiendo otra cosa

En `core_cpp/bench_main.cpp`:
- El tramo Enc llama a `compress_fn` sobre 10.000 vectores, pero descarta los buffers comprimidos; no conserva ni valida su salida.
- El tramo Dec vuelve a llamar a `compress_fn` dentro del intervalo y después ejecuta `decompress_fn`. Por tanto, `Dec Time(ms)` mide encode + decode, no decode aislado.
- No hay warm-up, rondas repetidas, mediana/percentiles, ni separación de asignación/copia de memoria. El resultado es una pasada agregada sobre vectores gaussianos sintéticos, no una medida robusta de latencia por token.
- El output comprimido del tramo Enc no escapa ni se consume; el benchmark tampoco usa un sink/checksum para demostrar que el trabajo medido no se elimina o simplifica por optimización del compilador. Debe conservar buffers y consumir un checksum fuera del tramo cronometrado.

**Protocolo mínimo correcto:** precalcular/guardar buffers comprimidos; warm-up; cronometrar encode y decode en tramos independientes; evitar incluir asignaciones que no formen parte del kernel objetivo o reportarlas separadas; ejecutar varias rondas; reportar mediana y percentiles; validar checksum/round-trip fuera del cronómetro.

### 24.4 Qué implementan realmente los headers

- **TurboQuant:** matriz ortogonal densa generada por hasta ocho reflexiones Householder y cuantización simétrica uniforme por vector. La matriz y las rotaciones son O(D²) por vector; no es PolarQuant + QJL. Devuelve `vector<int8_t>`, un byte por coordenada, no bitstream empaquetado a 3 bits.
- **RotorQuant:** bloques locales de pares 2D Givens a 45°, con una escala global por vector. No implementa rotor Clifford 3D calibrado. El bloque incompleto conserva el último elemento raw; la representación sigue siendo `vector<int8_t>` por coordenada.
- **UltraQuant:** FWHT ortogonal normalizada, escala global por vector y nearest-neighbour sobre tabla E2M1 de 16 niveles. Devuelve `vector<uint8_t>` con un byte por índice, no dos nibbles FP4 empaquetados por byte. No implementa UE8M0, MFMA ni decode fused.
- **LatticeQuant:** FWHT normalizada, redondeo por grupos de cuatro y corrección de paridad para aproximar D4. Devuelve `vector<int16_t>`; no hay Rice entropy coding ni almacenamiento de 3 bits/coordenada. El README también reconoce que sin Rice no alcanza las tasas 1.7–2 bps atribuidas al paper.
- **RoPEAwareTurboQuant:** interfaz declarada pero sin implementación C++ visible en el árbol de este commit; no se puede incluir en un benchmark compilable.

### 24.5 Limitaciones de medición y alcance

- Dataset C++: 10.000 vectores gaussianos, dimensión 128, seed 42. Métricas: cosine similarity y MAE tras quantize/dequantize.
- No usa KV de modelo real, distribución por capa, posiciones RoPE variables, atención, logits, PPL, generación ni paginación.
- No mide footprint físico real de los buffers ni tráfico de memoria ahorrado. Los tipos C++ usan byte por coordenada o int16, aunque el encabezado muestre un ancho nominal de 3-bit.
- El CMake aplica `-O3 -march=native` en no-MSVC: produce binarios ajustados a la CPU de build, no un baseline portable ni una comparación SIMD entre arquitecturas.
- Los resultados de README (PPL, logit/KV fidelity, NIAH, LongBench, speed) proceden de las rutas Python/PyTorch con quantize-dequantize simulado; no son resultados del microbenchmark C++.
- El propio README declara que attention opera sobre tensores de precisión completa después de dequant y que no se puede atribuir aceleración por reducción de ancho de banda. Los tiempos Python son overhead de cuantización incluido, no decode speedup.
- Las evaluaciones de NIAH usan 25 trials y LongBench Qasper usa los primeros 10 samples; el README pide interpretarlos como tendencias y no como ranking estadístico fuerte.

### 24.6 Dictamen y orden de corrección

- **P0 build:** corregir el nombre de `cMakeLists.txt` y resolver `RoPEAwareTurboQuant` antes de afirmar que el target C++ compila.
- **P0 benchmark:** separar encode/decode, almacenar buffers precomprimidos, warm-up, varias rondas, checksum y distribución de tiempos. No publicar los actuales `Dec Time` como decode.
- **P1 representación:** bit-pack Turbo/Rotor y Ultra si se pretende medir memoria real; medir bytes físicos incluidos scales/headers; mantener Lattice como int16 hasta que exista codificación real.
- **P1 corrección de método:** verificar round-trip, dimensiones no divisibles, ceros, valores extremos, NaN/Inf y RoPE con posiciones variadas. Añadir tests C++ automatizados y CI.
- **P2 rendimiento:** solo después, implementar kernels vectorizados/fused y medir atención con KV real, comparando contra baseline sin cuantización en el mismo hardware.
- No integrar en LLM.asm ni usar cifras C++ para decidir kernel en MSI. Antes de gastar recursos locales, la corrección debe aterrizar en GitHub y tener tests ligeros reproducibles.

**Estado:** revisión estática ampliada del HEAD GitHub. No se compiló ni ejecutó kvq-bench en MSI ni en otro entorno durante esta auditoría.
