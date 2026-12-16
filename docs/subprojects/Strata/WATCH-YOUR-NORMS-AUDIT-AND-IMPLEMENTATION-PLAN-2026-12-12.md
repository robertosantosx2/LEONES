# Strata — Watch Your Norms: auditoría, diseño de integración y plan de validación

**Fecha de corte:** 2026-12-12  
**Tipo:** investigación documental y preparación de desarrollo; no es una implementación ni una validación de runtime.  
**Proyecto de evidencia:** LEONES / `docs/subprojects/Strata/`  
**Repositorio de desarrollo:** [`robertosantosx2/Strata`](https://github.com/robertosantosx2/Strata)  
**Upstream objetivo:** [`Niko1221/Strata`](https://github.com/Niko1221/Strata)  
**Propuesta:** `feat(qwen4): add Watch Your Norms MoE Top-K calibration`

## 1. Resumen ejecutivo

Esta auditoría estudia si Strata puede incorporar **Watch Your Norms** (también denominado `token_alpha` en la propuesta de referencia): una calibración de los pesos de expertos MoE en tiempo de inferencia cuando el número de expertos seleccionados (`r`) difiere del número con el que se entrenó el modelo (`k_train`).

**Conclusión:** no se ha encontrado una implementación explícita de Watch Your Norms / `token_alpha` en las rutas de Strata examinadas. Sí existe infraestructura de routing Top-K, softmax y normalización que ofrece un punto de integración razonable, especialmente en Q4Lite/Qwen4. La integración no debe tratarse como un cambio aislado de una línea: hay rutas normales y fusionadas, MTP, buffers dimensionados por K y backends distintos que deben auditarse.

**Decisión recomendada: GO condicionado** para una implementación experimental acotada a Qwen4-35B-A3B en Q4Lite, con comportamiento por defecto idéntico al actual. No declarar soporte general para todas las familias MoE hasta completar una matriz independiente por arquitectura y backend.

Este documento es el primer entregable documental. No afirma que el código esté implementado, que los tests hayan pasado ni que el rendimiento haya mejorado.

## 2. Estado de los repositorios y estrategia de trabajo

### 2.1 LEONES ya contiene un expediente Strata

Se reutiliza el expediente existente `docs/subprojects/Strata/`; no se crea una segunda copia documental paralela. Ya incluye campañas MSI de Qwen4-35B-A3B e Inkling 2 Mini y reglas de trazabilidad para modelos, formatos, hashes, builds e inferencia.

### 2.2 Fork y upstream

En la consulta del 2026-12-12:

| Repositorio | Rama | SHA observado | Observación |
|---|---|---|---|
| `Niko1221/Strata` | `main` | `7db50583baa0cb355bcb156cd51651260c771546` | Upstream de referencia; base de la auditoría |
| `robertosantosx2/Strata` | `main` | `c234774038d1c9249cb33637d27b895d47b39786` | Fork con retraso respecto al upstream consultado |
| `robertosantosx2/LEONES` | `main` | `b52066674c602dee7f12b0b72d664ee2c8d611f8` | Expediente y evidencia |

El fork Strata no está sincronizado con el upstream observado: el SHA de su `main` es anterior al SHA de `Niko1221/Strata/main`. Antes de abrir el PR de implementación habrá que sincronizar/rebasar una rama de trabajo sobre el upstream vigente, sin reescribir ni mezclar los PRs anteriores.

El usuario no tiene permisos de escritura en el upstream; el flujo será fork → rama aislada → PR hacia `Niko1221/Strata:main`. Los PRs existentes del fork, incluidos los trabajos históricos de GGUF ColdStore/CUDA Managed Memory y el PR abierto de instrumentación KV, no se deben mezclar con esta iniciativa.

### 2.3 Política de trabajo

- GitHub primero: auditoría, documentación, revisión de diffs, CI y preparación del PR.
- MSI solo para pruebas que requieran CUDA/SM86 o una ejecución real no reproducible en CI.
- No ejecutar benchmarks pesados de Qwen4-35B-A3B en la RTX 3050 Laptop de 4 GiB.
- Preservar cada experimento, rama, evidencia y SHA; no sobrescribir campañas anteriores.
- Separar con claridad pruebas sintéticas, unitarias, compilación, CUDA Graph, inferencia funcional y benchmarks.

## 3. Qué hace Watch Your Norms

En un MoE con probabilidades de router (p_i), sea (S_r) el conjunto de los (r) expertos elegidos en inferencia y (S_k) el conjunto de los (k_{train}) expertos de mayor probabilidad que corresponden al régimen de entrenamiento. La calibración por token es:

[
\alpha_{token} =
\frac{\sum_{i\in S_r} p_i}
     {\sum_{i\in S_k} p_i}
]

Si el router usa pesos Top-r renormalizados, los pesos calibrados quedan:

[
w_i^{cal} =
\frac{p_i}{\sum_{j\in S_r}p_j}\,\alpha_{token}
=
\frac{p_i}{\sum_{j\in S_k}p_j},
\quad i\in S_r
]

La segunda forma permite implementar la operación directamente cambiando el denominador de normalización a la masa Top-`k_train`, sin calcular necesariamente un factor adicional por separado. Esta equivalencia presupone que el router parte de la misma distribución softmax y que el camino actual normaliza los pesos Top-r.

Propiedades que debe preservar una implementación correcta:

1. Si `r == k_train`, el resultado debe ser identidad respecto al router normal actual, dentro de tolerancias FP32.
2. Si `r < k_train`, los pesos de los expertos elegidos conservan la escala de masa Top-`k_train` en lugar de volver a sumar uno.
3. Si `r > k_train`, el denominador sigue siendo la masa Top-`k_train`; no se debe usar accidentalmente la masa Top-r.
4. La corrección afecta exclusivamente a los expertos enrutados.
5. El shared expert no debe multiplicarse por `alpha_token` ni incluirse en las sumas Top-K.
6. La semántica debe ser explícita cuando `norm_topk=false`; no aplicar la fórmula de pesos renormalizados por analogía sin demostrar equivalencia.

La técnica no cambia los logits ni el orden de selección de expertos: calibra la escala de los pesos seleccionados respecto al régimen de entrenamiento.

## 4. Auditoría estática de Strata

### 4.1 Punto principal: Q4Lite router

Archivos examinados en el upstream:

- [`q4_glue.hpp`](https://github.com/Niko1221/Strata/blob/7db50583baa0cb355bcb156cd51651260c771546/engine/src/q4lite/q4_glue.hpp)
- [`q4_glue.cu`](https://github.com/Niko1221/Strata/blob/7db50583baa0cb355bcb156cd51651260c771546/engine/src/q4lite/q4_glue.cu)
- [`q4_engine.cu`](https://github.com/Niko1221/Strata/blob/7db50583baa0cb355bcb156cd51651260c771546/engine/src/q4lite/q4_engine.cu)

La interfaz GPU de Q4Lite expone una operación `route_topk(..., top_k, norm_topk, ...)`. El kernel de routing calcula softmax FP32 sobre los logits de expertos, selecciona Top-K y acumula la suma de las probabilidades elegidas. Con `norm_topk` activo, divide cada probabilidad seleccionada por la suma Top-K. Esta operación es estructuralmente compatible con la calibración propuesta.

Para la variante calibrada, el denominador de los pesos debe ser la masa Top-`k_train`, manteniendo el índice de selección Top-`r`. Es imprescindible que `k_train` se conserve desde la configuración original del modelo, antes de cualquier override de K de inferencia.

### 4.2 Shared expert

En Q4Lite, la combinación MoE separa la suma de expertos enrutados del término shared expert. La forma observada es conceptualmente:

[
y = \sum_{j=1}^{r} w_j\,y_{e_j} +
\sigma(g_{shared})\,y_{shared}
]

Por tanto, el cambio debe limitarse a `w_j`. El término shared expert debe quedar bitwise/numéricamente idéntico al camino anterior, salvo las diferencias de orden de ejecución que ya existan.

Referencia: [`q4_glue.cu`](https://github.com/Niko1221/Strata/blob/7db50583baa0cb355bcb156cd51651260c771546/engine/src/q4lite/q4_glue.cu).

### 4.3 Router fusionado

- [`q4_router.cu`](https://github.com/Niko1221/Strata/blob/7db50583baa0cb355bcb156cd51651260c771546/engine/src/q4lite/q4_router.cu)
- [`q4_engine.cu`](https://github.com/Niko1221/Strata/blob/7db50583baa0cb355bcb156cd51651260c771546/engine/src/q4lite/q4_engine.cu)

Strata dispone de una ruta de router fusionada que combina operaciones que en el camino normal aparecen separadas (proyección del gate, cálculo de gate shared y selección/normalización). La auditoría final de implementación debe verificar que el modo calibrado no salte esta ruta ni reciba pesos ya normalizados de forma incompatible. Las alternativas aceptables son implementar la misma semántica en el kernel fusionado o seleccionar explícitamente el camino no fusionado cuando la calibración está activa. La elección se hará con medición y prueba, no por suposición.

### 4.4 MTP / speculative decoding

- [`q4_mtp.cu`](https://github.com/Niko1221/Strata/blob/7db50583baa0cb355bcb156cd51651260c771546/engine/src/q4lite/q4_mtp.cu)

MTP contiene una ruta de ejecución propia y referencias al router Q4Lite. Hay que determinar si el drafter usa la misma configuración de expertos y el mismo contrato de normalización que el modelo target. Si aplica MoE, la calibración debe propagarse coherentemente; si una ruta MTP no admite el modo, debe rechazarlo o documentar un fallback explícito, nunca degradar silenciosamente a otra semántica.

### 4.5 Backends y familias relacionadas

La cobertura no termina en CUDA:

- SYCL Q4Lite: `engine/src/q4lite/sycl/port/sycl/q4_sy_glue.cpp` y el port compartido de glue. Se requiere revisar si el código se deriva automáticamente o mantiene una copia divergente.
- Metal: `engine/metal/kernels/prompt.metal` y sus llamadores. Su router tiene una implementación propia; no asumir paridad por compartir nombres.
- CUDA/HIP: el código Q4Lite usa guards CUDA/HIP, pero la compilación y semántica de ambos targets deben comprobarse por separado.
- Otros routers: `engine/src/kernels/cuda/native_router.cu` contiene rutas especializadas de otras familias. No asumir que Q4Lite cubre Qwen3, Ling, o todos los MoE.

### 4.6 No equivalencia con skip-tau / ALF-LB

Strata contiene lógica `skip-tau` en Ling32. Esa función no equivale a Watch Your Norms: opera sobre una política distinta de descarte/redistribución y el router ALF-LB puede usar scoring distinto del softmax Top-K aquí descrito. No reutilizar ni renombrar `skip-tau` como calibración `token_alpha`.



## 4.7 Ruta nativa optimizada Qwen4 (STRATA_Q4_OPT)

La revisión ampliada detectó una ruta adicional que debe considerarse parte del alcance Qwen4:

- [`native_router.cu`](https://github.com/Niko1221/Strata/blob/7db50583baa0cb355bcb156cd51651260c771546/engine/src/kernels/cuda/native_router.cu) contiene `route_topk_logits<NE,K>` bajo `STRATA_Q4_OPT`. Para la forma Qwen4 256/8, selecciona Top-K directamente sobre logits y aplica softmax solo a los K logits seleccionados. Esto reproduce la selección y la normalización Top-K estándar sin calcular la softmax completa sobre los 256 expertos.
- [`q4_opt.hpp`](https://github.com/Niko1221/Strata/blob/7db50583baa0cb355bcb156cd51651260c771546/engine/include/strata/core/q4_opt.hpp) habilita `q4_router_fast(256, 8)` en el build Q4Lite cuando la optimización está activa.
- [`layer.cpp`](https://github.com/Niko1221/Strata/blob/7db50583baa0cb355bcb156cd51651260c771546/engine/src/core/layer.cpp) usa esta ruta para el router del modelo core; la ventana batched evita esa ruta y vuelve a un camino genérico cuando el router nativo está activo.
- [`mtp.cpp`](https://github.com/Niko1221/Strata/blob/7db50583baa0cb355bcb156cd51651260c771546/engine/src/core/mtp.cpp) tiene una rama Qwen4-opt equivalente para MTP y posteriormente combina expertos enrutados con el shared expert por separado.

**Implicación matemática:** el router optimizado actual normaliza solo los logits seleccionados Top-K. Eso es correcto para el régimen actual `r == k_train == 8`, pero no basta para `r != k_train`: necesita obtener la masa relativa de Top-`k_train` respecto al softmax global. Dado que el denominador global se cancela en el cociente, puede calcularse establemente como:

[
\alpha = \frac{\sum_{i\in Top-r} e^{z_i-m}}
                 {\sum_{j\in Top-k_{train}} e^{z_j-m}}
]

con (m) común (por ejemplo, el máximo global o un máximo común a ambos conjuntos). Para producir los pesos finales (w_i=e^{z_i-m}/\sum_{Top-k_{train}}e^{z_j-m}), el kernel debe acumular al menos la suma Top-`k_train`, sin perder la selección de los `r` expertos que realmente se ejecutarán. No se debe limitar el cálculo a los `r` logits seleccionados.

Esto convierte el router nativo optimizado en una ruta obligatoria de la implementación, no en un detalle opcional. Deben cubrirse los caminos genérico y optimizado, tanto en el modelo target como en MTP. Para `r > k_train`, la reducción de masa Top-`k_train` debe incluir los mejores `k_train` logits, aunque se ejecuten más expertos.

## 4.8 Fuente de `k_train` en el manifest

[`q4_manifest.hpp`](https://github.com/Niko1221/Strata/blob/7db50583baa0cb355bcb156cd51651260c771546/engine/include/strata/q4lite/q4_manifest.hpp) lee actualmente:

- `num_experts` → `c.n_exp`
- `num_experts_per_tok` → `c.top_k`

Esto confirma que el manifest Qwen4 contiene un origen natural para el K de entrenamiento. La implementación debe preservar ese valor como `k_train` antes de introducir cualquier override de K de inferencia. No basta con reutilizar `c.top_k` para ambos significados una vez que exista un K runtime distinto.

La auditoría aún debe rastrear cómo se construyen y comparten estos valores entre Q4Lite, core router, MTP y configuración CLI; el hallazgo del campo de manifest no demuestra por sí solo que todas las rutas consuman el mismo objeto de configuración.




## 4.9 K de ejecución y dimensiones de buffers

La revisión de callers confirma que cambiar `r` no es únicamente un parámetro del router:

- Q4Lite engine deriva `P = N * c.top_k` y dimensiona scratch/output de expertos con `c.top_k` (por ejemplo `gu`, `act`, `ye`, índices y pesos).
- Q4Lite MTP vuelve a dimensionar buffers y grupos con `c.top_k`; su ruta SYCL mantiene el mismo contrato.
- El router nativo Qwen4-opt está actualmente especializado para `[n_tok,256]` → `[n_tok,8]`; la API `native_router_topk_logits` no recibe `r` y su kernel está instanciado como `route_topk_logits<256,8>`.
- `q4_router_fast` solo se activa para la forma 256/8.

Por tanto, el soporte real de `r=4` o `r=16` requiere propagar `r` a todos los buffers, agrupadores, expertos y combinadores, y generalizar o seleccionar instancias adecuadas del router nativo. Una implementación que solo cambie el bucle Top-K pero deje los buffers dimensionados con el K original puede provocar escrituras fuera de límites, lecturas de pesos/índices incorrectos o trabajo extra de expertos.



La selección de rutas también impone límites concretos en el upstream auditado:

- El router fusionado Q4Lite declara soporte para `top_k <= 16` (además de sus límites de E, D y N).
- El kernel de expertos fusionado `moe_experts_fused_ok` exige exactamente `top_k == 8`; para otros valores debe activarse el camino no fusionado ya existente.
- El router nativo Qwen4-opt core se activa solo para 256 expertos / K=8; con `r != 8` el caller puede caer en el router genérico. El modo calibrado debe comprobar y garantizar ese fallback, no depender accidentalmente de la variable de entorno o de la compilación.

Esto sugiere un camino incremental seguro: mantener el kernel nativo 256/8 para la identidad `r == k_train == 8`, y enrutar los valores distintos por una ruta genérica calibrada, siempre que los buffers y el resto de la ejecución usen el mismo `r`. La calibración para K=8 con `k_train=8` es identidad y no necesita alterar el fast path.

El primer PR debe decidir si:
- `r` se vuelve una propiedad runtime de cada sesión/engine y todos los recursos se reservan para `r`; o
- se reserva una capacidad máxima fija y se pasa el K efectivo por llamada.

No asumir que el K del sampler de generación es el K del router MoE: son conceptos distintos. Tampoco reutilizar el `top_k` de sampling como opción de expertos.


## 5. Alcance inicial propuesto

**Primera implementación limitada:** Qwen4-35B-A3B en las rutas GGUF/native y Q4Lite, con prioridad de validación MSI sobre el mismo GGUF IQ3_XXS ya medido.

Fuera del alcance inicial:

- Soporte universal de todas las arquitecturas MoE.
- Cambios a ALF-LB, Ling32 o routers sigmoid/group-scoring.
- Cambios en el shared expert.
- Cambios en entrenamiento o pesos del modelo.
- Activación por defecto.
- Afirmaciones de mejora general de calidad o rendimiento sin evaluación independiente.

El modelo de referencia Qwen4-35B-A3B utiliza 256 expertos enrutados y Top-8, además de shared expert separado según la configuración estudiada. La configuración original del modelo debe ser la fuente de `k_train=8`; no codificar 8 como constante global ni deducirlo de `r`.

## 6. Interfaz de configuración propuesta

Nombres provisionales, sujetos a las convenciones CLI/config existentes que confirme la auditoría:

- `--moe-top-k R`: número de expertos seleccionados en inferencia (si Strata ya dispone de una opción equivalente, reutilizarla; no duplicarla).
- `--moe-topk-norm-calibration none|token_alpha`: modo de calibración; default `none`.
- `k_train`: derivado de la configuración original del modelo y preservado antes de cualquier override de inferencia. Solo añadir un override explícito si existe un caso de uso verificable y se define su validación.

Validaciones de configuración:
- `k_train > 0`, `r > 0`, `r <= num_experts`.
- La calibración exige un router compatible y una semántica de normalización definida.
- Si falta `k_train`, el modo `token_alpha` debe fallar con un mensaje claro; no inferirlo de `r`.
- `none` debe mantener el comportamiento actual y los defaults de los manifests.
- Rechazar combinaciones incompatibles con MTP/backends si no hay implementación coherente.

## 7. Diseño técnico recomendado

1. **Separar configuración entrenada y configuración de ejecución.** Introducir un campo inmutable `k_train` obtenido de la metadata original del modelo y conservar `r` como K de ejecución.
2. **Definir el contrato de routing.** Especificar si el kernel recibe logits, probabilidades softmax o pesos normalizados; definir explícitamente `norm_topk=false`.
3. **Implementar una referencia host FP64/FP32.** Esta será el oráculo para los tests sintéticos.
4. **Implementar CUDA/HIP.** Para `token_alpha`, seleccionar Top-r y calcular también la masa Top-`k_train`. Evitar CPU sync y asignaciones por token; no introducir operaciones incompatibles con CUDA Graph.
5. **Actualizar router fusionado.** Igualar exactamente la semántica del camino normal; si no es posible inicialmente, usar fallback controlado.
6. **Preservar shared expert.** No modificar su gate, escala ni suma.
7. **Propagar a MTP.** Aplicar el mismo contrato o rechazar explícitamente la combinación.
8. **Portar SYCL/Metal o limitar el soporte.** No anunciar soporte backend si solo existe en CUDA.
9. **Exponer CLI/config y documentación.** Default `none`, mensajes de incompatibilidad y registro de `r`/ `k_train`.
10. **Añadir pruebas de regresión y benchmarks.** Comparar el camino base y calibrado con idénticos logits, selección y semillas.

## 8. Matriz de pruebas obligatoria

| ID | Caso | Criterio de aceptación |
|---|---|---|
| T01 | `r == k_train` | Identidad con el router actual dentro de tolerancia FP32 |
| T02 | `r < k_train` | Pesos iguales a (p_i / mass_{k_train}) para los expertos Top-r |
| T03 | `r > k_train` | Denominador sigue siendo (mass_{k_train}), no (mass_r) |
| T04 | Softmax estable | Logits extremos, empates, valores grandes/pequeños y no finitos controlados |
| T05 | Índices Top-r | Índices idénticos al router base para mismos logits |
| T06 | Shared expert | Término shared sin calibración ni cambio de escala |
| T07 | Default `none` | Salida y ruta de ejecución sin regresión |
| T08 | `norm_topk=false` | Semántica definida y testeada o combinación rechazada |
| T09 | CUDA Graph | Captura/replay sin CPU sync, allocations ni cambios de estado |
| T10 | Router fusionado | Paridad numérica con la referencia no fusionada |
| T11 | MTP | Coherencia target/drafter o rechazo explícito |
| T12 | HIP | Compila y pasa pruebas equivalentes cuando esté soportado |
| T13 | SYCL | Paridad o feature explícitamente no disponible |
| T14 | Metal | Paridad o feature explícitamente no disponible |
| T15 | Configuración inválida | `k_train=0`, `r=0`, `r>experts`, metadata ausente: error controlado |
| T16 | Multi-token / batch | Cada token calcula su propia masa y calibración |
| T17 | Determinismo | Mismo orden de selección y tolerancias reproducibles |
| T18 | Sanitizers | Sin OOB, race, uninitialized access ni errores detectables |
| T19 | Router nativo Qwen4-opt | Paridad con referencia para r<k_train, r=k_train y r>k_train |
| T20 | Core router / MTP | Mismo contrato de k_train y pesos en las rutas GGUF/native activas; Q4Lite separado |
| T21 | K runtime y buffers | Índices, pesos, scratch, agrupación y combine dimensionados para r |
| T22 | Qwen4-opt especializado | Generalización segura de 256/8 o fallback explícito para r != 8 |
| T23 | GGUF/native MSI baseline | Repetir 15,47/6,34 tok/s en el mismo GGUF IQ3_XXS antes de A/B y registrar variabilidad |
| T24 | K dinámico core native | K de sesión, native_moe, prefill, remote experts, doorbell y MTP coherentes para r=4/8/16 |
| T25 | Core router token_alpha | Paridad numérica K=4/8/16 y default none sin regresión |
| T26 | Prefill route/combine | Paridad de router 256x8 y combine dinámico; shared expert intacto |
| T27 | MTP | Target y drafter usan el mismo k_train/r y no evitan la calibración |
| T28 | CUDA Graph | Captura/replay repetidos sin host sync, asignaciones ni estado temporal incorrecto |
| T29 | A/B MSI | Mismo GSQ-RCO IQ3_XXS + pack + PLE; mediana, dispersión, calidad, prefill y decode

No marcar un test PASS hasta que exista comando, entorno, commit y salida verificable. Los tests no ejecutados deben figurar como NOT RUN o BLOCKED, no como PASS.

## 9. Evaluación de calidad y rendimiento

La evaluación funcional debe separar:

- Matemáticas y razonamiento cuantitativo.
- Programación y depuración.
- Instrucciones y seguimiento de formato.
- Español y tareas multilingües.
- JSON estricto y tool/function calling.
- Conversaciones largas y estabilidad de fin de turno.
- Calidad del draft MTP/speculative decoding, si está activado.

Para cada condición comparar al menos:
- baseline Top-8 sin calibración;
- Top-4 sin calibración;
- Top-4 con `token_alpha`;
- Top-16 sin calibración;
- Top-16 con `token_alpha`.

Mantener modelo, cuantización, prompt, seed, contexto, batch, KV, temperatura, límite de salida y hardware constantes. Reportar tasa de acierto/calidad, tokens/s, latencia, memoria y fallos. Las cifras del gist son resultados del autor en otra GPU/modelo/configuración y no son evidencia de Strata ni una expectativa de mejora garantizada.

La RTX 3050 Laptop de 4 GiB no es una plataforma apropiada para un benchmark completo del Qwen4-35B-A3B. Puede servir para pruebas de kernel aisladas y smoke tests pequeños, si el build y los artefactos disponibles lo permiten. Los benchmarks de modelo completo deberán ejecutarse en hardware con memoria suficiente o en CI/infraestructura externa reproducible.

## 10. Criterios de aceptación del PR de implementación

El PR hacia `Niko1221/Strata` solo se considerará listo cuando:

- La rama se base en un upstream actualizado y el diff no arrastre commits ajenos.
- La auditoría de todas las rutas afectadas esté cerrada.
- La opción por defecto `none` preserve el comportamiento existente.
- T01–T29 tengan estado y evidencia; cualquier limitación se declare.
- CUDA/HIP/SYCL/Metal se describan con exactitud: soportado, no soportado o fallback.
- Shared expert y MTP tengan cobertura explícita.
- CI relevante esté verde.
- Haya benchmark comparativo reproducible en hardware adecuado, o se explique por qué no se pudo ejecutar sin convertir estimaciones en resultados.
- El PR incluya enlaces LEONES a este informe y a los informes de validación.
- El título y el cuerpo describan el alcance real, sin prometer soporte universal.

## 11. Fases y entregables

### Fase 0 — Primer PR documental (este PR)

- Informe de auditoría, ecuación, alcance, riesgos y matriz de pruebas.
- Índice Strata en LEONES actualizado.
- Confirmación de repositorios, SHAs y flujo fork → upstream.
- Sin cambios de runtime y sin claims de tests de implementación.

### Fase 1 — Sincronización y auditoría exhaustiva

- Sincronizar el fork con upstream actual en una rama nueva.
- Auditar manifests/config Qwen4 y el origen de `k_train`.
- Rastrear todas las llamadas de router y los buffers dependientes de K.
- Revisar router fusionado, MTP, CUDA/HIP, SYCL y Metal.
- Publicar un diseño de implementación revisado antes de tocar kernels.

### Fase 2 — Implementación mínima

- Referencia matemática y tests host.
- Campo `k_train` + `r` de ejecución.
- CUDA/HIP en la ruta GGUF/native de Qwen4 usada por el benchmark MSI, con default `none`; Q4Lite queda como fase posterior separada.
- Tests T01–T08 y T15–T18.
- Router fusionado o fallback documentado.

### Fase 3 — Integración completa

- CUDA Graph, MTP, batch y backends.
- CI, sanitizers y regresiones.
- Docs CLI/config y ejemplos.
- Tests T09–T14.

### Fase 4 — Validación funcional y benchmark

- Smoke tests pequeños en MSI si son viables.
- Benchmark completo solo en GPU con memoria adecuada.
- Suite de calidad y reporte estadístico.
- Evidencias, hashes y entorno fijados en LEONES.

### Fase 5 — PR upstream

- Rebase final sobre `Niko1221/Strata/main`.
- Revisión del diff, CI y pruebas.
- Crear PR desde `robertosantosx2/Strata` a `Niko1221/Strata`.
- Mantener el PR abierto para revisión; no asumir aceptación ni merge.

## 12. Riesgos y mitigaciones

| Riesgo | Impacto | Mitigación |
|---|---|---|
| `k_train` se pierde al sobrescribir K | Calibración matemáticamente incorrecta | Campo separado, metadata original y tests |
| Router fusionado evita la calibración | Resultados distintos por tamaño de batch | Cubrir todas las rutas y comparar con oráculo |
| Shared expert escalado por error | Cambio de arquitectura efectiva | Test dedicado del término shared |
| Router Qwen4-opt calcula solo la masa Top-K ejecutada | Drafts inconsistentes | Auditoría target/drafter y rechazo explícito |
| SYCL/Metal divergentes | Soporte anunciado incorrectamente | Paridad o feature gating |
| `norm_topk=false` ambiguo | Pesos mal escalados | Definir semántica o rechazar |
| CUDA Graph y estado temporal | Corrupción o capturas inválidas | Sin sync/allocation; tests de captura/replay |
| Benchmark insuficiente | Claim de calidad no reproducible | Dataset/protocolo fijados y hardware adecuado |
| Fork desfasado | Conflictos o PR con commits extraños | Sincronizar upstream y comparar base/diff |
| Sobrecarga de alcance | PR difícil de revisar | Primera entrega Qwen4 GGUF/native aislada; Q4Lite será una integración posterior |

## 13. Fuentes primarias y antecedentes

### Código Strata (upstream)

- [Q4Lite glue header](https://github.com/Niko1221/Strata/blob/7db50583baa0cb355bcb156cd51651260c771546/engine/src/q4lite/q4_glue.hpp)
- [Q4Lite glue CUDA/HIP](https://github.com/Niko1221/Strata/blob/7db50583baa0cb355bcb156cd51651260c771546/engine/src/q4lite/q4_glue.cu)
- [Q4Lite engine](https://github.com/Niko1221/Strata/blob/7db50583baa0cb355bcb156cd51651260c771546/engine/src/q4lite/q4_engine.cu)
- [Fused Q4Lite router](https://github.com/Niko1221/Strata/blob/7db50583baa0cb355bcb156cd51651260c771546/engine/src/q4lite/q4_router.cu)
- [Q4Lite MTP](https://github.com/Niko1221/Strata/blob/7db50583baa0cb355bcb156cd51651260c771546/engine/src/q4lite/q4_mtp.cu)
- [Q4Lite SYCL port](https://github.com/Niko1221/Strata/tree/7db50583baa0cb355bcb156cd51651260c771546/engine/src/q4lite/sycl)
- [Metal prompt kernels](https://github.com/Niko1221/Strata/blob/7db50583baa0cb355bcb156cd51651260c771546/engine/metal/kernels/prompt.metal)
- [Native CUDA routers](https://github.com/Niko1221/Strata/blob/7db50583baa0cb355bcb156cd51651260c771546/engine/src/kernels/cuda/native_router.cu)
- [Ling32 routing / skip-tau](https://github.com/Niko1221/Strata/blob/7db50583baa0cb355bcb156cd51651260c771546/engine/src/ling32/ling32_layers.cu)

### Propuesta Watch Your Norms

- [Gist de referencia: implementación y fórmula](https://gist.github.com/namastex888/89d6b67857b793d7cd961258d286dedc)
- [SGLang issue #57122](https://github.com/sgl-project/sglang/issues/57122)

La issue de SGLang se encontraba en estado Backlog en la consulta de referencia. El gist contiene resultados comunicados por su autor en un entorno distinto; se consideran motivación y material de diseño, no validación independiente ni evidencia de rendimiento en Strata.

## 14. Estado de pruebas de este entregable

| Área | Estado | Motivo |
|---|---|---|
| Localización del expediente LEONES | PASS | Existe `docs/subprojects/Strata/` y se conserva |
| Identificación de fork y upstream | PASS | Repositorios y permisos consultados |
| Identificación de SHAs de ramas main | PASS | Consultados el 2026-12-12 |
| Lectura estática de puntos Q4Lite/MTP | PASS parcial | Fuentes principales revisadas; falta auditoría exhaustiva de callers y backends |
| Diseño matemático | REVIEW REQUIRED | Debe contrastarse con el contrato completo del manifest/router |
| Implementación | IN PROGRESS | Rama aislada de GGUF/native creada; ver sección 15 |
| Tests de kernel | ADDED / NOT RUN | Se añadieron tests de router, prefill route y combine; falta ejecutarlos |
| CUDA Graph / MTP / backends | PARTIAL / NOT RUN | MTP usa el router calibrado; falta prueba directa y CUDA Graph; SYCL/Metal rechazan el modo explícitamente |
| Benchmark de modelo | NOT RUN | La comparación A/B en MSI aún no se ha ejecutado |
| PR upstream | NOT READY | Depende de implementación y pruebas |

**Conclusión actualizada:** se ha iniciado la implementación de la ruta GGUF/native que ejecuta el modelo GSQ-RCO IQ3_XXS del MSI. Q4Lite sigue siendo una ruta distinta y no debe considerarse cubierta por este primer bloque de código. La funcionalidad todavía no está validada por compilación, tests ni benchmark.


## 15. Implementación iniciada en GitHub (2026-12-12)

**Rama:** [`research/watch-your-norms-qwen4-q4lite-2026-12-12`](https://github.com/robertosantosx2/Strata/tree/research/watch-your-norms-qwen4-q4lite-2026-12-12)

**Checkout en LEONES:** Git submodule `subprojects/Strata`, registrado en `.gitmodules` y fijado al commit de implementación. El submódulo sigue la rama de trabajo del fork, evitando duplicar todo el historial de Strata.

**Base:** upstream `Niko1221/Strata` commit `7db50583baa0cb355bcb156cd51651260c771546`.

**Commit inicial de implementación:** [`efd6caa`](https://github.com/robertosantosx2/Strata/commit/efd6caaa07b25084aee24724d8a56661f7ce9401).  
**HEAD actualizado tras añadir el contrato matemático, registrar su test en la suite GPU y corregir precisión del helper:** [`5b30e13`](https://github.com/robertosantosx2/Strata/commit/5b30e13204984e3efa25adfa6d1919cc401dc7bc).

### Código incorporado

- CLI `--moe-top-k` (separado del Top-K del sampler) y `--moe-topk-norm-calibration none|token_alpha`; default `none`; primera versión restringida a Qwen4 con 256 expertos y `k_train=8`, K runtime 1..32.
- Se conserva `k_train` por separado de `r` runtime en el estado de sesión.
- Router CUDA/HIP genérico: softmax sobre todos los expertos, selección de `max(r,k_train)`, pesos Top-r divididos por la masa original Top-`k_train`.
- Se desvían los fast paths nativos 256/8 y 512/10 cuando la calibración está activa y `r != k_train`; `r == k_train` conserva la ruta de identidad.
- Router propio de prefill adaptado para K runtime en las formas de 256 y 512 expertos; buffers de prefill y combine dimensionados con `r`.
- Combine dinámico para K distinto del K compilado, manteniendo el término shared expert separado y sin escalarlo con `token_alpha`.
- MTP core utiliza el mismo router calibrado y evita los routers nativos fijos cuando `r != k_train`.
- El combine nativo admite K runtime hasta el límite implementado; se añadieron casos K=4 y K=16.
- SYCL y Metal tienen rechazo explícito/stubs para no anunciar soporte que no está implementado. El camino peer/multi-GPU y remote expert cache queda rechazado para K runtime distinto en esta fase.

### Pruebas añadidas (todavía no ejecutadas)

- `router_top10_parity.cpp`: K=4/8/16, identidad K=8, forma Qwen4 256 expertos/Top-8, ruta de prefill y combine dinámico.
- `watch_your_norms.hpp` + `watch_your_norms_test.cpp`: contrato host-only para validar configuración, identidad K=8, masa conservada con K=4, K=16 y clamp 2^-14; registrado junto a los tests GPU en `engine/cmake/strata_gpu_engine.cmake` (no se compila por defecto en builds sin test suite).
- `native_moe_gated_test.cu`: nuevos casos K=4 y K=16.
- CMake enlaza el test de router con `strata_prefill` para cubrir el router de prompt.

### Estado de validación

| Validación | Estado |
|---|---|
| Diff/archivos en GitHub | PASS — rama aislada y basada en el SHA upstream indicado; 7 commits ahead, 0 behind al último chequeo |
| Compilación CUDA/HIP | NOT RUN |
| Tests de paridad router/prefill/combine | NOT RUN |
| Tests MTP | NOT RUN |
| CUDA Graph capture/replay | NOT RUN |
| Sanitizers / bounds / races | NOT RUN |
| MSI GSQ-RCO IQ3_XXS A/B | NOT RUN |

La implementación está en fase de desarrollo, no lista para revisión upstream. Antes del PR final hay que compilar, ejecutar los tests añadidos, cerrar la cobertura MTP/CUDA Graph y validar el mismo GGUF + pack + PLE en el MSI.

### Baseline MSI para la prueba definitiva

- Modelo: GSQ-RCO IQ3_XXS, GGUF trunk40 + pack nativo + PLE externa.
- Prefill histórico: **15,47 tok/s**.
- Decode histórico: **6,34 tok/s**.
- TTFT histórico: 7,97 s; prompt de 49 tokens; contexto 512; generación 320 tokens.
- El informe de la campaña está en [QWEN4-35B-A3B-GSQ-RCO-IQ3-XXS-MSI-2026-12-08.md](QWEN4-35B-A3B-GSQ-RCO-IQ3-XXS-MSI-2026-12-08.md).

El A/B previsto mantiene exactamente los mismos artefactos, configuración, prompts, semillas y límites: baseline Strata con K=8; WYN K=8 como control de identidad; WYN K=4 y K=16 como variantes. Las cifras históricas son referencia, no resultado de una nueva repetición.


## 16. Validación CUDA SM86 en MSI (2026-12-12)

**Entorno:** MSI Thin 15 B12UC, NVIDIA RTX 3050 Laptop (SM86, 4 GiB), CUDA build separado `~/build-strata-wyn-sm86`, geometría `q4_lite`, CUDA y tests activados.  
**Checkout:** `~/Strata-wyn-q4lite`, rama `research/watch-your-norms-qwen4-q4lite-2026-12-12`.  
**HEAD local durante la validación:** `f44be0b7c` (`fix(wyn): expose core headers to calibration test`). Este commit era local y estaba un commit por delante de la referencia remota conocida; no se afirma que estuviera publicado en GitHub en el momento de la prueba.

### Compilación y pruebas

La compilación previa de los targets `strata`, `watch_your_norms_test` y `router_top10_parity` terminó con código 0. Después se construyeron/verificaron los targets `strata`, `native_expert_parity`, `native_grouped_parity`, `native_expert_down_ref_test`, `shared_expert_parity`, `watch_your_norms_test` y `router_top10_parity`; Ninja informó `no work to do`.

CTest terminó con **6/6 PASS**, código de salida 0, en 16,38 s:

| Test | Resultado | Tiempo |
|---|---:|---:|
| `native_grouped_parity` | PASS | 9,48 s |
| `native_expert_down_ref_test` | PASS | 4,59 s |
| `shared_expert_parity` | PASS | 0,40 s |
| `watch_your_norms_test` | PASS | 0,00 s |
| `router_top10_parity` | PASS | 0,29 s |
| `native_expert_parity_q4ista_iq3_xxs_iq3_xxs` | PASS | 1,61 s |

El caso `native_expert_parity_q4ista_iq3_xxs_iq3_xxs` es una prueba sintética de paridad de kernels para la pareja de formatos IQ3_XXS/IQ3_XXS; no es una carga del modelo completo. `router_top10_parity` valida el oráculo del router, incluyendo la forma Qwen4 256 expertos / K_train=8, r=4/8/16, ruta de prefill, identidad y casos de empate. Las pruebas de expertos agrupados/down/shared validan componentes CUDA adicionales, no la inferencia end-to-end.

### Auditoría de dispatch tras las pruebas

La inspección de la rama confirma que `layer.cpp` y las dos rutas core de `mtp.cpp` evitan el fast path nativo Qwen4 256x8 cuando `router_top10_token_alpha_active(k)` es verdadero; el dispatch cae al router genérico calibrado. El camino de prefill llama a `prefill::route` con `k_train` separado de K runtime. Esto es coherente con el requisito de no usar la normalización Top-r del fast path cuando r difiere de K_train.

**Limitación de alcance:** el motor independiente `engine/src/q4lite/q4_engine.cu` sigue dimensionando buffers y grupos con `c.top_k` del manifest. Estos resultados no prueban WYN K=4/16 en ese motor independiente. La validación objetivo para el artefacto GSQ-RCO debe seguir el motor principal `strata` con geometría Q4Lite, y su selección real debe confirmarse mediante logs/runtime antes de cualquier A/B.

### Estado actualizado

| Validación | Estado |
|---|---|
| Compilación CUDA SM86 de targets principales/WYN | PASS |
| Contrato host de Watch Your Norms | PASS |
| Router CUDA/prefill y paridad K=4/8/16 | PASS |
| Paridad CUDA expertos agrupados/down/shared | PASS |
| Paridad sintética Q4ISTA IQ3_XXS/IQ3_XXS | PASS |
| MTP con ejecución real del modelo | NOT RUN |
| CUDA Graph capture/replay específico WYN | NOT RUN |
| Sanitizers / bounds / races | NOT RUN |
| Selección del motor principal vs ejecutable Q4Lite independiente en runtime | NOT VERIFIED |
| Inferencia funcional GSQ-RCO IQ3_XXS | NOT RUN |
| A/B Strata vs Strata+WYN | NOT RUN |

Los resultados elevan la implementación de “tests no ejecutados” a validación CUDA sintética satisfactoria, pero no demuestran todavía estabilidad end-to-end, mejora de calidad ni mejora de rendimiento.


## 17. Validación runtime K dinámico y control MTP (2026-12-13)

**Build/runtime:** MSI Thin 15 B12UC, RTX 3050 Laptop SM86 4 GiB; ejecutable principal `~/build-strata-wyn-sm86/strata`; checkout aislado `~/Strata-wyn-q4lite`; modelo Qwen4-35B-A3B GSQ-RCO IQ3_XXS, pack nativo, PLE y expert profile de la campaña MSI. Las ejecuciones fueron smokes cortos de 16 tokens, con prompt de 49 tokens, `--pool-workers 1`, `--prefill 128`, `--spec 2`, contexto 512, afinidad CPU 4-7, nice 10 e ionice 2/7. ADAPT_FETCH estaba activo; por tanto, estas corridas no constituyen un benchmark A/B controlado.

### Corrección del verifier para K runtime

El primer smoke K=4 había sido bloqueado por un guard en `engine/src/core/verify.cpp` que exigía que `ss.k` coincidiera siempre con el K compilado. La auditoría de buffers/planning/combine confirmó que el verifier usa K de sesión dinámico. Se añadió una excepción estrictamente acotada: solo permite K distinto del compilado cuando `ss.moe_token_alpha` está activo, `ss.k_train` coincide con el K compilado, el modelo tiene 256 expertos y `k_train=8`. Los checks de fused-GR y SSM permanecen intactos.

El cambio está aplicado localmente en `~/Strata-wyn-q4lite/engine/src/core/verify.cpp`, con `git diff --check` PASS y objeto compilado posterior al fuente. No se afirma que este cambio esté publicado en el remoto Strata.

### Smokes de inferencia

| Caso | Resultado | Observación |
|---|---|---|
| K=4 + `token_alpha`, 16 tokens | PASS, exit 0 | WYN anunció runtime K=4 / training K=8; verifier capturó ventana de 1 token sin error; 16 tokens decodificados. No se crearon ventanas de drafts y no hubo drafts aceptados (0/0). |
| K=8 + `token_alpha`, 16 tokens | PASS, exit 0 | WYN anunció identidad K=8 / training K=8; verifier capturó ventanas de 1, 3, 4 y 2 tokens sin error; 3 ventanas de drafts y 4/6 drafts aceptados (66,7 %). |

Métricas observadas (no comparables como benchmark por las condiciones de carga y variación de I/O):

| Métrica | K=4 calibrado | K=8 identidad |
|---|---:|---:|
| Prefill | 13,45 tok/s | 9,06 tok/s |
| Decode | 3,20 tok/s | 2,94 tok/s |
| TTFT | 4,43 s | 6,24 s |
| Drafts aceptados | 0/0 | 4/6 |

La aceptación MTP de K=8 confirma que al menos esa ejecución produjo drafts verificables y aceptados. La ejecución K=4 no produjo drafts; no se puede inferir de estos dos smokes que WYN cause la diferencia ni que mejore MTP. Se requiere investigar la generación/admisión de drafts y repetir con condiciones idénticas antes de extraer conclusiones.

### CTest posterior al cambio de verifier

Se ejecutó CTest global sobre `~/build-strata-wyn-sm86`: 525 tests registrados, código de salida 8, resumen de CTest `21% tests passed, 413 tests failed out of 525`. La salida contiene numerosos casos `Not Run` y fallos inmediatos `no such file or directory` / `Could not find executable`, porque el build aislado no contiene todos los binarios referenciados por el manifiesto CTest. Por tanto, este resultado global es **incompleto/no concluyente para regresión** y no debe atribuirse directamente al cambio WYN. Tampoco debe describirse como suite global aprobada.

Las cinco pruebas específicas de WYN y dependencias inmediatas aparecen como PASS en esa ejecución:
- `watch_your_norms_test`
- `router_top10_parity`
- `native_grouped_parity`
- `native_expert_down_ref_test`
- `shared_expert_parity`

Estas cinco pruebas cubren el contrato matemático, paridad de router y componentes CUDA de expertos; no sustituyen CUDA Graph, sanitizers ni una prueba MTP exhaustiva.

### Estado actualizado

| Validación | Estado |
|---|---|
| Verifier permite K runtime calibrado bajo guard acotado | PASS en smoke K=4 |
| Smoke funcional K=4, 16 tokens | PASS |
| Control de identidad K=8, 16 tokens | PASS |
| Captura/verificación CUDA Graph del verifier | PASS para las ventanas capturadas en estos smokes; replay sostenido/específico WYN aún NOT RUN |
| Aceptación real de drafts MTP | PASS parcial: K=8 aceptó 4/6; K=4 no generó drafts |
| Cinco tests focalizados WYN/dependencias | PASS |
| CTest global de 525 entradas | INCOMPLETE / NOT PASS: exit 8; binarios ausentes y tests no ejecutados |
| Sanitizers / bounds / races | NOT RUN |
| MTP comparativo K=4/K=8 con drafts consistentes | NOT RUN |
| A/B controlado de calidad/rendimiento | NOT RUN |

**Conclusión:** existe evidencia de inferencia funcional con K=4 calibrado y control K=8 identidad, además de aceptación MTP observada en K=8. No hay evidencia suficiente para afirmar mejora de calidad, rendimiento o aceptación MTP en K=4. El resultado global CTest refleja un build parcial y debe quedar explícitamente separado de las cinco pruebas focalizadas aprobadas.

## 17. Execution update — upstream WYN implementation evidence (2026-12-16)

The canonical implementation is now [Niko1221/Strata PR #9680](https://github.com/Niko1221/Strata/pull/9680), based on upstream `main`. Its current PR record reports:

- CUDA SM86 build of the engine and relevant test targets completed.
- Focused CTest suite: 6/6 passed.
- Runtime K=4 with token-alpha on the matched Qwen4-35B-A3B GSQ-RCO IQ3_XXS model and MTP artifacts: 23/40 proposed drafts accepted (57.5%).
- K=8 identity control: 22/41 proposed drafts accepted (53.7%).

These are functional/runtime observations, not a controlled quality or performance comparison. ADAPT_FETCH was active in both runs and memory pressure affected output-head placement. CUDA Graph-specific validation, sanitizers, broader backend testing, and controlled performance/quality evaluation remain outstanding.

The fork implementation branch and the earlier LEONES evidence remain useful provenance, but upstream PR #9680 is the contribution to review. Do not infer a general top-K guarantee: the implementation remains scoped to 256-expert models trained with K=8, with calibration default-off.
