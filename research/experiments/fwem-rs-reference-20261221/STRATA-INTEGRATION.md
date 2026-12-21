# FWEM-RS × Strata — informe independiente de integración

**Corte:** 2026-12-21  
**Target upstream:** https://github.com/Niko1221/Strata  
**Estado:** REVIEWED / DESIGN ONLY; no implementation or runtime validation.

## 1. Decisión ejecutiva

**Compatibilidad conceptual: alta. Complejidad de integración: alta.**

Strata es el candidato más cercano a una integración de FWEM dentro de un motor nativo GPU porque controla el forward path, el KV y el ciclo de ejecución. Sin embargo, FWEM no es un plugin de KV ni una política de eviction. Exige modificar el camino del modelo para:
- ejecutar el writer sobre chunk + embeddings de fast weights;
- obtener hidden states finales;
- calcular la gate durante decode;
- insertar memory tokens continuos como siguiente input.

La integración debe ser opt-in, por modelo/arquitectura y con checkpoints FWEM independientes por sesión. No tocar el scheduler ni la propiedad física de KV.

## 2. Estado upstream

La última consulta de commits de upstream Niko1221/Strata muestra movimiento el 21-12-2026; entre los commits recientes figuran cambios de release a **Strata 0.2.37 / engine 0.1.89**, correcciones CUDA/HIP y el cambio para usar Vision CPU por defecto en GPUs discretas NVIDIA con menos de 23 GB. SHA reciente observado: 7c98495a367b22cd968bb46f0a474058dbaf377b (control Qwen4/vision). Esto actualiza el ancla documental anterior del 20-12; no constituye revisión completa del árbol de inferencia FWEM ni una aceptación upstream.

El expediente Strata de LEONES ya separa seis líneas de trabajo (KVarN, Adaptive DMA, WYN, Oracle, ColdStore, KV tiering/CoRE-APP) y exige reconciliar contribuciones sobre el mainline actual antes de proponer PRs. FWEM debe ser otra línea independiente, no mezclarse con los PRs de DMA/KV ni con el trabajo de scheduler.

## 3. Dónde encaja FWEM

| FWEM-RS | Strata | Regla |
|---|---|---|
| Estado W1/W2 por sesión | Session/conversation lifecycle | Memoria episódica aparte de KV/checkpoint. |
| Writer input | Hidden states del forward path y embeddings de pesos | Necesita un path causal que procese chunk y weight embeddings. |
| FWP | Backend de operaciones tensoriales / CUDA | Implementar sólo después de un oracle CPU y contrato de precisión. |
| Gate | Hidden state final por paso de decode | Routing previo a sampler; default off. |
| Memory head | Input embedding path | Aceptar vector continuo; no convertir a token ID. |
| Estado persistente | Session checkpoint independiente | Identidad de modelo, tokenizer, template, RoPE, capa/arquitectura y versión del head. |
| KV cache | Strata native KV lifecycle | No serializar fast weights como KV ni cambiar formato/allocator. |

### Interacción con modelos híbridos

Strata ejecuta arquitecturas con distintos estados: atención KV, recurrente/GDN, PLE u otros componentes por capa. FWEM se añade como un sistema episódico externo a esos estados. El adapter debe declarar si su hook opera sobre hidden state final del modelo completo o requiere puntos específicos por arquitectura. No debe tratar recurrent state como KV ni asumir que todas las capas participan del mismo modo.

## 4. Arquitectura recomendada

- **FWEM-RS CPU oracle:** fuente normativa para ecuaciones, estado, serialización, límites y fixtures.
- **Strata FWEM backend:** módulo opcional del motor que ejecuta proyecciones, MLP, FWP y reader en el backend disponible.
- **Session memory manager:** crea y destruye un estado FWEM por sesión/tenant; aplica atomic publication y version fencing.
- **KV remains native:** Strata continúa gestionando K/V, pins, copies, checkpoints y reclaim.
- **SGF/CoRE/APP remain orthogonal:** SGF observa; CoRE/APP no deciden el contenido de los fast weights ni pueden liberar un estado FWEM activo.

El write event debe producirse en la transición de contexto activo a contexto desalojado. El chunk no puede ser liberado antes de que la escritura se confirme. Si FWEM falla, la política segura es conservar el estado anterior y continuar con el comportamiento nativo (o rechazar explícitamente la opción FWEM), nunca descartar el único original antes del commit.

