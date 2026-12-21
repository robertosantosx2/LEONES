# Looped — RefractLoop v3: análisis e integración arquitectónica

**Fecha:** 2026-12-21  
**Estado:** investigación documental integrada; propuestas de combinación pendientes de validación.  
**Documento fuente:** paper2_refractloop_v3_public.pdf, 17 páginas, versión v3, diciembre de 2026.  
**SHA-256 del PDF recibido:** 6009387842ddccfe52c4c5ffb078f1ee402459521081e4ecdc77d5c2322f29c9.  
**Proyecto de referencia:** https://github.com/i-Qbu/singul/tree/main/research/r8-k2  
**Investigación Looped previa:** [v1](looped-optimizacion-es.md), [v2](looped-optimizacion-es-v2.md), y [Cortheon + LoopCD](cortheon_loopcd_research_en.md).

> Esta revisión conserva v1 y v2. No convierte resultados del artículo en resultados de LEONES. La fuente PDF original se conserva como artefacto de entrada de esta investigación; su hash permite identificar exactamente la versión analizada.

## 1. Dictamen ejecutivo

RefractLoop aporta una solución arquitectónica a un problema que la investigación Looped v2 dejaba abierto: cómo asignar profundidad recurrente de forma adaptativa sin que la profundidad de escritura de un token contamine la memoria KV que leerán los tokens siguientes.

Su idea central es separar dos operaciones que en un Transformer recursivo convencional suelen estar acopladas:

1. **Write path:** cada token escribe una única representación causal de base en memoria KV persistente, inmutable y de profundidad independiente.
2. **Read path:** uno o varios loops recurrentes leen esa memoria sin modificarla; pueden detenerse a distinta profundidad sin cambiar el historial KV que ven los tokens posteriores.

La separación elimina estructuralmente la penalización de historial KV bajo una secuencia fija y unas decisiones de salida prescritas. El artículo resuelve después la pérdida de calidad de la separación ingenua mediante lectura jerárquica coarse→fine→word, propagación de pesos parentales, límites causales aprendidos y FFN asimétricas.

**Recomendación LEONES:** incorporar RefractLoop como una nueva línea arquitectónica de investigación dentro de Looped, y priorizar una transferencia conceptual selectiva —no una reimplementación integral inmediata— hacia el retrofit Qwen4-35B-A3B Looped. Las primeras piezas que merecen prototipo son: memoria write-once/read-only, trazado por loop, selector de parada sin proyección de vocabulario, y atención jerárquica con pesos parentales. El router H-Net y la redistribución FFN requieren adaptación y entrenamiento; no son simples flags de runtime.

La oportunidad más potente es combinar:
- **RefractLoop** para evitar corrupción del historial y reducir filas de atención.
- **LoopCD** para detectar trabajo recurrente/generativo improductivo y decidir cuándo continuar o cortar.
- **Cortheon** para verificar el resultado completo y escalar a herramientas solo cuando el beneficio esperado supere su latencia.
- **2DSD/self-speculation** para solapar trabajo entre tokens y profundidad.
- **GSQ-RCO/quantización** para reducir coste de pesos y tráfico de memoria, sin confundirlo con las optimizaciones algorítmicas anteriores.

La función objetivo debe ser **coste total por tarea correctamente resuelta**, no tokens/s aislados ni FLOPs nominales.

## 2. Qué demuestra el artículo

### 2.1 Diagnóstico F/I/M/J: la externalidad entre tokens

El trabajo define cuatro evaluaciones exactas:
- **F:** profundidad uniforme fija; todos los tokens ejecutan dos loops y leen historial uniforme.
- **I:** expectativa de tabla independiente por posición; cada token se evalúa bajo historial de profundidad completa, ignorando los cambios que causaría su salida en tokens posteriores.
- **M:** ejecución cerrada real; cada token escribe su KV a la profundidad elegida y los tokens siguientes leen ese historial mixto.
- **J:** los tokens escriben como en M, pero todos leen y predicen forzados a profundidad 2.

La identidad exacta es:

M - I = (J - F) + (F - I) - (J - M)

