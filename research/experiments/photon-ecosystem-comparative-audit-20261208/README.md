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
