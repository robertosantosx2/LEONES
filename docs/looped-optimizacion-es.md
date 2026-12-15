# Looped Optimización

**Informe técnico** sobre técnicas de optimización para modelos de lenguaje *looped* (recurrent depth / model-loop).

**Fecha:** 15 de diciembre de 2026  
**Fuentes principales (prompt original):**

- Hilo de Minseo Kim (2DSD): https://x.com/minseokim0525/status/2123533353823662556
- Paper Final-Loop Mixtures: https://arxiv.org/html/2612.04683v1
- LoopCD-Cortheon: https://github.com/Maxrio9/loopcd-cortheon?v=1

---

## 1. Contexto: modelos looped

Los *looped language models* reutilizan un bloque de capas varias veces por token. Ganan **profundidad de cómputo** sin aumentar el número de parámetros almacenados. Cada loop extra, sin embargo, multiplica la latencia de decodificación y el tamaño/coste de lectura del KV-cache de forma lineal.

Ejemplos recientes: Ouro (ByteDance), Dory1.0-4B (NVIDIA), Inkling 2 Mini (Thinking Machines Lab), GLM-5.4, y el retrofit **Qwen4-35B-A3B Looped** (Jason Titus).

---

## 2. Aporte de Minseo Kim — 2DSD

**2DSD: Two-Dimensional Speculative Decoding for Looped Language Models**  
Autores: Minseo Kim, Arnav Chavan et al. (UC Berkeley / SqueezeAILab)  
Código y modelos: https://github.com/SqueezeAILab/2DSD  
Paper: https://github.com/SqueezeAILab/2DSD/blob/main/paper/2DSD.pdf

### Problema que resuelve
Cada loop añade KV-cache y latencia por loop. El speculative decoding clásico solo especula en el eje de *tokens*. Los modelos looped exponen un segundo eje: la *profundidad* (loops).

### Propuesta
2DSD combina especulación en dos ejes:

1. **Tokens**: un drafter de bloques (DFlash / DFlash-2) propone varios tokens futuros.
2. **Profundidad (loops)**: empieza a procesar tokens posteriores a partir de predicciones de loops tempranos (inspirado en LoopSpec).

El schedule (revisión en $r_1$, *fork* en $r_2$ si hay desacuerdo, verificación final en el último loop $R$) es **lossless**: preserva exactamente la distribución greedy y de sampling del modelo objetivo.

Además introduce **KV-sharing del último loop** (con ventana local para tokens en vuelo) y, cuando hace falta, self-distillation ligera.

### Resultados clave
- Hasta **7.64×** (media geométrica sobre 7 benchmarks) de throughput greedy frente a AR nativo en H100; hasta ~8.56× en L40S/A100.
- El KV-sharing es especialmente importante a contextos largos (en Ouro-2.6B el speedup *sube* de ~6.6× a 8.3× al pasar de 2k a 32k tokens gracias al sharing).
- Funciona con Ouro-1.4B/2.6B, Dory1.0-4B e Inkling-2-Mini (variable-loop).

---

## 3. Final-Loop Mixtures (arXiv:2612.04683)

**Loop Deeper or Branch Wider? Final-Loop Mixtures for Looped Language Models**  
Jonathan Williams, Wenhao Chai, Esin Tureci, Karthik R. Narasimhan (Princeton)  
https://arxiv.org/html/2612.04683v1 / https://arxiv.org/pdf/2612.04683v1

### Idea central
En vez de añadir un loop más en serie, **ramificar el último loop en paralelo**:

- Se ejecutan los primeros $L-1$ loops una sola vez.
- El último loop se ejecuta $K$ veces en paralelo (estado normal + offsets aprendidos).
- Un gate aprendido mezcla las predicciones de next-token.

Con $K=2$, el coste de entrenamiento por token es equivalente a un modelo plano de $L+1$ loops. La comparación directa muestra que el mixture suele ser **mejor** (especialmente en modelos más profundos), genera más rápido (14–29 % menos tiempo por token a batch size 1) y las ganancias se concentran en tokens difíciles/raros.

---

## 4. LoopCD-Cortheon

https://github.com/Maxrio9/loopcd-cortheon