El término J-F mide la penalización de historial KV. En el baseline recursivo compartido R3, esa penalización representa el 77,3% de M-I para el probe A y 79,9% para el probe G. Una ganancia que parece existir al evaluar cada posición de forma independiente puede convertirse en pérdida en generación cerrada.

El entrenamiento con cachés de profundidad mixta reduce el término de historial, pero empeora la calidad base uniforme (+0,39% bpb en el experimento citado). Por tanto, entrenar para tolerar historiales heterogéneos no resuelve gratis el problema.

### 2.2 Write-once, read-only KV

Un bloque causal inferior procesa cada token una sola vez y genera b_t. De ese estado se escriben una única vez las claves y valores persistentes. Los lectores recurrentes superiores no mutan esa memoria.

Consecuencia formal y experimental: para una secuencia fija y unas decisiones de salida prescritas, la profundidad de lectura de un token no modifica el estado persistente que leerán los siguientes. El artículo informa errores de aislamiento cero en los controles publicados.

**Matiz importante:** esto garantiza invariancia de memoria para secuencia/decisiones fijas; no prueba que una política dinámica de salida produzca la misma secuencia de tokens que otra política, ni garantiza por sí sola la calidad del modelo.

### 2.3 Jerarquía top-down y propagación parental

El lector de dos loops organiza el contexto en tres escalas:
1. **Coarse:** resúmenes de segmentos grandes.
2. **Fine:** resúmenes de segmentos menores anidados en los coarse.
3. **Word:** KV por token.

Loop 1 lee primero resúmenes coarse y después fine. Los pesos de atención parentales se propagan como sesgo logarítmico: + log α_p → + log β_s. Loop 2 usa esos pesos para sesgar la lectura a nivel de palabra.

La propagación parental es esencial: frente a una jerarquía que solo cuenta tokens, el artículo informa +0,6115% en bpb en el experimento controlado citado. La jerarquía no debe implementarse como simple pooling sin preservar la distribución de importancia aprendida por los padres.

### 2.4 Límites causales aprendidos tipo H-Net

El router usa dos canales (fine/coarse) basados en disimilitud coseno entre estados adyacentes normalizados, con suavizado EMA causal y una pérdida de ratio que evita colapso de límites. No utiliza reglas de puntuación, saltos de línea ni heurísticas específicas de idioma.

En las réplicas limpias a 4,51M parámetros elimina entre 91,18% y 93,77% de las filas de atención de Loop 1, dependiendo del dominio. A 15,84M, la ventaja frente a límites aleatorios no se mantiene de forma consistente: RefractLoop-Full queda por detrás de RandEMA en el agregado. Por ello, **la reducción de filas es sólida en las pruebas descritas; la superioridad universal de los límites aprendidos no lo es**.

El intento previo de gradientes contrafactuales de un solo token falló por gradientes grandes y colapso de límites; el método H-Net causal fue la solución documentada. No conviene reabrir el método fallido sin nueva hipótesis.

### 2.5 FFN asimétrica y parada sin proyección de vocabulario

La arquitectura final utiliza FFN estrecha en Loop 1 y ancha en Loop 2 (512/2048 canales a 4,51M; 1024/4096 a 15,84M). La salida temprana es barata y la capacidad grande se reserva para tokens que justifican el segundo loop.

El selector p1-free evita calcular una proyección completa al vocabulario para decidir si continuar. Se basa en el estado oculto de Loop 1 y entropías de atención jerárquica. El artículo reduce la sobrecarga del selector del 11,6–13,6% a aproximadamente 0,30% de FLOPs en la configuración estudiada.

La auditoría de 2 frente a 4 salidas justificó recortar el diseño a K=2 porque las salidas 3 y 4 no se seleccionaban en los presupuestos comparados.

## 3. Resultados y límites cuantitativos

### 3.1 Réplica limpia a 4,51M parámetros, contexto 512

Tres dominios, tres seeds (67/68/69), inicialización serializada:

