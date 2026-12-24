# Investigación: Inferencia LLM CPU-only a alta velocidad en servidores Xeon antiguos

**Fecha:** 24 de diciembre de 2026  
**Fuente principal:** Hilo de Noah Jessop (@njess) — Proof Group  
**URL principal:** https://x.com/njess/status/2135734333662961672  
**Estado:** Investigación documentada (MEASURED + ESTIMATED según metodología HDAE)

---

## 1. Resumen ejecutivo

En ~10 días de optimización intensiva sobre servidores Xeon de ~7 años de antigüedad (cero GPUs, solo dual 10 GbE Ethernet, sin InfiniBand ni RDMA), el equipo de Proof Group pasó de **2 tok/s** a **más de 50 tok/s** de decode en DeepSeek-V4.1-Flash (modelo sparse MoE ~1T total / 20B activos) con pesos 100 % lossless + speculative decoding.

El resultado demuestra que CPUs antiguas dual-socket siguen siendo competitivas para decode (memory-bound) cuando se optimizan kernels AVX-512, colectivas de red de baja latencia y el sistema operativo a nivel de BIOS/kernel. El cuello de botella de red (10 GbE software) limita el decode multi-nodo a ~65-80 tok/s teóricos.

**Tesis final del hilo:**
1. GPUs ganan en velocidad bruta y batching.
2. CPUs antiguas ganan en capacidad de memoria y en que ya están pagadas.
3. Agentes paralelos independientes son más fáciles de escalar que hacer un solo agente más rápido.

---

## 2. Configuración exacta del experimento principal

### Hardware
- **Nodos:** 12 bare-metal Xeon (edad aproximada 7 años)
- **Total:** 624 cores
- **Memoria:** 4.41 TiB DDR4 agregada
- **Ancho de banda DRAM agregado:** 2.85 TB/s
- **Red:** dual 10 GbE Ethernet (sin InfiniBand, sin RDMA)
- **GPUs:** cero

### Modelos evaluados
| Modelo | Parámetros totales / activos | Pesos | Notas |
|--------|------------------------------|-------|-------|
| DeepSeek-V4.1-Flash | ~1T / 20B activos | 100 % lossless | Principal del experimento |
| Kimi-K3.1-Pro | 2.78T / 104B activos | 1.41 TiB | No cabe en 8× H200 (1.13 TiB HBM) |

### Optimizaciones de software y sistema
- Kernels C++/AVX-512 optimizados por agentes (hillclimbing + perfiles perf durante la noche)
- Colectivas zero-copy AF_XDP L2 Ethernet personalizadas:
  - AllReduce 8-nodos: de 127 µs → 47 µs
- Linux tickless (`nohz_full`): interrupciones de timer en cores de cómputo de 24.602 → 1.6/s (reducción 99.993 %)
- Estados de sueño CPU: deshabilitar C6 **empeoró** el rendimiento un 23 % (el controlador de potencia de Dell necesita C6 para habilitar bins de Turbo a 3.95 GHz)
- Speculative decoding
- Réplicas independientes detrás de load balancer (mejor que batching en MoE sparse)

### Resultados de rendimiento (DeepSeek-V4.1-Flash, 100 % lossless + speculative)

**Una sola máquina (evolución temporal):**
- 12 dic: 2 tok/s
- 13 dic: ~10.6 tok/s
- 21 dic: ~31 tok/s decode promedio (35 en código), 413 tok/s prefill

**Configuración 1×8 (single-stream):**
- Decode: 51.5 tok/s (61.5 en código)
- Prefill: 1.624 tok/s

**Configuración 1×12 asimétrica (PP=12 prefill, TP=8 decode):**
- Prefill frío: 1.834 tok/s
- Decode: 45–51 tok/s (techo software 10 GbE ≈ 65–80 tok/s)