Stack práctico orientado a **modelos de razonamiento locales**:

- **LoopCD-Logits**: corta bucles de pensamiento interno silenciosos/runaway dentro del motor.
- **Gated Cortheon**: routing + verificación sandboxada (Python / SymPy / Z3 / código).
- **Patch 0050**: rescata tool-calls perdidos.

En benchmarks emparejados (Inkling 2 Mini) mejora la tasa de tareas resueltas (especialmente coding y math difíciles) y reduce tiempo/tokens en agentes, aunque el decode raw baja un poco (11–18 %). Actúa más sobre el *comportamiento de razonamiento* y la verificación que sobre la arquitectura de decodificación pura.

---

## 5. Combinación de técnicas — mejoras esperadas

| Técnica              | Qué ataca principalmente                          | Complementariedad                          |
|----------------------|---------------------------------------------------|--------------------------------------------|
| **2DSD**             | Latencia de decode + memoria KV en modelos looped | Hace «barato» usar más loops               |
| **Final-Loop Mixture** | Cómo gastar el cómputo extra (branch vs loop)   | Mejora calidad/eficiencia del modelo base  |
| **LoopCD + Cortheon** | Bucles de pensamiento inútiles + verificación   | Más respuestas correctas y menos tokens    |

**Combinaciones prometedoras:**

- **Final-Loop Mixture + 2DSD**: modelo looped más fuerte que se decodifica 5–8× más rápido y con menos KV.
- **2DSD + LoopCD/Cortheon**: 2DSD acelera la generación de tokens; LoopCD evita thinking loops; Cortheon verifica. Resultado: más respuestas correctas, más rápido y con menos tokens totales.
- Triple combinación: el perfil ideal para agentes locales de razonamiento/coding.

---

## 6. Aplicación a Qwen4-35B-A3B Looped

**Qwen4-35B-A3B Looped** (Jason Titus / sliderforthewin y ports) es un *retrofit*: adapter pequeño (~23–24 MB, v2.2 sin LoRA de capas) que hace que las capas intermedias 12–27 se ejecuten 2 o 3 veces por token sobre el modelo base congelado (prelude + core looped + coda).

### Expectativas al aplicar las técnicas

1. **2DSD**  
   Directamente aplicable. Se espera un speedup grande (probablemente 3–6× o más) sobre el decode AR del looped, reduciendo el coste de usar T=3. El KV-sharing es especialmente útil en un MoE de este tamaño.

2. **Final-Loop Mixture**  
   Requiere reentrenar/adaptar el adapter. En lugar de (o además de) un tercer pass secuencial, ramificar el último pass del core. Según el paper, suele dar mejor calidad por el mismo cómputo de entrenamiento y genera más rápido.

3. **LoopCD + Cortheon**  
   Ya probado en modelos similares (Inkling). Debería cortar thinking loops inútiles, aumentar la tasa de problemas difíciles resueltos y reducir tokens/tiempo de pared en tareas agenticas.

**Resumen práctico:** 2DSD + LoopCD transformarían el coste de T=3 de «~2× más lento» a algo mucho más cercano (o incluso superior en wall-time efectivo) al modelo base, con menos KV y mayor tasa de acierto verificada.

---

## 7. Referencias y enlaces

| Recurso | URL |
|---------|-----|
| Hilo 2DSD (Minseo Kim) | https://x.com/minseokim0525/status/2123533353823662556 |
| Paper Final-Loop Mixtures | https://arxiv.org/html/2612.04683v1 |
| LoopCD-Cortheon | https://github.com/Maxrio9/loopcd-cortheon |
| Código 2DSD | https://github.com/SqueezeAILab/2DSD |
| Paper 2DSD (PDF) | https://github.com/SqueezeAILab/2DSD/blob/main/paper/2DSD.pdf |
| Colección HF 2DSD | https://huggingface.co/collections/minseo25/2dsd |
| Qwen4-35B-A3B Looped (v2.2) | https://huggingface.co/sliderforthewin/Looped-Qwen4-35B-A3B |

---

*Informe generado para LEONES — Local Ecosystem of Open Neural Expert Systems.*