| Resultado | Japonés | Inglés | Python document-shuffled |
|---|---:|---:|---:|
| Reducción de filas Loop 1 | 93,77% | 91,18% | 91,89% |
| Error de aislamiento KV | 0 | 0 | 0 |
| Fixed-2 vs Transformer igual número de updates | +3,52% | +4,37% | −14,24% |
| Fixed-2 vs Transformer con FLOPs de entrenamiento estimados igualados | +0,43% [0,21; 0,64] | +0,27% [−0,29; 0,84] | −18,53% |
| Dynamic 0,8B vs Fmix estático | +1,47% | +1,87% | +2,61% |

Los porcentajes positivos indican mejora relativa de bpb según la convención del artículo. El modelo obtiene ganancias internas de routing y segmentación en Python, pero pierde claramente frente al Transformer de 16 capas en calidad absoluta. La descomposición atribuye 34,30% de la brecha a identificadores que reaparecen y 82,18% a indentación profunda (indent ≥2). Esto es una advertencia directa para coding, repositorios y tareas que requieren copia exacta de símbolos o seguimiento sintáctico multi-hop.

### 3.2 Test sellado japonés

En un test sellado de 954 artículos y 1.055.502 tokens, sin recalibración posterior, Fixed-2 mejora 0,96% frente al baseline con FLOPs de entrenamiento estimados igualados. El routing dinámico a 0,8B mejora 1,46% frente a Fmix y 0,46% frente al Transformer de 1,0B con FLOPs de entrenamiento igualados.

### 3.3 Escala 15,84M y contexto 1024

La réplica formal de tres seeds sobre japonés obtiene:
- Fixed-2: +1,5484% [1,3260; 1,7709] frente al Transformer con coste de entrenamiento estimado igualado.
- Dynamic 0,8B: +1,4350% frente a Fmix y +1,0160% frente al Transformer 1,0B igualado.
- Aislamiento KV: 6/6 controles con error 0.
- Reversión importante: Full queda por detrás de RandEMA en el agregado (-0,4039% Fixed-2). No se debe afirmar que el router aprendido siempre supera a límites aleatorios.

### 3.4 Velocidad de pared

En una Tesla P40:
- A 4,51M: 2,8195× prefill y 1,6871× decode greedy de 128 tokens frente al Transformer comparador en la medición principal.
- A 15,84M: 4,001× prefill p05; decode libre de 128 tokens 1,291× frente al Transformer, pero 0,993× frente a Fixed-2; decode teacher-forced 1,114× frente a Fixed-2.
- A 15,84M, el halting continuo en generación libre llega a 44,12%.

Esto muestra por qué debemos separar la mejora de arquitectura fija de la ganancia marginal del halting: Fixed-2 puede ser ya mucho más rápido por la ruta de prefill más corta y la jerarquía; el routing dinámico no garantiza más velocidad en todos los escenarios de decode.

### 3.5 Escala exploratoria 96,70M

El apéndice presenta una única seed en A100, sin logs por artículo recuperados, sin intervalo de confianza recomputable, sin baseline de FLOPs de entrenamiento igualados y sin throughput de pared. Es un indicio de viabilidad, **no una demostración formal de escalado**.

### 3.6 Limitaciones explícitas

- No hay réplica con nuevos splits de corpus.
- No hay transferencia de un único checkpoint entre dominios.
- No hay validación de tres seeds de throughput/free-generation.
- El router aprendido pierde frente a RandEMA a 15,84M en el agregado.
- En Python el modelo queda muy por detrás del Transformer de 16 capas.
- La repetición greedy degrada el halting: la distribución de generación libre difiere de teacher forcing.
- Los spans largos sin puntuación siguen siendo difíciles.
- La evaluación 96,70M es exploratoria.

## 4. Relación con la investigación Looped v1/v2

La v2 recomendaba instrumentar cada loop, no usar convergencia de estado/top-1 como parada única, probar self-speculation, medir KV-sharing por separado, mantener Final-Loop Mixtures como cambio de arquitectura y separar LoopCD/Cortheon del decoder raw.

RefractLoop refuerza esas decisiones y añade una nueva prioridad:

**Antes de optimizar cuándo leer más loops, hay que asegurar que escribir menos profundidad no altera la memoria que leerán los tokens futuros.**

