# FWEM-RS × LLM.asm — informe independiente de integración

**Corte:** 2026-12-21  
**Target:** https://github.com/robertosantosx2/llm.asm  
**Estado:** REVIEWED / DESIGN ONLY; no implementation, assembly port or inference validation.

## 1. Decisión ejecutiva

**Compatibilidad conceptual: media-alta. Viabilidad inmediata: limitada por el contrato de ejecución y el coste del FWP.**

LLM.asm tiene una filosofía muy distinta a TensorFold/Strata: NASM x86-64, runtime mínimo, cero libc y foco en bare metal/VM/kernel. Su scheduler paged-KV ya avanzó hacia el executor, pero eso no proporciona por sí mismo los hidden states ni el input continuo que FWEM necesita.

La integración recomendada es incremental: FWEM-RS como oracle CPU externo y especificación de formato; después evaluar un backend reducido y opcional para Linux x86-64. No introducir Rust runtime dentro de los binarios bare-metal ni convertir FWEM en otra capa del scheduler/KV.

## 2. Estado reciente del repositorio

Los commits recientes de robertosantosx2/llm.asm documentan el avance de Orchestra:

- PR #36: coordinador serial de commit conjunto scheduler/mem-layer, rollback y fencing por generación KV.
- PR #38: finalizar turno conservando token history.
- PR #39: conectar inferencia paged al scheduler mediante work rows y callbacks.
- PR #40: cerrar el checkpoint de integración del executor serial.

Último commit consultado: 694721777f720a6e858021a143720bd5997f0be8 (2026-12-18), cuyo mensaje cierra el checkpoint serial del executor. Es un cambio importante respecto a los expedientes SGF-RS anteriores que describían el executor como desconectado. No demuestra FWEM: el runtime sigue necesitando instrumentación de hidden states e input embeddings para el writer/reader.

## 3. Encaje arquitectónico

| FWEM-RS | LLM.asm | Evaluación |
|---|---|---|
| Fast weights por sesión | Mem-layer/session state separado del KV scheduler | Conceptualmente alineado; mantener namespaces y generación propios. |
| Write chunk | Prefill/context eviction boundary | Necesita conservar o exponer hidden states y chunk antes de descartarlo. |
| WeightProj/FWP | Kernel/transformer forward | No existe compatibilidad demostrada; atención FWP de 10,240 posiciones es muy costosa para NASM CPU. |
| Gate | Hidden state final del decode step | Requiere hook en transformer antes del sampler. |
| Memory token | Siguiente input continuo | El runtime debe aceptar vector embedding no procedente de token ID. |
| KV paging | Orchestra scheduler y mem-layer | No sustituye scheduler; no inferir fast weights de slots/pages. |
| Persistencia | FlashKV/session checkpoint | Compartir sólo el patrón de versioning/identity si encaja; el payload FWEM tiene schema propio. |

### Punto crítico: el contrato de entrada

El modelo actual consume tokens y actualiza K/V en su ruta transformer. FWEM requiere insertar un vector m_t ∈ R^d directamente en el espacio de embeddings. Convertir ese vector al token más cercano sería incorrecto y destruiría el mecanismo descrito por el paper. Se necesita un embedding-input path real o un adaptador que permita suministrar embeddings arbitrarios al siguiente paso.

El writer también necesita procesar una secuencia extendida con los embeddings de las neuronas de memoria y recuperar los hidden states de esas posiciones. Sin esos dos hooks, no hay FWEM fiel.

## 4. Diseño recomendado por capas

1. **FWEM-RS reference:** CPU, matemáticas y fixtures; no dependencia del runtime NASM.
2. **FWEM state file:** formato binario versionado y little-endian, con descriptor de modelo, hidden size, dtype, matrices y checksum; carga en buffers caller-owned. No reutilizar el formato de KV ni FlashKV sin una decisión explícita.
3. **Linux experimental adapter:** primero un proceso/harness host-side o una biblioteca mínima opcional fuera del target bare-metal. Probar writer/reader con embeddings sintéticos sólo como pruebas de ABI, no como recall real.
4. **NASM kernels:** únicamente si la referencia demuestra el coste y existe una ruta de vector/matrix operations razonable; comenzar con dimensiones pequeñas. Mantener baseline sin FWEM.
5. **Orchestra lifecycle:** el executor puede emitir eventos de sesión/turno y límites de contexto; no entregar a FWEM ownership de páginas ni permitir que FWEM publique cambios de KV.
6. **Bare-metal:** fuera del primer alcance. Requiere un diseño explícito de allocator, persistencia, scheduler y kernels sin runtime externo.