**Flota 3×4 (3 réplicas independientes de 4 nodos cada una):**
- Decode por agente: ~45–55 tok/s
- Decode agregado: ~150–170 tok/s
- Prefill frío agregado: ~2.630–2.700 tok/s
- Banco KV en RAM compartido: hidrata un prompt de 40K tokens entre réplicas en 0.23 s (50× más rápido TTFT)

**Kimi-K3.1-Pro en los mismos 12 nodos:**
- Decode: ~18 tok/s (~26 a batch=4)
- Prefill frío: ~250 tok/s
- TTFT warm 16K: 0.73 s
- Utilización: 99.6 % del TDP 300 W de CPU y ~85 % del techo físico DRAM + 10 GbE

**Capacidad de memoria:**
- Se pueden mantener simultáneamente en RAM caliente 1×8 DeepSeek (1T) **y** 1×12 Kimi (2.78T) en los mismos 12 nodos.
- Cambio entre modelos: 2.7 ms
- Determinismo bit-exacto, cero atajos de cuantización.

---

## 3. Conclusiones del hilo principal

1. **Decode es memory-bound.** La memoria de GPU es solo ~1 orden de magnitud más rápida que la DDR4 de servidores dual-socket antiguos. Por tanto, CPUs viejas siguen siendo viables para decode.
2. **Prefill es compute-bound.** Aquí las GPUs se separan claramente.
3. **Batching en MoE sparse es contraproducente** en CPUs: la unión de expertos activos satura el DDR4. Réplicas independientes + load balancer rinden 1.4×–3.6× más throughput agregado.
4. **La red de 10 GbE se convierte en el techo** una vez que el software está bien optimizado (~65-80 tok/s de decode multi-nodo).
5. **La capacidad de memoria barata (DDR4)** permite mantener varios modelos grandes hot y cambiar entre ellos en milisegundos, algo imposible o muy caro en HBM.
6. **Optimización de sistema completo** (BIOS, kernel tickless, estados C, kernels AVX-512, colectivas de red custom) es más importante que el hardware bruto una vez se tiene suficiente ancho de banda de memoria.

---

## 4. Hilos y aportes similares / relacionados