No sustituye 2DSD ni LoopCD. Ataca otra dimensión:
- RefractLoop: integridad estructural del historial KV + reducción jerárquica de atención.
- 2DSD: planificación especulativa a través de tokens y profundidad.
- LoopCD: control de ciclos/progreso en generación recurrente.
- Cortheon: coordinación, herramientas y verificación de la tarea.

## 5. Combinaciones de dos en dos: propiedades posibles

Las combinaciones siguientes son **hipótesis de arquitectura**, no resultados publicados. La primera columna identifica el mecanismo que aporta cada pareja; se deben validar primero en aislamiento.

### 5.1 RefractLoop + LoopCD

**Objetivo:** usar el historial read-only de RefractLoop como base estable y LoopCD como controlador de progreso/continuación.

Características posibles:
- Señales de LoopCD por loop: cambio de logits, margen top-1/top-2, entropía, delta de estado y señales de ciclo/repetición.
- RefractLoop aporta entropía jerárquica coarse/fine como señales adicionales del controlador.
- El controlador decide entre Exit 1, Exit 2, continuar con generación o activar fallback; no muta KV persistente.
- La parada puede ser específica por token o tramo, pero el historial permanece estable para los lectores siguientes.
- Detectar ciclos de razonamiento repetitivos sin confundir estabilidad de top-1 con corrección.
- Preservar el límite de dos loops inicialmente; cualquier salida adicional requiere evidencia.

Ventaja esperada: menos trabajo recurrente improductivo sin reintroducir la externalidad de KV. Riesgo: LoopCD puede cortar una inferencia útil; exigir calibración por tarea, fallback y medición de falsos cortes.

### 5.2 RefractLoop + Cortheon

**Objetivo:** reducir el coste de cada generación candidata y reservar la verificación externa para las tareas donde cambia la probabilidad de éxito.

Características posibles:
- RefractLoop produce candidatos de menor coste mediante lectura jerárquica y salida temprana.
- Cortheon clasifica riesgo/tipo de tarea y selecciona verificador: ninguno, Python, SymPy, Z3 o ejecución controlada.
- La entropía jerárquica, el margen de predicción y la discrepancia entre loops pueden servir como señales de escalado, nunca como prueba de verdad.
- En coding, el verificador comprueba tests, compilación y casos límite; en matemáticas, equivalencia simbólica o cálculo; en investigación, comprobación de fuentes.
- Cortheon puede pedir una segunda generación solo si la primera falla una comprobación o el coste esperado de un error es alto.
- Se contabiliza el coste completo: prefill + decode + candidatos + herramientas + reparación + validación.

Ventaja esperada: menor coste de inferencia por candidato y menos verificaciones innecesarias. Riesgo: la latencia de herramientas puede dominar; usar un gate de valor esperado y no verificar por defecto cada respuesta trivial.

### 5.3 RefractLoop + 2DSD

**Objetivo:** combinar lectura jerárquica/write-once con planificación especulativa bidimensional.

Características posibles:
- Draft temprano de tokens y verificación por loop posterior.
- La memoria base write-once evita que un token draft de profundidad baja deje un KV incompatible para el siguiente token.
- La jerarquía coarse/fine puede aportar contexto comprimido para proponer bloques de tokens; la lectura word-level final verifica.
- Una ventana local mantiene K/V específicos para tokens especulativos en vuelo; los tokens confirmados se incorporan al historial base conforme a la semántica definida.
- Scheduler conjunto que decide longitud de bloque, profundidad de verificación y cuándo abortar/recalcular una rama.
- Verificación exacta greedy/sampling contra el modelo objetivo como condición de aceptación.

Ventaja esperada: atacar simultáneamente coste de contexto y latencia de decode. Riesgo: alto acoplamiento del scheduler y semántica de KV; no se puede asumir que 2DSD conserve automáticamente su exactitud cuando se cambia el modelo de memoria. Esta pareja es la candidata a mayor upside de latencia, pero también la de mayor complejidad.

### 5.4 RefractLoop + Final-Loop Mixtures

**Objetivo:** sustituir parte de la profundidad secuencial final por ramas paralelas especializadas.