El coordinador serial de Orchestra y su generación KV son útiles como precedente para transacciones y fencing, pero el estado FWEM necesita su propia versión/generation. No unir ambos commits en una única transacción de datos hasta que se pruebe que el ciclo de vida debe ser atómico entre ellos.

## 5. Fases propuestas

- **LA0 — ABI/source audit:** inspeccionar el checkpoint Orchestra #40 y fijar interfaces de token, embeddings, hidden states, prefill/decode, session lifecycle y mem-layer.
- **LA1 — FWEM-RS oracle:** implementar matemática y lectura/escritura con dimensiones reducidas; golden vectors.
- **LA2 — file format:** serialización portable, checksums, model identity, atomic save/load y fixtures NASM.
- **LA3 — instrumentation-only:** añadir hooks read-only de hidden state y eviction boundary en un target Linux, sin cambiar logits.
- **LA4 — reader prototype:** probar gate y memory token con un provider de embeddings continuos; gate off = baseline.
- **LA5 — writer prototype:** ejecutar chunk + weight embeddings y actualizar estado por transacción.
- **LA6 — optimized CPU:** evaluar AVX2/AVX-VNNI/FMA y footprint; medir con baseline idéntico.
- **LA7 — opt-in runtime:** sólo tras paridad numérica, aislamiento, recuperación y evaluación de recall.
- **LA8 — bare metal review:** decisión independiente; no heredar automáticamente el backend Linux.

## 6. Pruebas obligatorias

1. C ABI/descriptor (si se adopta) con tamaños, alineación, endian y versión explícitos.
2. No depender de libc ni añadir Rust runtime al target bare-metal.
3. Validar todas las dimensiones/offsets/bytes antes de leer o escribir.
4. Carga de estado incompatible/corrupto => error sin publicar punteros ni modificar el estado activo.
5. FWP update atómico y rollback ante error.
6. Gate off preserva la salida baseline.
7. Memory token entra como vector continuo; no nearest-token substitution.
8. 64 consecutive / 128 total read caps.
9. Session reset, next-turn continuation y aislamiento entre sesiones.
10. No colisión entre generación KV y generación FWEM; stale completions rechazados.
11. Cancelación entre prepare/publish no deja matrices parcialmente actualizadas.
12. Golden tests Rust↔NASM para dimensiones pequeñas y outputs de cada kernel.
13. Comparación de logits con gate off y calidad de recall con gate on.
14. Medición separada de write cost, read cost, decode overhead, bytes/sesión y tamaño del binario.

## 7. Riesgos específicos

- El tamaño 52.4M de parámetros de memoria del ejemplo paper es enorme frente a la filosofía de binarios de 15–75 KB del proyecto. No se debe insinuar que FWEM cabe en ese footprint.
- El FWP de dos capas con self-attention completa sobre 10,240 posiciones puede ser impracticable en CPU/assembly sin optimización específica.
- El modelo Qwen3-0.6B de LLM.asm no es Qwen3.5-4B; los heads/pesos FWEM no son intercambiables.
- El paged KV scheduler no expone automáticamente un input embedding continuo ni hidden states.
- Integrar Rust estáticamente puede violar el objetivo zero-runtime-dependencies; por eso el core Rust debe permanecer externo/oráculo inicialmente.
- FlashKV está orientado a snapshots de sesión/KV y su identidad; el checkpoint FWEM tiene otro schema, semántica y potencial de privacidad.

## 8. Recomendación

No portar FWEM a NASM ni introducir Rust dentro del runtime ahora. Mantener LLM.asm como consumidor futuro de un contrato de memoria independiente. La primera contribución debe ser un RFC corto de hooks de hidden-state/continuous-input y lifecycle, basado en el checkpoint Orchestra #40; después un prototipo Linux opt-in con dimensiones pequeñas. Bare-metal queda expresamente fuera de alcance hasta que el coste, footprint y necesidad estén demostrados.

## 9. Estado de evidencia

- Estado Orchestra #36–#40: revisado mediante commits recientes.
- Hidden-state / continuous-input hooks adecuados: no verificados.
- FWEM-RS: no implementado.
- FWEM weights/training: no.
- NASM backend: no.
- Inference, parity, benchmark o bare-metal validation: no.

Referencias:
- https://github.com/robertosantosx2/llm.asm
- https://github.com/robertosantosx2/llm.asm/commit/694721777f720a6e858021a143720bd5997f0be8
- https://github.com/robertosantosx2/llm.asm/pull/39
- https://github.com/robertosantosx2/llm.asm/pull/40
- https://github.com/robertosantosx2/sgf-rs/blob/main/docs/integrations/LLM-ASM-ADAPTER.md
- https://arxiv.org/abs/2612.27029
