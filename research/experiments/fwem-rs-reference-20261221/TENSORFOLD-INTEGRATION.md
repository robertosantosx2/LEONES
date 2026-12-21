# FWEM-RS × TensorFold — informe independiente de integración

**Corte:** 2026-12-21  
**Objetivo:** evaluar cómo acoplar una memoria episódica FWEM a TensorFold sin competir con su pool KV, radix cache ni gestión de páginas.  
**Estado:** REVIEWED / DESIGN ONLY; no hay implementación ni validación runtime.

## 1. Decisión ejecutiva

**Compatibilidad conceptual: alta. Preparación práctica: condicionada a un hook de modelo y a la API de observación nativa.**

TensorFold ya separa prompt identity/radix prefix matching, pool de páginas y tiers host/device. FWEM debe vivir como un objeto neuronal por sesión/tenant, separado de esas estructuras. El mejor primer paso no es introducir un allocator o cache FWEM en TensorFold, sino acordar un observer de lifecycle y un contrato de inserción de memory tokens en el camino de inferencia.

La cuestión crítica no es dónde guardar KV: es si la familia/modelo de TensorFold expone el hidden state final, acepta embeddings continuos como siguiente input y permite ejecutar el writer sobre [evicted_chunk, weight_embeddings] en orden causal. Sin esos puntos de extensión no existe integración fiel a FWEM, aunque la cache de páginas esté muy avanzada.

## 2. Estado upstream y evidencia existente

Fuentes verificadas:

- Upstream: https://github.com/ashhart/TensorFold.
- LEONES mantiene un dossier source-verified de prompt_radix.zig, kv_pool.zig, kv_tier.zig, shared_kv.zig y engines/vulkan_tf/src/paged_kv.zig.
- El diseño previo SGF-RS señala que el pool y los tickets/generaciones son propiedad del runtime; la página Vulkan de 256 tokens no debe tratarse como tamaño universal.
- En la actividad de hoy consta el issue upstream [#11092 — expose a read-only Vulkan paged-KV lifecycle observer](https://github.com/ashhart/TensorFold/issues/11092), que propone exponer lifecycle read-only. Es el punto de coordinación apropiado para el observador, no una API ya aceptada.
- La coordinación anterior [#2444](https://github.com/ashhart/TensorFold/issues/2444) y la documentación SGF-RS son contexto, no prueba de integración.

El repositorio original de FWEM está en PyTorch y declara AGPL-3.0-only para código; el checkpoint de pesos publicado declara MIT. La implementación Rust debe derivarse del paper y mantener procedencia/licencias separadas.

## 3. Mapeo de componentes

| FWEM-RS | Punto TensorFold candidato | Condición |
|---|---|---|
| Estado episódico por sesión | Servicio/objeto de sesión fuera del pool KV | Aislamiento y lifecycle explícitos. |
| Detección de chunk desalojado | Prompt/window lifecycle o evento de truncación | Debe identificar el texto/embeddings antes de perder el contexto necesario para escribir. |
| WeightProj + FWP | Model forward path, sobre hidden states finales de chunk y embeddings de fast weights | Necesita hidden states y ejecución causal de secuencia mixta. |
| Gate | Decode loop, usando hidden state final | Requiere salida de hidden state por paso y routing antes del token siguiente. |
| Memory head | Input embedding path | Debe aceptar vector continuo como siguiente input, sin cuantizarlo al vocabulario. |
| Checkpoint FWEM | Store separado y versionado | No guardarlo como page KV ni como snapshot de atención. |
| Observer SGF/LEONES | Hook read-only del lifecycle KV | Sólo telemetría y correlación; no concede propiedad del pool. |

## 4. Arquitectura recomendada

Mantener tres dominios:

1. **TensorFold KV:** páginas, leases, referencias, pins, dirty state, frame tickets, transferencias y reclaim; control exclusivo de TensorFold.
2. **FWEM session state:** W1/W2, proyecciones, FWP/reader/gate, identidad de modelo y versión del checkpoint; control de FWEM.
3. **Control/observación:** eventos de sesión, chunk evicted, memory pressure, read count, bytes y timings. SGF-RS puede observar políticas y correlacionar, sin apropiarse de tensores.

### Flujo de escritura propuesto

- El runtime notifica un chunk que va a salir de la ventana, aún disponible para procesarse.
- FWEM captura las representaciones necesarias, concatena embeddings de fast weights y solicita un forward causal al modelo.
- FWP calcula ΔW1/ΔW2; la actualización se prepara en staging.
- Validar dimensiones, valores finitos, versión de estado y cancelación.
- Publicar ambas matrices de forma atómica; ante error, mantener intacta la versión anterior.
- El runtime puede continuar su política normal de KV eviction. FWEM no retiene ni libera páginas.

### Flujo de lectura propuesto

- Tras el hidden state de decode, gate decide token normal o memory read.
- Si lee, proyectar query, evaluar MLP residual y memory projection.
- Insertar memory token continuo como input de la siguiente iteración.
- Respetar límites y devolver control al sampler normal.
- Un memory token no modifica el estado episódico.

## 5. Fases de integración

- **TF0 — coordinación API:** acordar con mantenedores el lifecycle observer y el model hook mínimo. Issue #11092 es el hilo de observabilidad; no asumir que cubre hidden-state/input injection.
- **TF1 — observer-only:** eventos de sesión, prompt identity, chunk eviction, pins, pool/tier generation y reclaim. Ningún cambio de decisión de eviction.
- **TF2 — FWEM standalone:** implementar core Rust y fixtures, cargar un estado pequeño y probar write/read con hidden-state provider determinista fuera de TensorFold.
- **TF3 — model adapter experimental:** un único modelo/familia que exponga hidden states y embeddings continuos; activar FWEM sólo con checkpoint entrenado/compatible.
- **TF4 — differential validation:** comparar logits y output stream con memoria vacía (equivalencia al baseline dentro de tolerancia), y medir calidad con memoria no vacía; verificar continuidad de KV y resets.
- **TF5 — opt-in runtime:** sólo tras aceptación upstream, tests de cancelación/concurrencia y medición de coste end-to-end.

## 6. Pruebas necesarias

1. Chunk exacto enviado al writer antes de que TensorFold lo descarte; no duplicar ni omitir tokens.
2. Reanudación de prefijo y prompt rewrite no vuelven a escribir dos veces el mismo chunk.
3. Escritura fallida/NaN/Inf deja matrices previas intactas.
4. Lectura gate off reproduce el camino normal.
5. Lectura gate on inyecta un vector de dimensión correcta y mantiene el estado KV consistente.
6. Límite de 64 reads consecutivas y 128 por respuesta.
7. Reset/close de sesión libera el estado FWEM, no las páginas KV.
8. Concurrencia de sesiones no mezcla fast weights ni checkpoints.
9. Cancelación durante write/read no publica estado parcial ni memory token tardío.
10. Paged-KV observer no altera refs, pins, generation tickets ni reclaim.
11. Modelo, tokenizer, template, multimodal identity o hidden size incompatible => no attach / cache miss.
12. Baseline sin FWEM: logits y continuación comparados con tolerancia numérica predefinida.

## 7. Riesgos y limitaciones

- El observer #11092 sólo trata lifecycle read-only de Vulkan paged-KV según su título; no resuelve el hook de modelo FWEM.
- FWEM requiere una pasada del modelo sobre chunk + 10,240 weight embeddings en la configuración del paper. Puede ser un coste significativo de ingestión.
- El camino Vulkan paged-KV no implica que todos los modelos/familias tengan inputs continuos o hidden states accesibles.
- El checkpoint FWEM es estado neuronal potencialmente sensible; debe tener tenant isolation, cifrado, política de borrado y versionado.
- No se puede asumir compatibilidad de los pesos Qwen3.5-4B con otras familias TensorFold.
- El store canónico host de TensorFold y sus snapshots no deben confundirse con el estado neuronal FWEM.

## 8. Recomendación

Mantener el primer trabajo upstream en **observabilidad read-only** y abrir una discusión separada sobre los dos hooks de modelo (writer hidden-state pass y reader continuous-input injection). En paralelo, FWEM-RS debe demostrar su ciclo write/read con un provider de fixtures, sin TensorFold. No proponer aún control de eviction ni una nueva pool de páginas.

## 9. Estado de evidencia

- Source/design review: sí, basado en el expediente SGF-RS y los issues upstream citados.
- Implementación FWEM-RS: no.
- API model hook confirmada: no.
- Tests TensorFold: no.
- GPU/Vulkan/benchmarks: no.
- Maintainer acceptance: no.

Referencias:
- https://github.com/ashhart/TensorFold
- https://github.com/ashhart/TensorFold/issues/11092
- https://github.com/ashhart/TensorFold/issues/2444
- https://arxiv.org/abs/2612.27029
- https://github.com/robertosantosx2/sgf-rs/blob/main/docs/integrations/TENSORFOLD-ADAPTER.md