Características posibles:
- Compartir el write path y la jerarquía de memoria.
- Ejecutar el prefijo recurrente común una vez.
- Ramificar el último loop en dos (o K) hipótesis paralelas condicionadas por el mismo contexto jerárquico.
- Mezclar ramas con una compuerta aprendida que considere estado, entropía coarse/fine y presupuesto.
- Cortar ramas dominadas antes de la proyección final, si puede hacerse sin sesgo no calibrado.

Ventaja esperada: aumentar diversidad de refinamiento sin serializar otro loop completo. Riesgo: requiere entrenamiento/adaptación de parámetros de rama y gate; puede incrementar memoria y FLOPs paralelos. No es un retrofit runtime de coste cero.

### 5.5 RefractLoop + KV-sharing / compresión KV

**Objetivo:** reducir todavía más la memoria persistente.

Características posibles:
- Separar KV base write-once de representaciones jerárquicas de resúmenes.
- Cuantizar K/V base o almacenar residuos de K/V entre escalas/loops, manteniendo una referencia de alta precisión.
- Política híbrida: conservar exactos los tokens recientes y críticos; comprimir segmentos antiguos o resúmenes coarse.
- Recuperación selectiva de precisión cuando la incertidumbre o la tarea requieran lectura word-level.
- Medir bytes realmente transferidos, reconstrucción, error de logits y calidad, no solo tamaño teórico.

Advertencia: RefractLoop ya evita duplicar KV por profundidad de lectura. El beneficio incremental de sharing entre loops puede ser pequeño o redundante. La prioridad debería ser cuantizar/comprimir la memoria base o los resúmenes, no volver a compartir lo que ya no se duplica.

### 5.6 LoopCD + Cortheon

Esta pareja ya está identificada en la investigación previa. LoopCD reduce ciclos improductivos y Cortheon comprueba la solución con herramientas/consenso. RefractLoop puede ser un backend más eficiente para ambos, pero no cambia la división de responsabilidades:
- LoopCD: progreso y control de generación.
- Cortheon: verificación de la solución/tarea.
- La señal de parada no equivale a verificación.
- El verificador debe poder reabrir generación si encuentra un error.

### 5.7 LoopCD + 2DSD

**Objetivo:** evitar que el scheduler especule sobre una trayectoria que ya está atrapada en repetición.

Características posibles:
- LoopCD estima repetición/ciclo en el flujo de estados y logits.
- 2DSD reduce el tamaño del bloque especulativo o aborta una rama si el draft entra en patrón repetitivo.
- Aumentar profundidad de verificación cuando draft y target divergen.
- El scheduler contabiliza tokens aceptados por unidad de tiempo y trabajo descartado.
- No cortar por estabilidad de token solamente: usar detección de repetición y calibración por tarea.

Riesgo: el controlador puede reducir aceptación especulativa si es demasiado agresivo; debe probarse con replay de trayectorias.

### 5.8 LoopCD + Final-Loop Mixtures

**Objetivo:** usar control de recurrencia para seleccionar qué ramas finales merecen ejecutarse.

Características posibles:
- Activar ramas solo ante desacuerdo de logits, alta entropía o señal de progreso positiva.
- Podar ramas redundantes si sus distribuciones son casi idénticas, siempre con calibración.
- Aprender un gate de coste/beneficio para asignar ramas.
- Medir calidad por FLOP y coste de ramas descartadas.

Riesgo: requiere coordinación entre un controlador entrenado y un modelo de ramas; no se puede derivar un gate fiable de reglas manuales.

### 5.9 Cortheon + 2DSD

**Objetivo:** acelerar generación de candidatos y mantener verificación de tarea independiente.

Características posibles:
- 2DSD acelera cada intento; Cortheon decide si el resultado pasa o necesita nueva generación/herramienta.
- El scheduler puede reducir presupuesto de candidatos cuando el verificador ya ha certificado un resultado.
- En coding, una sola ejecución de tests puede validar varias variantes candidatas si se agrupan con aislamiento.
- En matemáticas, el consenso se reemplaza cuando sea posible por una verificación simbólica determinista.
- Cortheon mantiene control de presupuestos para evitar que una mayor velocidad de decode cause explosión de intentos.