## 5. Plan por fases

- **ST0 — source audit:** pin exacto de mainline Strata y mapear model forward, hidden-state taps, input embedding path, session lifecycle y checkpoint APIs en las familias candidatas.
- **ST1 — standalone oracle:** G0–G4 de FWEM-RS, con dimensiones reducidas y fixtures numéricos.
- **ST2 — C++/CUDA interface RFC:** definir descriptor de estado, dtype, strides, ownership, async lifetime, error propagation, generation, cancelación y no-throw/failure semantics.
- **ST3 — read-only model instrumentation:** capturar hidden states y eventos de chunk/session sin alterar outputs ni KV. Comparar contra baseline.
- **ST4 — writer experimental:** una sola familia/modelo con pesos compatibles; escritura atómica en memoria separada; no eviction control.
- **ST5 — reader experimental:** gate + memory head + continuous input; medir token-level parity con gate off y calidad con gate on.
- **ST6 — opt-in end-to-end:** test de multi-turn, reset, cancellation, concurrent sessions, memory isolation y failure recovery.
- **ST7 — GPU performance:** sólo después de paridad, medir coste de write/read, VRAM por sesión, TTFT, decode p50/p95 y throughput.

No empezar ST3/ST4 hasta identificar un hook estable y una fuente de hidden states con lifetime definido. No abrir un PR que modifique a la vez FWEM, Adaptive DMA, KVarN o scheduler.

## 6. Pruebas y gates

1. Hidden-state shape y secuencia de posiciones correcta para writer.
2. El chunk escrito coincide exactamente con el contexto que abandona la ventana; no doble write.
3. Atomic update de W1/W2; errores CUDA/NaN/Inf no dejan estado parcial.
4. Gate off reproduce el baseline; gate on sólo altera el camino tras una lectura válida.
5. Memory token mantiene hidden size, dtype y RMS compatible con embeddings del modelo.
6. Límite de lecturas 64 consecutivas/128 por respuesta.
7. Compatibilidad estricta de checkpoint por modelo, tokenizer, template, RoPE, capa y versión de FWP.
8. Aislamiento de sesiones/tenants, reset y cierre.
9. Cancelación durante transfer/compute no publica estado tardío.
10. Memoria FWEM no modifica conteo ni vida de KV.
11. Modelos híbridos: no mezclar KV, GDN/recurrent state y memoria episódica.
12. Con gate off, comparación de logits/continuación con baseline dentro de tolerancia definida.

## 7. Riesgos específicos

- El checkpoint publicado se entrenó para Qwen3.5-4B; no debe usarse en Strata/Qwen4 por similitud de hidden size o familia.
- Las capas recurrentes/híbridas pueden requerir una definición explícita de qué hidden state entra al writer y al gate.
- FWP del paper usa atención completa sobre 10,240 estados de neurona; el coste y la presión de VRAM deben estimarse y medirse, no asumirse pequeños.
- La escritura de chunks puede alargar prefill/eviction; decode más barato no garantiza menor TTFT ni menor latencia total.
- Los cambios de backend deben mantener CPU/no-CUDA compatible y errores de operaciones asíncronas propagados.
- El estado FWEM puede contener información personal codificada; requiere política de borrado, aislamiento y protección de checkpoints.

## 8. Recomendación

Strata es el mejor candidato para una futura integración nativa GPU, pero no para empezar con control de cache. Primero cerrar FWEM-RS standalone y un RFC de hooks. Después un prototipo observer-only del model forward; sólo entonces writer/reader opt-in sobre una familia concreta. Mantener el trabajo completamente separado de los PRs de KVarN, DMA, WYN, Oracle y ColdStore.

## 9. Estado de evidencia

- Mainline movement audit: sí, commits recientes del 21-12-2026.
- Model hook compatible: no confirmado.
- FWEM-RS implementation/training: no.
- Strata build/tests for FWEM: no.
- CUDA inference/performance/quality: no.
- Maintainer acceptance: no.

Referencias:
- https://github.com/Niko1221/Strata
- https://github.com/robertosantosx2/LEONES/blob/main/docs/subprojects/Strata/STRATA-MAINLINE-RECONCILIATION-2026-12-20.md
- https://github.com/robertosantosx2/sgf-rs/blob/main/docs/integrations/STRATA-ADAPTER.md
- https://arxiv.org/abs/2612.27029
