# FWEM-RS — referencia Rust independiente e integración de motores

**Corte:** 2026-12-21  
**Estado:** IMPLEMENTATION IN PROGRESS — CPU reference merged; real-model adapter, trained parameters and benchmark reproduction pending.  
**Alcance:** TensorFold y Strata. LLM.asm queda expresamente excluido.

## 1. Objetivo

Desarrollar una implementación clean-room en Rust de Fast Weight External Memory (FWEM), basada en el paper original y en la especificación pública de los autores:

- Paper: https://arxiv.org/abs/2612.27029
- Código de los autores: https://github.com/sdkyuanpanda/FWEM
- Pesos publicados: https://huggingface.co/sdkyuan/FWEM-Qwen3.5-4B-v1
- Implementación: https://github.com/robertosantosx2/fwem-rs

FWEM es una memoria episódica neuronal externa, aproximada y de capacidad fija. No sustituye la KV cache exacta ni debe poseer, liberar o serializar páginas KV de un motor.

## 2. Algoritmo

La memoria es un MLP residual:

M(x) = x + W2 GELU(W1 RMSNorm(x))

con W1 ∈ R^(n×d) y W2 ∈ R^(d×n). En escritura, cada fila de W1 y columna de W2 se concatena, se transforma mediante WeightProj y se añade al chunk desalojado como embedding continuo. El LM anfitrión devuelve los hidden states de las posiciones de memoria; el FWP aplica dos capas Transformer con self-attention completa multi-head y SwiGLU, y proyecta una delta de 2d por neurona. Las dos matrices se actualizan de forma residual con escala 1/sqrt(d).

En lectura, una compuerta escalar sobre el hidden state decide entre generación normal y lectura. La query pasa por el MLP residual y una proyección produce un memory token continuo que se introduce como siguiente embedding del LM, nunca como token de vocabulario. Los límites de referencia son 64 lecturas consecutivas y 128 por respuesta.

La configuración Qwen3.5-4B del paper usa d=2560, n=10240; las dos matrices de memoria contienen 52,428,800 parámetros. El paper reporta 289.7M parámetros FWEM entrenables en conjunto para sus etapas 1–2: no confundir ambas cifras. La configuración de inferencia incluye ventana reciente de 8,192 tokens y chunks de escritura de hasta 4,096 tokens.

## 3. Implementación Rust ya integrada

Repositorio: https://github.com/robertosantosx2/fwem-rs

PRs fusionados en main:

- [#1 Foundation](https://github.com/robertosantosx2/fwem-rs/pull/1): workspace, tipos validados, especificación y CI.
- [#5 Math oracle](https://github.com/robertosantosx2/fwem-rs/pull/5): matrices CPU, RMSNorm, GELU aproximada y MLP residual.
- [#6 Memory state](https://github.com/robertosantosx2/fwem-rs/pull/6): inicialización W1~N(0,1/d), W2=0, escrituras atómicas, gate, lectura y límites.
- [#7 Checkpoint](https://github.com/robertosantosx2/fwem-rs/pull/7): formato binario versionado, checksum e identidad de modelo.
- [#8 Writer contract](https://github.com/robertosantosx2/fwem-rs/pull/8): WeightProj y contrato HiddenStateProvider.
- [#9 FWP](https://github.com/robertosantosx2/fwem-rs/pull/9): dos capas de atención completa, SwiGLU, output head y pipeline de escritura end-to-end con fixtures.

PRs adicionales fusionados después del primer corte:

- [#10 Reader initialization](https://github.com/robertosantosx2/fwem-rs/pull/10): inicialización zero-gate e identidad WQ/WP.
- [#11 TensorFold/Strata integration docs](https://github.com/robertosantosx2/fwem-rs/pull/11): informes de encaje y protocolo de evaluación.
- [#12 Writer configuration](https://github.com/robertosantosx2/fwem-rs/pull/12): defaults de arquitectura validados y README actualizado.

Los PR #2–#4 originales se cerraron como ramas preliminares supersedidas; el trabajo correspondiente se reconstruyó sobre main y quedó integrado mediante #5–#7. El punto de control actual de fwem-rs es [main @ 69a893a](https://github.com/robertosantosx2/fwem-rs/commit/69a893a153a2677784356187d29467ac036aac60).

La CI completó con éxito fmt, clippy, tests, documentación y build release para los hitos iniciales (#1, #5–#9). Tras fusionar #10 y #12, los jobs de Actions y la validación del nuevo HEAD de main permanecen en cola; no se declara todavía ese último ciclo como PASS. Son pruebas CPU de dimensiones pequeñas; no son una reproducción del rendimiento del paper.

## 4. Arquitectura del workspace

| Crate | Responsabilidad |
|---|---|
| fwem-core | Dimensiones y límites validados. |
| fwem-math | Matrices, RMSNorm, GELU y MLP residual. |
| fwem-state | Fast weights por sesión, escrituras atómicas, gate y lecturas. |
| fwem-checkpoint | Serialización versionada y validación de identidad. |
| fwem-writer | WeightProj, contrato de hidden states y FWP CPU. |

El core no depende de TensorFold ni Strata. Los adaptadores futuros deberán implementar el contrato del modelo anfitrión sin trasladar la propiedad de KV.

## 5. Licencias y clean-room

**Corrección importante de procedencia:** el README y LICENSE del repositorio de los autores declaran Apache License 2.0 tanto para su código como para sus pesos. No son AGPL-3.0 ni MIT.

El repositorio independiente fwem-rs está licenciado AGPL-3.0-only. Su código se desarrolla a partir de las ecuaciones, arquitectura y descripción pública del paper, sin copiar archivos, funciones, tests, comentarios, pesos ni estructura expresiva del repositorio Python. La licencia AGPL del nuevo proyecto no modifica ni relicencia materiales Apache-2.0 de los autores.

No incorporar checkpoints ni datasets al repositorio Git. Si se redistribuyen pesos Apache-2.0, conservar sus avisos y licencia. Revisar por separado las licencias de datasets y benchmarks.

## 6. Integración con motores

Sólo se consideran estos dos motores:

- **TensorFold:** https://github.com/ashhart/TensorFold  
  Informe: [TENSORFOLD-INTEGRATION.md](TENSORFOLD-INTEGRATION.md). La observabilidad read-only de lifecycle KV no basta: se necesitan hidden states del writer y aceptación de memory tokens continuos.
- **Strata:** https://github.com/Niko1221/Strata  
  Informe: [STRATA-INTEGRATION.md](STRATA-INTEGRATION.md). Candidato a integración GPU futura, siempre separada de KV, KVarN, DMA y scheduler.

LLM.asm no forma parte del alcance, de los planes de integración ni de las decisiones de arquitectura de FWEM-RS.

## 7. Relación con SGF-RS, CoRE y APP

- **FWEM:** memoria episódica neuronal aproximada; puede sufrir interferencia y olvido.
- **SGF-RS:** políticas y observación de identidad/lifecycle; no almacena fast weights como si fueran KV.
- **CoRE:** ubicación/replicación de bloques KV exactos; no replica matrices FWEM.
- **APP:** política de retención/evicción; puede emitir señales de lifecycle, pero no muta una memoria FWEM activa.

La interfaz futura debe transmitir eventos lógicos de sesión/chunk, nunca tensores KV ni ownership físico.

## 8. Pendiente y límites de evidencia

- Implementar o cargar parámetros entrenados compatibles de WeightProj, FWP, gate y memory head.
- Implementar un adapter real para una familia/modelo concreta que exponga hidden states y embeddings continuos.
- Validar paridad numérica con fixtures/checkpoints de referencia autorizados.
- Reproducir tareas long-context y comparar no-memory, sliding-window, FWEM y full-context.
- Medir coste de escritura, coste FWP O(n²), latencia de lectura, memoria por sesión e interferencia.
- Después, optimizar SIMD/GPU manteniendo paridad con el oráculo CPU.

**No se afirma todavía:** entrenamiento de cabezas, compatibilidad del checkpoint Qwen3.5-4B con Qwen4, inferencia real con TensorFold/Strata, benchmarks del paper, rendimiento MSI/GPU ni aceptación upstream.

## Referencias

1. Yuan, Wang, Benti, *Fast Weight External Memory*, arXiv:2612.27029 — https://arxiv.org/abs/2612.27029
2. FWEM authors' code and license — https://github.com/sdkyuanpanda/FWEM
3. FWEM authors' checkpoint — https://huggingface.co/sdkyuan/FWEM-Qwen3.5-4B-v1
4. FWEM-RS — https://github.com/robertosantosx2/fwem-rs
5. SGF-RS — https://github.com/robertosantosx2/sgf-rs
6. LEONES HDAE directive — https://github.com/robertosantosx2/LEONES/blob/main/docs/engineering/HDAE-DIRECTIVE.md