Riesgo: más velocidad de generación puede aumentar el número de candidatos y, por tanto, el coste total. La métrica es tiempo/coste por tarea correcta.

### 5.10 Cortheon + Final-Loop Mixtures

**Objetivo:** combinar diversidad de hipótesis del último loop con verificación externa.

Características posibles:
- Ramas paralelas generan soluciones alternativas con el mismo prefijo.
- Cortheon comprueba y compara ramas, priorizando verificación determinista.
- Si una rama pasa, se detienen las demás; si ninguna pasa, se usa una nueva ronda o herramienta.
- Las ramas pueden especializarse en hipótesis o estrategias, no solo producir logits similares.

Riesgo: el coste de ramas + herramientas puede superar la reducción de errores. Se necesita benchmark de coste total por solución.

### 5.11 2DSD + Final-Loop Mixtures

**Objetivo:** especular en el eje token mientras se ramifica la profundidad final.

Características posibles:
- Draft multi-token basado en loops tempranos.
- En desacuerdo, abrir ramas finales paralelas para resolver la incertidumbre.
- Compartir el prefijo común y KV confirmado; aislar KV de ramas no confirmadas.
- Selección por coste esperado y aceptación, con límite estricto de ramas simultáneas.

Riesgo: es la combinación más compleja en planificación de memoria y scheduling. No abordar antes de validar 2DSD y Final-Loop Mixtures por separado.

## 6. Matriz comparativa de parejas

| Pareja | Beneficio dominante | Eje de eficiencia | Complejidad | Prioridad |
|---|---|---|---|---|
| RefractLoop + LoopCD | Menos loops improductivos sin contaminar KV | FLOPs/tarea | Media | **P1** |
| RefractLoop + Cortheon | Menor coste por candidato + verificación selectiva | coste/tarea correcta | Media | **P1** |
| RefractLoop + 2DSD | Menor latencia de decode y mejor prefill/contexto | tiempo/tarea | Muy alta | P2 |
| RefractLoop + KV quant/share | Menor memoria y tráfico | GiB, ancho de banda | Media-alta | P2 |
| LoopCD + Cortheon | Menos ciclos + resultado comprobado | tokens y errores/tarea | Media | **P1 ya investigada** |
| LoopCD + 2DSD | Menos especulación desperdiciada | aceptación/tiempo | Alta | P2 |
| RefractLoop + Final-Loop Mixtures | Refinamiento paralelo | calidad/FLOP | Alta; requiere entrenamiento | P3 |
| Cortheon + 2DSD | Candidatos rápidos con validación | tiempo/tarea correcta | Alta | P2 |
| LoopCD + Final-Loop Mixtures | Ramificar solo cuando hay progreso/ambigüedad | calidad/FLOP | Alta | P3 |
| Cortheon + Final-Loop Mixtures | Diversidad de soluciones verificadas | tasa de éxito/coste | Alta | P3 |
| 2DSD + Final-Loop Mixtures | Especulación token × ramas de profundidad | latencia | Muy alta | P4 |

## 7. Arquitectura objetivo propuesta para LEONES

    TASK / PROMPT
          |
    Cortheon task gate (tipo, riesgo, presupuesto)
          |
    RefractLoop inference
      - causal write-once base KV
      - coarse/fine summaries
      - read-only hierarchical loops
      - p1-free exit / asymmetric FFN
          |
    LoopCD progress/cycle controller
          |
    optional 2DSD speculative scheduler
          |
    candidate / answer
          |
    Cortheon verifier gate
      - accept
      - tool verify
      - retry
          |
    VERIFIED RESULT

La arquitectura debe tener dos presupuestos separados:
1. **Presupuesto de inferencia:** FLOPs, tokens, loops, memoria y latencia.
2. **Presupuesto de resolución:** candidatos, llamadas a herramientas, verificaciones, reparaciones y tiempo total.

La capa Cortheon no debe permanecer siempre activa. Debe activarse según tipo de tarea, riesgo y valor esperado de verificación. LoopCD tampoco debe tener autoridad para declarar correcta una respuesta: solo controla continuación/parada.