### 4.1 Respuesta directa en el propio hilo
- **URL:** https://x.com/MarkoTarman/status/2135806718240321889  
  **Resumen:** Marko Tarman reporta resultados similares con 2× AMD EPYC 7763 (128 cores, AVX2 only) + 2 TB DDR4-3200 + GPUs A100 40 GB. DeepSeek a 30+ tok/s output y ~1000 tok/s prefill. Usa las GPUs principalmente para acelerar prefill. En un follow-up (https://x.com/MarkoTarman/status/2135835935933595863) muestra que dividir capas entre GPU y RAM (primeras capas en GPU) reduce el tiempo de un prompt de 5K tokens de 8.8 s a 4.7 s.

### 4.2 Resultados Intel Xeon 6 (más modernos)
- **URL:** https://x.com/kalomaze/status/1945333718232555596  
  **Resumen:** Intel obtuvo 550 tok/s prefill y 15 tok/s output con dual-socket Xeon 6980P (sin GPU) en DeepSeek int8.

- **Artículo LMSYS / SGLang + Intel:** https://lmsys.org/blog/2025-07-14-intel-xeon-optimization/  
  **Resumen:** Backend CPU nativo de SGLang con AMX en Xeon 6. Speedups de 6-14× en TTFT y 2-4× en TPOT vs llama.cpp. Soporta BF16/INT8/FP8 en Dense y MoE. 85 % de eficiencia de ancho de banda de memoria (1.45 TB/s efectivos en MRDIMMs). Tabla de comparación detallada con DeepSeek-R1-671B, Qwen3-235B, etc.

### 4.3 Benchmarks comunitarios CPU-only (DeepSeek grandes)
- **Discusión llama.cpp:** https://github.com/ggml-org/llama.cpp/discussions/11765  
  **Resumen:** Varios usuarios reportan 2–7 tok/s en DeepSeek-R1/V3 671B cuantizado (Q2–Q5) en EPYC / Xeon dual-socket. El factor dominante es el número de canales de memoria (no el número de cores). AVX-512 aporta poco; AVX2 es suficiente. Un solo socket suele ser más eficiente que dual-socket mal balanceado.

- **Reddit LocalLLaMA (ejemplos):**  
  - https://www.reddit.com/r/LocalLLaMA/comments/1ir6ha6/  → ~4.8–7 tok/s en varios Xeon/EPYC con DeepSeek-R1 2.51-bit.  
  - Configuraciones con offload parcial a GPU (KTransformers) alcanzan 10–14 tok/s decode + cientos de tok/s prefill.

### 4.4 Guías y números de referencia 2026
- **InsiderLLM – CPU-Only LLMs 2026:** https://insiderllm.com/guides/cpu-only-llms-what-actually-works/  
  **Resumen:** Tabla realista de tok/s esperados según hardware (laptop → dual Xeon). Dual Xeon DDR4 8-ch: ~15-20 tok/s en 7B Q4, ~3-5 tok/s en 70B Q4. Enfatiza que el ancho de banda de memoria es el factor #1.

### 4.5 Otros enfoques de alta velocidad en CPU
- **Proyecto isaiahagi/cpu:** https://github.com/isaiahagi/cpu  
  **Resumen:** Investigación en modelos pequeños/medianos (0.5B–4B) optimizados para 40–100+ tok/s en CPU de escritorio/portátil mediante multi-token prediction y heads recortados.

- **Neutrino-2 (Fermion):** https://x.com/fermion_ai/status/2135780975531770224  
  **Resumen:** Modelo 26.4B comprimido a 4.8 GB que alcanza >100 tok/s en MacBook Air 16 GB (17 tok/s CPU-only puro).

### 4.6 Advertencias de hardware de segunda mano
- **URL:** https://x.com/clark_kent44676/status/2136118225121505570  
  **Resumen:** CPUs EPYC 7763 “pulled” de Dell/Lenovo pueden venir con Platform Secure Boot (PSB) fused y quedar como ladrillos en placas Supermicro/Gigabyte. Verificar POST en placa retail antes de comprar.

---

## 5. Observaciones metodológicas (HDAE / LEONES)

| Aspecto | Clasificación |
|---------|---------------|
| Números de tok/s del hilo de @njess | **MEASURED** (experimentos propios del equipo) |
| Comparaciones con H200 / techos teóricos de red | **ESTIMATED** / derivados |
| Resultados de terceros (Intel, comunidad, MarkoTarman) | **MEASURED** por esos autores |
| Reproducibilidad exacta | Baja (hardware específico + kernels custom + colectivas AF_XDP no públicas) |
| Valor para LEONES | Alto: confirma que servidores Xeon/EPYC antiguos con mucha DDR4 son una opción económica viable para agentes de coding multi-réplica y para mantener varios MoE grandes hot |

---

## 6. Implicaciones para el ecosistema LEONES

1. **Hardware de bajo coste:** racks de Xeon dual-socket de 5–8 años con 1–4 TiB DDR4 siguen siendo relevantes para inference de modelos sparse grandes cuando el objetivo es capacidad + múltiples agentes independientes más que latencia mínima de un solo stream.
2. **Prefill vs Decode:** la estrategia híbrida (CPU para decode + algo de GPU o aceleración para prefill) aparece recurrentemente como la más eficiente.
3. **Réplicas > batching** en MoE sobre CPU con ancho de banda limitado.
4. **Red de baja latencia** (aunque sea 10 GbE optimizado) se convierte en el siguiente cuello de botella una vez los kernels están maduros.
5. **Determinismo bit-exacto y capacidad de mantener varios modelos hot** es una ventaja diferencial de la CPU frente a HBM limitada.

---

**Archivo generado:** 24 de diciembre de 2026  
**Autor de la recopilación:** Grok (xAI) a partir de fuentes públicas de X y web  
**Ubicación en repositorio:** `research/cpu-only-llm-inference-xeon-njess-2026-12-24.md`