## 8. Plan experimental para maximizar eficiencia por tiempo

### Fase 0 — Baseline e instrumentación (primero, sin alterar semántica)

- Congelar modelo, tokenizer, prompts, seeds y configuración.
- Capturar logits/top-k/entropía/margen por loop.
- Capturar K/V por etapa, bytes, filas de atención activas, memoria pico.
- Medir prefill, decode, TTFT, p50/p95, tokens/s y tiempo total.
- Clasificar tareas: conocimiento, multi-hop, matemáticas, coding, edición y agentes con herramientas.
- Registrar calidad, tasa de éxito, repetición y resultados verificados.

### Fase 1 — Aislar el mecanismo RefractLoop

Probar, en orden:
1. Diagnóstico F/I/M/J en el modelo Looped actual.
2. Prototipo de write-once/read-only KV sin cambiar todavía el router.
3. Comprobar invariancia exacta de historial con secuencias y salidas prescritas.
4. Jerarquía coarse/fine con límites aleatorios como control.
5. Propagación de pesos parentales frente a count-only.
6. Router H-Net causal frente a RandEMA.
7. p1-free gate frente a selector con proyección.
8. FFN asimétrica frente a FFN simétrica.
9. Fixed-2 frente a dynamic 0,8B.

Cada experimento cambia una sola dimensión. El diagnóstico de aislamiento tiene que pasar antes de evaluar speedups.

### Fase 2 — Integración LoopCD y Cortheon por separado

Matriz factorial:
- Modelo baseline.
- RefractLoop solo.
- LoopCD solo.
- RefractLoop + LoopCD.
- Cortheon solo.
- RefractLoop + Cortheon.
- LoopCD + Cortheon.
- RefractLoop + LoopCD + Cortheon.

El agente debe registrar coste de candidatos, llamadas a herramientas, reparación y verificación. Mantener el benchmark raw del motor separado del benchmark end-to-end.

### Fase 3 — Especulación y compresión

- Self-speculation temprana con bloque 1, luego ampliar por aceptación.
- 2DSD solo después de comprobar el modelo de KV y las dependencias del scheduler.
- KV quantization/compresión de memoria base como experimento independiente.
- Combinación de especulación + compresión solo cuando ambas rutas aisladas sean estables.

### Fase 4 — Cambios de entrenamiento

- Final-Loop Mixtures y routers/gates aprendidos.
- Reentrenamiento/adaptación separado, con checkpoint y datos versionados.
- No mezclar conclusiones de entrenamiento con conclusiones de runtime.

## 9. Métrica de optimización principal

La métrica que debe guiar el proyecto:

**E = tareas correctamente resueltas y verificadas / tiempo total**

Registrar también:
- Tiempo por tarea correcta (mediana y p95).
- Coste total por tarea correcta: FLOPs estimados/medidos, energía si disponible, tokens, loops y herramientas.
- Tasa de éxito y exactitud verificada.
- Latencia de primera respuesta y latencia final.
- Prefill/decode por separado.
- KV bytes y RAM/VRAM pico.
- Porcentaje de tokens aceptados especulativamente y trabajo descartado.
- Falsos cortes de LoopCD.
- Fallos de verificador, falsos positivos y reparaciones.
- Resultados por dominio, no solo agregado.

**Regla de selección:** elegir la configuración que maximice tareas verificadas por unidad de tiempo dentro del límite de memoria y con calidad no inferior al umbral acordado. Si una configuración es más rápida pero reduce la tasa de éxito, comparar tiempo por tarea correcta; no declarar victoria por tokens/s.

## 10. Aplicación a Qwen4-35B-A3B Looped y al hardware LEONES

El artículo estudia modelos pequeños (4,51M y 15,84M en réplicas formales; 96,70M exploratorio), no un MoE de 35B. La arquitectura es inspiradora, pero trasladar sus ratios de velocidad o calidad a Qwen4-35B-A3B sería injustificado.

Para el entorno MSI con RTX 3050 de 4 GiB:
- No intentar entrenar la arquitectura RefractLoop completa ni cargar variantes grandes en GPU como primer paso.
- Priorizar trazado de loops, CPU/offline replay, tests de invariancia KV y microbenchmarks.
- Limitar concurrencia y reservar VRAM para el modelo base.
- Ejecutar verificadores CPU cuando sea posible y controlar el número de procesos de Cortheon.
- Las optimizaciones de memoria pueden habilitar más contexto/concurrencia, pero deben medirse en el runtime elegido (TensorFold, Strata u otro); no asumir equivalencia de implementaciones.

El primer objetivo no es portar literalmente RefractLoop, sino identificar si el retrofit Qwen4 ya posee un write path reutilizable y si su loop-specific KV puede desacoplarse sin alterar logits. Si no puede, la primera entrega será un harness de diagnóstico, no un parche.

## 11. Decisiones y estado

| Elemento | Decisión LEONES | Estado |
|---|---|---|
| RefractLoop como línea de investigación | Incorporar y referenciar | **Documentado** |
| Write-once/read-only KV | Primer prototipo estructural | Pendiente |
| F/I/M/J | Añadir al harness de Looped | Pendiente |
| Hierarchical coarse/fine + parent bias | Prototipo tras aislamiento | Pendiente |
| H-Net 2-channel causal EMA | Comparar con RandEMA; no asumir superioridad a escala | Pendiente |
| p1-free gate | Prioridad alta por bajo coste del selector | Pendiente |
| Asymmetric FFN | Requiere análisis de arquitectura/checkpoint | Pendiente |
| RefractLoop + LoopCD | Primera pareja a probar | Hipótesis |
| RefractLoop + Cortheon | Primera pareja end-to-end a probar | Hipótesis |
| 2DSD sobre RefractLoop | Investigar tras validar KV | Hipótesis |
| Final-Loop Mixtures | Línea de entrenamiento posterior | Hipótesis |
| RefractLoop + GSQ-RCO | Explorar cuantización de base/resúmenes | Hipótesis |

## 12. Nota de nomenclatura y alcance

La investigación Looped existente identifica **LoopCD** y **Cortheon** (no “LoopCC” ni “Cartheon”). En este documento se utilizan los nombres de los proyectos/referencias previas. Si “LoopCC” designa un componente distinto de LoopCD, habrá que incorporarlo como línea separada antes de atribuirle estas propiedades.

## 13. Referencias

- RefractLoop v3, *Decoupling Write Boundaries from Read Depth for Memory-Preserving Hierarchical Recursion*, chitatap_lab, diciembre de 2026. Fuente PDF analizada: paper2_refractloop_v3_public.pdf; SHA-256 indicado al inicio.
- Código, notas y experimentos RefractLoop/R8-K2: https://github.com/i-Qbu/singul/tree/main/research/r8-k2
- H-Net, *Dynamic Chunking for End-to-End Hierarchical Sequence Modeling*: https://arxiv.org/abs/2507.07955
- Mixture-of-Recursions: https://arxiv.org/abs/2507.10524
- Looped v2, LEONES: [docs/looped-optimizacion-es-v2.md](looped-optimizacion-es-v2.md)
- Cortheon + LoopCD, LEONES: [cortheon_loopcd_research_en.md](cortheon_loopcd_research_en.md)
- 2DSD: https://github.com/SqueezeAILab/2DSD
- Final-Loop Mixtures: https://arxiv.org/abs/2612.04683
- RefractLoop paper pages 5–7: arquitectura y router; pages 10–16: réplicas, rendimiento y límites; page 17: comprobación exploratoria 96,70M.

---

**Conclusión:** RefractLoop añade una pieza estructural que faltaba en nuestra estrategia Looped: memoria persistente independiente de la profundidad de lectura. Combinada con LoopCD y Cortheon puede formar un sistema que gaste menos cómputo en cada candidato, evite ciclos improductivos y verifique selectivamente las tareas difíciles. La ruta de máxima eficiencia no es activar todas las técnicas a la vez: es aislar primero el write/read decoupling, después probar cada pareja con coste por tarea verificada y solo entonces combinar los schedulers más complejos.
