# Microcontroller-LLMs — LLMs en ESP32 y microcontroladores

**Fecha de incorporación:** 2026-11-21  
**Estado:** prospección documental; métricas y afirmaciones externas pendientes de reproducción independiente.  
**Categoría:** investigación de modelos, motores y técnicas.

## Objetivo

Investigar arquitecturas de modelos de lenguaje que ejecuten directamente en microcontroladores, especialmente ESP32/ESP32-S3, incluyendo memoria Flash como almacenamiento de pesos, PSRAM, modelos pequeños, MoE, cuantización extrema, distilación, optimización de kernels y clusters distribuidos.

No asumir que las métricas de terceros son benchmarks LEONES. Registrar hardware, firmware, tokenizer, contexto, cuantización, RAM/Flash, método de medición, tokens/s, latencia, energía y calidad de tarea.

## Hallazgos iniciales

| Proyecto / recurso | Arquitectura | Afirmación publicada / interés | Estado |
|---|---|---|---|
| [manjunathshiva/esp32-tinyllm](https://github.com/manjunathshiva/esp32-tinyllm) | 28,9 M parámetros; Per-Layer Embeddings (PLE), tabla de embeddings en Flash, núcleo denso | ~9,5–9,76 tok/s; ESP32-S3, 16 MB Flash / 8 MB PSRAM; TinyStories | Referencia primaria por inspeccionar y reproducir |
| [Bellman281/esp32-tinyLLM](https://github.com/Bellman281/esp32-tinyLLM) | Implementación Rust de la idea PLE | Reporta ~10,50 tok/s, optimización MSPI | Comparación Rust/C pendiente |
| [slvDev/esp32-ai](https://github.com/slvDev/esp32-ai) | Investigación de LLM en ESP32 y PLE | Antecedente relacionado | Revisar arquitectura y relación de derivación |
| [MoE de 5,2 M, Reddit](https://www.reddit.com/r/esp32/comments/1vjgbkk/i_ran_a_full_llm_model_on_an_esp32_dev_kit_v1/) | 16 expertos, INT4, lectura selectiva de pesos desde Flash; sin PSRAM según autor | ~5 tok/s y ~81 KB para motor, cifras del autor | Evidencia comunitaria, no validada |
| [Distributed AI 56 M](https://github.com/wladimiravila/esp32s3-distributed-ai) | Tres ESP32-S3, distribución de componentes y comunicación ESP-NOW | Arquitectura multi-nodo | Explorar particionado, tráfico y sincronización |
| [Cluster 7 ESP32-S3 / BitNet](https://www.reddit.com/r/esp32/comments/1vv7802/i_built_a_7node_esp32s3_cluster_to_run_a_04b_llm/) | Cluster SPI, modelo ~0,4 B y cuantización 1,58-bit declarada | Escalado por particionado de capas | Propuesta comunitaria; no validada |
| [ESP32-Tiny-LLM greenhouse assistant](https://github.com/marcelpetrick/ESP32-Tiny-LLM) | Decoder Transformer, KV cache, RoPE, GQA, INT8 y distilación | Modelo especializado reportado en ~804 KiB | Revisar código, dataset y evaluación |
| [Espressif esp-zerocode-blocks: on-device LLM](https://github.com/espressif/esp-zerocode-blocks/blob/main/docs/on-device-llm.md) | TinyStories y parser de comandos NL→JSON | Reporta 26,7 tok/s en ESP32-S31 y 17,6 tok/s en S3; parser ~270 KB y 88,8% exact match | Claims upstream; protocolo y hardware por verificar |
| [DaveBben/esp32-llm](https://github.com/DaveBben/esp32-llm) | llama2.c / ESP-DSP y uso dual-core | Optimización DSP y control de concurrencia | Inspeccionar y reproducir |
| [andrisgauracs/needle-2-esp32](https://github.com/andrisgauracs/needle-2-esp32) | Modelo ~45 M y tool calling restringido | Salida estructurada / gramática | Inspección de capacidades y licencia pendiente |

## Hipótesis y líneas de trabajo

1. **Flash-resident weights / PLE:** medir ancho de banda, patrón de acceso, latencia de lectura, cachés, coste de embeddings y output head.
2. **Flash-MoE:** cargar/consultar selectivamente expertos, comparar SRAM/PSRAM, latencia y consumo con modelos densos.
3. **Tiny Transformers:** modelos sub-MB para tareas estrechas; comparar distilación, calidad, tokenizer, contexto y recuperación.
4. **Cuantización extrema:** INT4, ternaria/BitNet y formatos de pesos compactos, con evaluación de degradación.
5. **Clusters:** estudiar distribución de capas, activaciones y KV, ESP-NOW frente a SPI y coste de comunicación.
6. **Kernels:** DSP, SIMD, multicore, Rust frente a C/C++, optimización del output head y tokenizer.
7. **Tool calling:** parsers, gramáticas restringidas, NL→JSON y controles de seguridad para acciones de firmware.
8. **Benchmark reproducible:** tokens/s, TTFT, latencia por token, energía, flash, RAM/PSRAM máxima, calidad de tarea, reproducibilidad y límites térmicos.

## Criterios de aceptación de futuras réplicas

- Identificar placa, SoC, revisión, frecuencia, Flash/PSRAM y firmware.
- Fijar repositorio, commit, licencia, modelo, tokenizer, dataset y hashes.
- Diferenciar métricas de autor, estimaciones y medidas físicas LEONES.
- Registrar RAM pico, memoria de pesos, KV cache, contexto, TTFT, throughput y energía cuando sea posible.
- Probar casos reproducibles de la tarea objetivo; la fluidez narrativa no demuestra capacidad general.
- Documentar restricciones de seguridad cuando el modelo pueda activar actuadores o herramientas.
- Aplicar HDAE: alcance, gates, artefactos, checkpoint y aceptación humana.

## Fuentes comunitarias para vigilancia

- [Reddit r/esp32: PLE, 28,9 M](https://www.reddit.com/r/esp32/comments/1v4mq5t/how_i_fit_a_289m_llm_on_an_esp32s3_9_toks_fully/)
- [Reddit r/esp32: MoE de 5,2 M](https://www.reddit.com/r/esp32/comments/1vjgbkk/i_ran_a_full_llm_model_on_an_esp32_dev_kit_v1/)
- [Reddit r/esp32projects: distribución 56 M](https://www.reddit.com/r/esp32projects/comments/1vaxdhi/a_project_that_runs_a_small_56mparameter_language/)
- [Reddit r/esp32: cluster BitNet de siete nodos](https://www.reddit.com/r/esp32/comments/1vv7802/i_built_a_7node_esp32s3_cluster_to_run_a_04b_llm/)
- [Búsqueda X: ESP32 LLM](https://x.com/search?q=ESP32%20LLM&src=typed_query)
- [Búsqueda X: ESP32-S3 TinyLLM](https://x.com/search?q=ESP32-S3%20TinyLLM&src=typed_query)
- [Búsqueda X: BitNet ESP32](https://x.com/search?q=BitNet%20ESP32&src=typed_query)
- [Búsqueda X: Per-Layer Embeddings ESP32](https://x.com/search?q=ESP32%20Per-Layer%20Embeddings&src=typed_query)

La indexación de X es irregular: estas son búsquedas de vigilancia, no publicaciones individuales verificadas.

## Actualización de prospección — 2026-11-23

**Diferencia respecto al corte inicial del 2026-11-21:** se incorporan nuevos repositorios ejecutables y una línea ARM Cortex-M; se amplían las cifras de Rust/C, se localiza una implementación de 4,4 M que funciona sin PSRAM y se documenta un stack de voz completo. Los proyectos que ya estaban en el dossier no se vuelven a catalogar salvo cuando aparece información nueva. Ninguno de estos resultados constituye una validación LEONES.

### 1. Nuevos repositorios y resultados técnicos

| Proyecto | Hardware / arquitectura | Resultados publicados por sus autores | Código, licencia y actividad | Evaluación |
|---|---|---|---|---|
| [dellisankar508/esp32-ple](https://github.com/dellisankar508/esp32-ple) | Modelo PLE de 4,41 M; ESP32-D0WD clásico (520 KB SRAM, 4 MB Flash, sin PSRAM ni SIMD), Raspberry Pi Pico 2 W (Cortex-M33) y Corstone-300 (Cortex-M55/Helium, simulado). Pesos INT4 memory-mapped/streamed desde Flash; KV int8 de 128 posiciones. | ESP32 clásico: 63 ms/token, 15,9 tok/s. Pico 2 W: 40,1 ms/token, 25 tok/s con DSP int8, DMA para el output head y Flash a 75 MHz. El modelo lee 741 KB/token; RAM de activaciones/KV ~222 KB. En Pico, int8 cambia top-1 en 1,12% de las posiciones muestreadas y PPL 5,013→5,019. Helium reduce instrucciones/token 7,7× frente a float en simulación. | MIT; código C compartido, runtime host, pruebas golden, ThreadSanitizer, kernel vectors y documentación de los tres targets. Último commit observado: 2026-10-28. | **Confianza documental alta.** Es el candidato más accionable para validar PLE, streaming Flash y portabilidad ARM. Los 25 tok/s son del Pico 2 W físico; los resultados Helium son recuentos de instrucciones en simulador, no latencias de una placa real. |
| [djObsidian/esp32-ai-idf](https://github.com/djObsidian/esp32-ai-idf) | Port ESP-IDF del PLE TinyLM de 28,9 M a ESP32-S3 N16R8; pesos INT4 en PSRAM, kernel PIE SIMD int4×int8, esp-dsp para productos escalares float y reparto dual-core. | Declara 22–31 tok/s end-to-end frente a 9,88 tok/s del runtime Arduino comparado; kernel SIMD bit-identical al escalar y comprobación de top-5/golden al arrancar. Modelo de demostración con corpus ruso de chistes. | MIT, conserva avisos del runtime upstream; último commit observado: 2026-08-09. Requiere ESP-IDF y 16 MB Flash/8 MB PSRAM. | **Confianza media.** Buen candidato para estudiar PIE SIMD, pero cifra autodeclarada, repositorio con actividad limitada y benchmark no normalizado frente a Rust/C u otros modelos. |
| [BareiroJorge/esp32-llm-commands](https://github.com/BareiroJorge/esp32-llm-commands) | Transformer especializado de ~580 K parámetros; ESP32-S3 N16R8, dos cores, PSRAM. Traduce español/inglés a un DSL fijo para GPIO, PWM, servo, frecuencia y lecturas ADC. | Exact match declarado: 98,9% inglés / 99,1% español en validación generada desde plantillas; banco manual: 30/31 inglés y 31/31 español. El modelo base ocupa ~2,2 MB. La red sólo propone intención: una tabla C independiente valida pines y operaciones antes de actuar. | MIT, con procedencia MIT conservada para el motor derivado de llama2.c/DaveBben. Último commit observado: 2026-08-17. El autor indica que el firmware español sí se probó en placa; inglés sólo en PC/compilación. | **Confianza media-alta para el patrón de seguridad; media para la calidad.** Muy útil para NL→DSL/JSON seguro, pero el 99% no mide paráfrasis abierta: las plantillas y el banco manual tienen distribución limitada. |
| [Carloscodix/qapla](https://github.com/Carloscodix/qapla) | Entrenamiento desde cero en ESP32-S3 N16R8: transformer de ~319 K, carácter a carácter, vocabulario 31, contexto 32, una capa/bloque y atención causal de una cabeza. | Entrena forward, cross-entropy, backprop manual, SGD con momentum y guarda checkpoints en Flash. La ejecución v1 documentada: 5.000 pasos y ~2 días. Gradcheck: error relativo máximo 1,07e-8; QEMU Xtensa verifica el kernel. El autor estima ~11 días para 40.000 pasos. | Apache-2.0; corpus Klingon Apache-2.0 y corpus extendido con Tatoeba CC BY 2.0 FR/atribución. Último commit observado: 2026-08-26; incluye recuperación tras reset y escrituras Flash con yield cada 64 KB. | **Confianza media en la ejecución/ingeniería; baja en capacidad lingüística.** No es un chatbot ni demuestra semántica general: la versión publicada carece de split de validación y advierte riesgo de memorización. Sí es un caso valioso de entrenamiento real en MCU. |
| [imFARSI/NanoMind-S3](https://github.com/imFARSI/NanoMind-S3) | Transformer denso Stories-15M/LLaMA-2, 15,206 M parámetros, 6 capas, vocabulario 32 K, contexto 256; ESP32-S3 N16R8. INT4, Flash MMU y KV/activaciones en PSRAM. | Modelo INT4 de 7,49 MB, KV cache declarado de 3,54 MB y tokenizer ~150 KB; ~2,96 tok/s en el ejemplo publicado. Dos cores LX7 a 240 MHz. | MIT; último commit observado: 2026-08-07. Incluye firmware y exportador, pero la evidencia pública revisada se apoya principalmente en README/demo. | **Confianza media-baja.** Interesante como baseline denso frente a PLE; faltan gates de paridad y evaluación de calidad comparables a esp32-ple. |
| [iamankushpandit/esp_ai](https://github.com/iamankushpandit/esp_ai) | Asistente de voz local completo en ESP32-S3 FNK0104B: WakeNet, Conformer STT, LLM Q4, SVOX Pico TTS, pantalla, micrófono/altavoz y SD. STT y LLM se ejecutan en fases separadas para reutilizar 8 MB de PSRAM. | TinyTalk v8 de 19,7 M: 5,4–5,9 tok/s; GGUF delphi 6,4 M: 7,3 tok/s; stories260K: 30 tok/s. STT: 2,7–4,6 s para 1,4–2,9 s de audio; turno hablado ~6–9 s. Declara 99,2% en formulaciones vistas frente a 63,3% en paráfrasis. | Código GPL-3.0-or-later. El README declara Conformer STT Apache-2.0 y pesos CC-BY-4.0, SVOX Apache-2.0 y componentes MIT/Espressif; algunos pesos/datasets heredan restricciones no comerciales. Último commit observado: 2026-11-09. | **Confianza media-alta como integración demostrable; media en las cifras de calidad.** El resultado más completo de voz local, pero revisar licencias de cada artefacto y la brecha de generalización antes de uso de producto. |
| [Low-Zi-Hong/ESP32s3-LLM-Cluster](https://github.com/Low-Zi-Hong/ESP32s3-LLM-Cluster) | Un maestro + seis nodos ESP32-S3 N16R8; Qwen2-0.5B base, vocabulario podado a ~386 M parámetros, pesos ternarios 1,58-bit; pipeline por capas sobre SPI daisy-chain. | Autor declara ~0,11 tok/s (~9 s/token) y reconoce que el modelo de ejemplo está muy sobreajustado. Es una prueba de particionado, no un asistente práctico. | MIT; último commit observado: 2026-10-08. Incluye scripts de empaquetado/firmware y guía de cableado. | **Confianza baja-media.** Repositorio útil para estudiar particionado SPI, pero rendimiento y calidad limitan su prioridad. No confundir capacidad total distribuida con velocidad útil. |
| [lspr98/conformer-stt-s3](https://github.com/lspr98/conformer-stt-s3) | Conformer CTC de 13,1 M parámetros, destilado y cuantizado desde NVIDIA stt_en_conformer_ctc_small; ESP32-S3, 256 KB SRAM + 4 MB PSRAM + 14 MB Flash. | WER publicado por subconjunto; para 8,28 s de audio declara 13,39 s de inferencia en DevKitC-1 y 13,66 s en XIAO S3 Plus. No es tiempo real. Usa SIMD int8, alineación de 16 bytes, fusión de operadores y dos cores. | Apache-2.0 para el repositorio; último commit observado: 2026-07-19. | **Confianza media.** Referencia sólida de distilación/ASR y pipeline de voz, no un LLM generativo. Hay que revisar la licencia del checkpoint/pesos por separado. |

### 2. Actualizaciones sobre proyectos ya archivados

- **Rust frente a C — [Bellman281/esp32-tinyLLM](https://github.com/Bellman281/esp32-tinyLLM):** el README actual detalla 8,20 tok/s en C y 10,50 tok/s en Rust, un 28,2% más, con salida byte-identical; --fast-mspi declara 10,89 tok/s, pero depende de un ajuste experimental de bus a 120 MHz que el autor no recomienda como configuración normal por sensibilidad térmica. Hay 16 ficheros de test y 38 tests descritos; último commit observado 2026-08-20. Código Apache-2.0, con componentes vendorizados MIT. La comparación es valiosa porque mantiene placa/modelo y exige paridad, aunque sigue siendo evidencia del autor.
- **Distribución ESP-NOW — [wladimiravila/esp32s3-distributed-ai](https://github.com/wladimiravila/esp32s3-distributed-ai):** la descripción técnica comunitaria detalla fragmentación de mensajes en bloques de 246 bytes útiles, secuencia/ACK y reensamblado de embeddings de ~3,6 KB en ~15 fragmentos. El autor reconoce que todavía no implementa retransmisión automática ante pérdida. Esto debe tratarse como riesgo de fiabilidad, no como un detalle menor.
- **Cluster SPI ternario:** ahora hay un repositorio MIT concreto para el caso de siete nodos; el dato útil es la contrapartida: 1,58-bit permite alojar ~386 M parámetros, pero el throughput publicado cae a ~0,11 tok/s.
- **MoE desde Flash:** no se encontró en este corte una implementación nueva con evaluación reproducible que supere el caso comunitario ya archivado de 5,2 M/16 expertos/INT4. Sigue siendo una hipótesis prioritaria, no una capacidad confirmada.
- **Espressif esp-zerocode-blocks:** se mantiene el resultado previamente archivado de esp-tinylm (26,7 tok/s S31 / 17,6 tok/s S3) y parser NL→JSON de 270 KB con 88,8% exact match. No se ha reejecutado en esta campaña.

### 3. Papers y literatura técnica

- [Deeploy — arXiv:2408.04413](https://arxiv.org/abs/2408.04413): compilación de SLMs para MCU heterogéneos RISC-V con extensiones y NPU; reporta 340 tok/s y 490 µJ/token en TinyStories sin memoria externa. No es ESP32 ni comparable directamente: sirve como referencia de co-diseño y techo de hardware especializado.
- [CHIMERA — arXiv:2606.02358](https://arxiv.org/abs/2606.02358): propuesta de AI-MCU en 22 nm con nueve cores RV32, acelerador Transformer y subsistema L2 compartido; declara 3,1 TOPS/W y 563 Gb/s agregados. Es arquitectura de investigación, no una placa de desarrollo disponible para réplica inmediata.
- [TinyVLM — arXiv:2603.00136](https://arxiv.org/abs/2603.00136): detección zero-shot en MCU mediante destilación vision-language, Matryoshka embeddings y almacenamiento cuantizado de prototipos en Flash, con presupuesto inferior a 1 MB. No es un LLM generativo, pero sí una línea relevante para IA multimodal embebida.
- [Systematic review: Language and Transformer Models with ESP32-class Microcontrollers](https://jurnal.unpad.ac.id/ijmt/article/view/72405/0): revisión PRISMA de 2026 que separa despliegue cloud-assisted, edge-assisted y totalmente residente. Su conclusión coincide con la lectura de este dossier: no se demuestra un LLM conversacional generalista ejecutándose íntegramente en ESP32; los resultados son modelos especializados y tareas acotadas. Es una fuente secundaria; la calidad editorial debe evaluarse antes de usarla como referencia fuerte.

### 4. X.com y Reddit: cobertura y límites

Reddit aporta las pistas comunitarias enlazadas arriba: 4,4 M PLE, TinyLM de 28,9 M, 15,2 M denso, 56 M distribuido, cluster ternario, transformer de comandos de ~582 K y entrenamiento desde cero en el propio S3. Se priorizaron los repositorios enlazados por los autores frente a los posts.

La búsqueda indexada de X.com no devolvió publicaciones individuales que pudiera atribuir con seguridad a autor/fecha y enlazar como evidencia primaria. Se mantienen búsquedas reproducibles, no citas de posts:
- [ESP32 + LLM](https://x.com/search?q=%22ESP32%22%20%22LLM%22&src=typed_query)
- [ESP32-S3 + BitNet](https://x.com/search?q=%22ESP32-S3%22%20%22BitNet%22&src=typed_query)
- [Per-Layer Embeddings + ESP32](https://x.com/search?q=%22Per-Layer%20Embeddings%22%20ESP32&src=typed_query)

### 5. Lectura técnica consolidada

1. **La jerarquía de memoria manda más que el número bruto de parámetros.** PLE deja la tabla dispersa en Flash; el output head secuencial puede ser el verdadero cuello de botella. esp32-ple cuantifica 741 KB/token y demuestra que el modelo puede ejecutarse incluso sin PSRAM en un ESP32 clásico.
2. **La vía ARM ya tiene evidencia ejecutable.** Cortex-M33 DSP y DMA alcanzan 25 tok/s en Pico 2 W; M55/Helium está verificado bit a bit en simulación, pero aún falta una placa M55 física con latencias/energía.
3. **INT4 en pesos + activaciones int8** parece el equilibrio más transferible. La calidad del modelo PLE en Pico cambia poco según sus pruebas; el coste real debe medirse por capa y con golden logits.
4. **El tamaño no equivale a capacidad.** 28,9 M PLE y 15,2 M denso siguen siendo modelos TinyStories de continuación narrativa; el 580 K de comandos funciona precisamente por especialización de dominio.
5. **Para actuar sobre hardware, el modelo no debe tener autoridad de seguridad.** El patrón de esp32-llm-commands —modelo → DSL fijo → validador determinista → periférico— es preferible a ejecutar directamente JSON libre o llamadas de herramienta generadas.
6. **MoE/Flash y clusters siguen sin prueba de utilidad práctica suficiente.** Más parámetros repartidos no compensan automáticamente el tráfico de activaciones, la latencia entre nodos, fragmentación, reintentos y sincronización.
7. **La voz completa es posible, pero con latencia y presupuesto de memoria estrictos.** esp_ai alterna STT y LLM para reutilizar arenas; el Conformer separado confirma que transcribir audio sigue siendo más lento que tiempo real en estas placas.

### 6. Recomendaciones de experimentos LEONES

| Prioridad | Experimento | Qué debe medir | Criterio de aceptación |
|---|---|---|---|
| P0 | Replicar esp32-ple en ESP32-D0WD y/o Pico 2 W | Flash bytes/token, ancho de banda, latencia por etapa, KV, RAM pico, energía, tokens/s y hash de salida | Golden match; repetir al menos 3 veces con misma build/modelo; separar tiempo físico de instrucciones simuladas |
| P1 | Comparar kernels scalar C, DSP M33 y Helium M55 con el mismo modelo y vectores | ciclos/instrucciones, throughput, top-1/PPL, efectos de FMA/redondeo y coste de cuantizar activaciones | 42/42 vectores bit-exact; mismo golden; no presentar QEMU/FVP como medición de latencia |
| P1 | Replicar esp32-ai-idf PIE SIMD frente a C/Rust en S3 | ms/token por etapa, throughput end-to-end, tráfico PSRAM, uso de dos cores, tamaño binario | Igual modelo, prompt, contexto y sampling; top-5/logit parity; no aceptar comparaciones con corpus/modelos distintos |
| P1 | Probar esp32-llm-commands en español | Exact match fuera de plantillas, paráfrasis, negaciones, pines inválidos, conflictos de actuadores, secuencias y rechazos | El validador C debe bloquear siempre pines/acciones no permitidos, incluso con salida malformada o adversarial |
| P2 | Comparar NanoMind denso vs PLE con tarea TinyStories común | bytes leídos/token, PSRAM/Flash, KV, TTFT, tokens/s, PPL y repetición | Mismo tokenizer, corpus, contexto y protocolo; registrar diferencias de calidad, no sólo velocidad |
| P2 | Evaluar esp_ai + Conformer como pipeline de voz | RTF de STT, latencia de turno, picos de PSRAM, batería/energía, WER y exactitud de respuestas/paráfrasis | Fases de memoria sin solapamiento accidental; reproducir con audio fijo y registrar licencias de cada modelo |
| P2 | Instrumentar cluster SPI/ESP-NOW | bytes/activación, latencia por salto, pérdida, reintentos, colas, backpressure, tokens/s y energía total | Protocolo tolerante a pérdida y comparación frente a una sola placa; descartar claims de capacidad sin throughput útil |
| P2 | Reproducir Qapla con validación holdout y cortes de alimentación | gradcheck, curva train/val, recuperación, Flash writes, duración y calidad de generación | No aceptar pérdida de entrenamiento como prueba de generalización |

**Estado de evidencia LEONES:** cero reproducciones físicas nuevas en esta actualización. Los números de las tablas son claims externos o tests publicados por sus autores; no se deben introducir en el catálogo de benchmarks LEONES como resultados propios.

## Próximos pasos

- [ ] Priorizar esp32-ple como referencia ARM/Flash y preparar una campaña reproducible con golden files.
- [ ] Fijar commits y hashes de modelo/tokenizer antes de cualquier réplica.
- [ ] Hacer una comparación C/Rust/PIE SIMD sólo con modelo y protocolo idénticos.
- [ ] Añadir un gate de seguridad NL→DSL con casos adversariales en español.
- [ ] Mantener MoE Flash y clusters como líneas exploratorias hasta tener trazas de tráfico, fiabilidad y rendimiento.
- [ ] Mantener separadas las mediciones físicas LEONES, los tests de los autores y las cifras de simuladores.

## Próximos pasos

- [ ] Inspección recursiva y fijado de commits/licencias de cada repositorio.
- [ ] Matriz hardware-modelo-arquitectura y memoria.
- [ ] Protocolo común de benchmark y checklist de evidencia.
- [ ] Seleccionar dos experimentos: PLE single-node y MoE Flash.
- [ ] Evaluar cluster distribuido sólo tras obtener mediciones de tráfico y latencia.
- [ ] Automatizar prospección y actualización del catálogo mediante GitHub Actions/PR.



## Prospección 2026-11-30 — corte 24–30 de noviembre

### Resumen de cambios respecto al corte del 23-11

- **Cambio verificable en la semana:** micro-qwen3-esp32 publicó v1.2.1 (25-11) y v1.2.2 (29-11). La última actualización es principalmente de interfaz; el motor y los pesos son los de v1.2.1. La campaña del autor informa 86,2 tok/s en el benchmark de arranque y 75,2 tok/s en una historia de 131 tokens. Se mantiene la comparación de paridad con host.
- **Hallazgo tardío, no cambio semanal:** Atome LM integra un bloque híbrido SSM + atención dispersa + convolución local, router por token y pesos ternarios; tiene demo física y artefactos reproducibles.
- **Hallazgo tardío:** ESP-LLM propone perfiles MoE/BitNet para ESP32-S3, ESP32 y ESP8266, con pesos residentes en Flash y caché de experto en PSRAM; no publica throughput ni evaluación de calidad y no declara licencia.
- **Actualización de la línea Needle:** NeedleBench, fork de andrisgauracs/needle-2-esp32, añade monitor WebSerial, flasher, variantes de firmware y una simulación de hervidor. El modelo/engine de base ya figuraban en el dossier.
- **Sin cambio de código detectado desde el corte anterior:** esp32-ple, el cluster de 56 M por ESP-NOW y el cluster de siete nodos SPI/BitNet. PLE continúa siendo la referencia de streaming de Flash con benchmark documentado.
- No se encontraron publicaciones nuevas directamente relevantes en X ni en Reddit durante los últimos siete días indexados. Los posts de cluster y el recopilatorio comunitario de octubre ya estaban en el dossier.
- No se encontró un nuevo paper/arXiv de LLM directamente ejecutable en MCU en la ventana semanal. La revisión *Tiny Transformers for TinyML: A Systematic Review of Deployment Readiness, Trustworthiness, and Benchmarking* es material metodológico relacionado, pero no una nueva demostración de LLM en ESP32.

### Candidatos y evaluación

| Recurso | Hardware / arquitectura | Claims publicados, memoria y rendimiento | Licencia / actividad | Confianza documental / riesgo |
|---|---|---|---|---|
| [olanokhin/micro-qwen3-esp32](https://github.com/olanokhin/micro-qwen3-esp32) | ESP32-S3 N16R8; 1.056.656 parámetros, 3 × 112, Qwen3-style, GQA, QK-norm, RoPE, SwiGLU, vocabulario 4.096 y contexto 256. W4R de 4 bits. | 676.934 bytes (~0,68 MB); 86,2 tok/s en el benchmark de arranque; 75,2 tok/s en la historia de 131 tokens; 30/30 ordenaciones aleatorias de las palabras de entrada coincidieron entre host y placa (paridad de story-order, según el autor) y 49/60 tokens greedy coincidentes con la referencia en el test de paridad descrito por el autor. No equivale a evaluación general de calidad. | Apache-2.0. v1.2.1: 25-11; v1.2.2: 29-11 (UI; motor/modelo sin cambio). | **Alta** para la existencia del código y los tests publicados; **media** para rendimiento/calidad independiente. El corpus es TinyStories; contexto y dominio muy estrechos. |
| [TilelliLab/atome-lm](https://github.com/TilelliLab/atome-lm) | C99, byte tokenizer, routed ternary, bloque SSM + sparse attention + local convolution. Configuración de ~60 K parámetros por defecto; checkpoint de 944 K. | 20 KB en la configuración por defecto; checkpoint 944 K: 271 KB. Demo física en ESP32-WROOM-32, ~1 tok/s. En TinyStories, 3.000 steps y un seed: 6,31 PPL vs 8,12 a parámetro fijo y 6,31 vs 13,10 a Flash fija; la ventaja se revierte a 944 K, donde el baseline vanilla FP32 gana ~11 %. Paridad Python/C99 y QEMU Cortex-M3; los artefactos no sustituyen la evaluación de tarea. | Apache-2.0; DOI Zenodo; último commit consultado: 08-07-2026 (traducciones/documentación). | **Media-alta**: código, tests, checkpoint, log y binario; **sin validación LEONES**. Capacidad muy limitada y resultado dependiente de dataset/seed. |
| [ahmedbarakat207/espllm](https://github.com/ahmedbarakat207/espllm) | C++/Arduino; MoE top-1, BitNet ternario, INT8 activations, MQA, RoPE, SwiGLU y arena. S3: 65,4 M / 36 expertos por capa / contexto 512; ESP32 clásico: 10 M / contexto 64; ESP8266: 1,8 M / contexto 28. | S3: 15,6 MB de Flash, 8 MB PSRAM, arena declarada 4 MB; ESP32: 2,7 MB Flash y 160 KB arena (141,8 KB calculados); ESP8266: 0,71 MB Flash y 40 KB BSS. QAT y dataset sintético de 99.823 pares (~2,4 M tokens). **No publica tok/s, PPL ni benchmark físico reproducible.** | **Sin LICENSE detectada**; último commit consultado 13-09-2026. | **Baja-media**: arquitectura y código inspeccionables; claims de capacidad sin benchmark. README mezcla representación Base-3 (5 pesos/byte) y una descripción 2-bit/4 pesos por byte; auditar exportador, layout y tamaños antes de confiar en ellos. No integrar ni redistribuir sin licencia. |
| [saadcaffeine/needlebench](https://github.com/saadcaffeine/needlebench) (fork de [andrisgauracs/needle-2-esp32](https://github.com/andrisgauracs/needle-2-esp32)) | ESP32-S3 N16R8; Needle 2, ~45 M; C99 independiente; pesos mapeados a Flash; contexto 256. WebSerial, TUI y flasher. | 13,1 MB de modelo en Flash; KV cache ~3,5 MB; 534 ms/token (1,87 tok/s); prime ~51 s. Calls reportados: 38 s con reasoning y 27/17 s en variantes con reasoning desactivado. 18/18 tests de gramática, 15/15 tokenizer y forward vs NumPy ~2,5e-5 con argmax idéntico según el autor. | Apache-2.0 para fork/engine y modelo Needle 2 (Cactus Compute). Actualización del fork: 25-10-2026. | **Media** para tests y demo reportados; **no LEONES**. Grammar-constrained JSON no es autorización semántica. El hervidor es una simulación con NeoPixel; no conectar actuadores de potencia sin interlocks externos. |
| [dellisankar508/esp32-ple](https://github.com/dellisankar508/esp32-ple) — **sin cambio** | 4,4 M, PLE, int4, Flash-streaming; ESP32-D0WD y Pico 2 W. | 2,5 MB modelo; 741 KB/token; RAM 222 KB; KV int8 128 posiciones/147 KB. ESP32: 15,9 tok/s; Pico 2 W: 25,0 tok/s (DMA head); golden MATCH. | MIT; último commit 28-10-2026. | **Alta** para protocolo/tests publicados; **sin réplica LEONES**. No usar FVP/QEMU instruction counts como latencia física. Ya estaba en el dossier. |
| [doryiii/esp32-llm](https://github.com/doryiii/esp32-llm) | Port llama2.c C; INT8 PIE SIMD y ESP-DSP; 260 K F32 y 3,3 M INT8. | ~30 tok/s en 260 K F32 y ~12 tok/s en 3,3 M INT8 según README; embedding dequantization on-the-fly; no usa el segundo core por límite de banda. | **Sin LICENSE detectada**; un commit inicial (20-03-2026). | **Baja-media**, claim del autor; no añade evidencia nueva frente a los antecedentes ESP-DSP/PIE. |
| [Aizhee/arduino-bitneural32](https://github.com/Aizhee/arduino-bitneural32) | Biblioteca general de redes (no LLM generativo); ternario, 2-bit packing, Flash y 15+ capas; compilador/QAT Python separado. | Activaciones float/int8/int16/int32; no hay benchmark de generación de texto. | MIT; último commit 10-02-2026. | **Media** como biblioteca TinyML adyacente; no promover a catálogo de LLMs generativos. |
| [solidbranch3553/esp32-0.2B-llm](https://github.com/solidbranch3553/esp32-0.2B-llm) | Claim de Transformer de 200 M en ESP32-S3 con 8 MB PSRAM y MicroSD externa. | README corto; repositorio de ~22 KB; no se aportan métricas, evaluación de calidad, artefactos del modelo ni descripción cuantitativa verificable. | **Sin LICENSE detectada**; último commit 18-09-2026. | **Muy baja**; mantener en observación, no reproducir ni redistribuir sin licencia/modelo y protocolo claros. |

### Lectura técnica por líneas

- **PLE / Flash:** no hay nueva medición de streaming MoE. esp32-ple continúa demostrando acceso a pesos desde Flash sin cargar el modelo a RAM y DMA para el output head en Pico 2 W; su modelo y benchmark no cambiaron esta semana.
- **MoE / Flash:** ESP-LLM es una arquitectura tardía a inspeccionar, pero la lectura selectiva top-1 de expertos, el layout de pesos, la caché PSRAM y el coste de router todavía carecen de trazas y latencia publicadas. El claim de tamaño no es prueba de throughput.
- **Ternario / BitNet:** Atome es la referencia más útil de este corte para investigar el límite de capacidad en sub-1M, porque muestra tanto el resultado favorable a presupuesto fijo como la reversión a 944 K. BitNeural32 es una biblioteca de TinyML, no un LLM.
- **DSP/SIMD y C/Rust:** no hay nueva comparativa. PLE mantiene C scalar/int8/DSP/Helium con golden tests; doryiii añade PIE/ESP-DSP. El antecedente Rust PLE permanece sin actualización detectada.
- **KV / contexto:** micro-qwen3 (256), Needle (256), PLE (128) y ESP-LLM (512/64/28 por perfil) usan presupuestos distintos; no comparar tokens/s sin fijar contexto, tokenizer, prompt, salida, sampling, cache, clock y ubicación de pesos.
- **Tool calling / NL→JSON:** NeedleBench añade una herramienta de experimentación útil, pero la gramática garantiza forma y límites declarados, no intención segura, validez de estado ni permiso para accionar GPIO. Los handlers deben validar de forma independiente, rechazar defaults peligrosos, aplicar interlocks y registrar la acción.
- **Clusters:** no hay nueva evidencia de escalado SPI/ESP-NOW en la ventana. Mantener el cluster de 56 M y el cluster SPI de siete nodos como líneas existentes, sin repetir sus claims.

### Papers, Reddit y X

- **ArXiv:** no se identificó un paper nuevo de LLM directamente ejecutable en MCU en la ventana 24–30 nov. Mantener como referencia la literatura de BitNet b1.58, kernels y PLE ya catalogada.
- **Review:** [Tiny Transformers for TinyML: A Systematic Review of Deployment Readiness, Trustworthiness, and Benchmarking](https://www.mdpi.com/1999-5903/18/11/589) — útil para diseñar protocolo y gates de trustworthiness; incluye workloads TinyLLAMA/Tiny Transformer en plataformas extreme-edge, no una nueva ejecución ESP32.
- **Reddit:** no se identificó un post relevante nuevo en los últimos siete días. El recopilatorio de 17-10-2026 y los posts de clusters de julio/agosto ya estaban en el dossier; no se reintroducen.
- **X.com:** las búsquedas web indexadas no devolvieron publicaciones verificables nuevas de autor sobre los candidatos. Se mantiene la limitación de búsqueda/indexado; no se afirma cobertura exhaustiva de X.

### Evidencia LEONES

0 nuevas validaciones físicas, builds o benchmarks LEONES en esta actualización. Todas las velocidades, PPL, hashes, paridades y resultados de tests anteriores son **claims/artefactos de terceros**, aunque sus autores los acompañen de código o logs. Ninguno se promueve a MEASURED.

### Experimentos recomendados

| Prioridad | Experimento | Métricas / gate |
|---|---|---|
| P0 | Replicar micro-qwen3-esp32 v1.2.1/v1.2.2 en ESP32-S3 N16R8, con 30 seeds fijos y salida de 131 tokens | Golden/parity, tok/s por fase, TTFT, Flash/RAM/KV, energía, hashes y quality holdout TinyStories; separar benchmark de arranque de generación. |
| P1 | Replicar Atome 60 K y 944 K en ESP32-WROOM-32 | bytes Flash/RAM, tok/s, context, PPL y exactitud de tarea; repetir seed/corpus; incluir baseline vanilla a igual presupuesto. |
| P1 | Comparación PLE 4,4 M vs micro-qwen3 en la misma placa | Mismo prompt/context/sampling; tokens/s, bytes/token, RAM, KV, Flash y energía. No comparar cifras de README con hardware distinto. |
| P1 | Auditoría documental y de exportación ESP-LLM (sin integración/redistribución) | Resolver packing Base-3/2-bit, hashes, tamaños de pesos, routing/cache y ausencia de licencia; exigir benchmark y quality holdout antes de una campaña. |
| P2 | NeedleBench: suite de schema/tool calls adversariales en host y dispositivo | Exact-match, rechazo, semántica, límites, GPIO inválidos, negación, defaults, spoofing de schema y autorización externa; no conectar actuadores. |
| P2 | Mantener cluster SPI/ESP-NOW en espera de una traza útil | Bytes/activación, latencia por salto, pérdida, backpressure, tokens/s y energía; no usar instrucción/s de simulador como latencia. |

**Criterio de promoción:** no alterar prioridades ni aceptar candidatos automáticamente. Fijar commit, licencia de código/modelo, hashes, tokenizer, hardware, build, contexto, protocolo y artefactos antes de una campaña LEONES.



## Prospección 2026-12-07 — corte 2026-11-30 a 2026-12-07

### Resumen y deduplicación

No se detecta una nueva demostración de LLM autónomo en MCU con evidencia pública suficiente publicada entre el 30-11 y el 07-12. El post comunitario más reciente (Reddit, 05-12) describe un nodo ESP32 LoRa/BLE que recoge sensores y hace de puente; el STT, Gemma cuantizado y el vault se ejecutan en un teléfono, no en el ESP32. Se excluye del catálogo de LLM ejecutables en MCU.

Se añade un repositorio no presente en el corte anterior (Super-mini-AI) y se profundiza la auditoría de ESP32-Tiny-LLM, que ya figuraba como referencia greenhouse en el dossier, además de ampliar dos líneas ya catalogadas. No se duplican micro-qwen3, Atome, ESP-LLM, NeedleBench, PLE, los clusters, doryiii ni los antecedentes de MoE/Flash.

**Estado LEONES:** cero builds, flasheos, ejecuciones o validaciones físicas nuevas. Todos los números siguientes son claims de terceros o tests de sus propios autores; ninguno se promueve a MEASURED.

### Nuevo candidato y auditorías ampliadas

| Proyecto / fuente | Arquitectura, hardware y memoria | Métricas publicadas | Licencia, ejecutabilidad y evaluación | Confianza / riesgo |
|---|---|---|---|---|
| [Ngducok/esp32s3-Super-mini-AI](https://github.com/Ngducok/esp32s3-Super-mini-AI) | Micro-transformer autoregresivo C++/ESP-IDF, 118.784 parámetros, 3 capas, d=64, 4 heads; ESP32-S3 Super Mini sin PSRAM externa. Declara 161 KB SRAM pico y 24,5 KB KV; firmware 1,44 MB. | README declara 20,03 tok/s medianos (100×128 tokens), burst 57,7 tok/s, TTFT 15,5 ms, P95 51,81 ms, PPL 44,8 INT4 G32 vs 42,1 FP32, 28,83 mJ/token y 1,72 M tokens/24 h sin deriva. También afirma 2,40× GEMV SIMD y 16,88× FastMath LUT. | MIT. Firmware ESP-IDF, runtime Arduino, microquant INT8/INT4/BitNet y scripts de benchmark/energía. Código aparentemente ejecutable; resultados físicos no son LEONES. | **Media**: código y metodología detallada; falta reproducción independiente y auditoría de scripts, revisión de placa y alimentación. PPL 44,8 implica capacidad lingüística limitada; no inferir utilidad conversacional general. |
| [marcelpetrick/ESP32-Tiny-LLM](https://github.com/marcelpetrick/ESP32-Tiny-LLM) | Decoder-only C99 con BPE, causal attention/KV, RoPE, GQA/MQA, SwiGLU, INT8/W8A32/W8A8; modelo greenhouse ~788 K parámetros / 804 KiB; variante Q4 ~446 KiB; ESP32-S3 N16R8 objetivo. | Autor declara 88–100% de precisión de acciones según suite, 99,5% exactitud para hechos recuperados y +17 puntos en formulaciones no vistas tras distilación de Qwen3.5-4B. Runtime y paridad Python/C y llama2.c se prueban en host; firmware compila y arranca en QEMU. El plan indica que espera placa para P10: velocidad real MCU no medida. | GPL-3.0-or-later; artefactos de terceros tienen avisos separados. Pipeline Python/PyTorch, C99, Docker/web, ESP-IDF y QEMU. Muy buena reproducibilidad host, pero **sin benchmark físico ESP32-S3**. | **Alta** en transparencia y reproducibilidad host; **baja** en rendimiento MCU aún no medido. Revisar licencias de datasets/modelos y posible sobreajuste a suites sintéticas. Interesante para distilación y seguridad de actuadores. |
| [Borjan Ladinski — 500M-Parameter LLM on ESP32-C3](https://borjan.ladinski.com/articles/500m-llm-esp32-c3/) | ESP32-C3 RISC-V realiza cómputo Transformer mientras recibe pesos desde un ordenador externo. No es modelo residente en Flash MCU ni inferencia autónoma/offline. | Artículo publicado 25-11-2026; el resumen accesible no basta para fijar throughput, latencia o calidad verificables. | Blog técnico; revisar implementación y protocolo antes de considerar benchmark. No equivale a Flash streaming local: el enlace host↔MCU forma parte del sistema. | **Media-baja** como arquitectura de offload; **no elegible** para “LLM autónomo en MCU”. Útil como baseline host-assisted, midiendo ancho de banda, framing, jitter, fallos y consumo del host. |

### Actualizaciones y lecturas complementarias de proyectos ya conocidos

- **[Bellman281/esp32-tinyLLM](https://github.com/Bellman281/esp32-tinyLLM) — Rust vs C:** ya figuraba en el dossier. El README detalla comparación en misma placa/modelo: C 8,20 tok/s (122,0 ms/token), Rust 10,50 tok/s (95,2 ms), modo experimental fast-mspi 10,89 tok/s (91,8 ms). El autor declara 400 tokens byte-identical entre firmwares, digest de salida comprobado en host/placa, 38 tests y 16 ficheros de test. Apache-2.0 para el repo; componentes vendorizados mantienen MIT. El modo 120 MHz no es configuración por defecto y el autor advierte sensibilidad térmica; excluirlo del baseline. Sigue siendo TinyStories, no un asistente de instrucciones.
- **[Oído — arXiv:2610.13447](https://arxiv.org/abs/2610.13447):** no es LLM generativo, sino ASR Conformer-CTC open-vocabulary ejecutado en ESP32-S3 físico. El paper declara 13 M parámetros INT8, SIMD, 8 MB PSRAM/16 MB Flash y 3,70/8,23 WER en LibriSpeech test-clean/other; el cómputo en placa tarda 1,97× la duración del audio en un core. El schedule de dos cores falla en silicio y se desactiva. Referencia transferible para kernels SIMD, cuantización y validación física; no listarlo como LLM.
- **Reddit 05-12-2026 — [ESP32 LoRa/BLE telemetry node](https://www.reddit.com/r/esp32/comments/1yd4zlv/i_built_a_custom_esp32_lora_sensor_telemetry_node/):** el autor confirma que STT, Gemma cuantizado y vault local corren en un Samsung S23 Ultra; el ESP32 recoge sensores, usa LoRa/Meshtastic y hace puente BLE. Clasificar como IoT + smartphone LLM, no MCU LLM.

### Revisión por líneas técnicas

| Línea | Resultado del corte | Decisión |
|---|---|---|
| PLE / embeddings por capa | Sin nueva réplica o mejora semanal verificable. Rust PLE sigue siendo el comparador C/Rust más detallado; greenhouse aporta distilación de dominio, pero sin placa. | Mantener PLE como P0; comparar mismo modelo, board, tokenizer, contexto y corpus. |
| Pesos en Flash / streaming | Super-mini AI declara firmware 1,44 MB y modelo pequeño; no prueba streaming de decenas de MB. El blog C3 transmite desde PC, no desde Flash local. | Separar Flash/XIP local, PSRAM, SD y streaming externo. |
| MoE con streaming Flash | Sin nueva evidencia física con trazas de router, bytes/expert/token y latencia de page/cache. | No promover ESP-LLM ni claims comunitarios a benchmark. |
| Tiny Transformers / distilación | ESP32-Tiny-LLM ofrece ficha completa de entrenamiento, evaluación y seguridad de dominio; falta HIL. | Auditoría documental y futura réplica host→QEMU→placa. |
| INT4 / ternario / BitNet | Super-mini incluye microquant y PPL INT4/FP32 declarada; no demuestra superioridad de BitNet a igual presupuesto. | Exigir PPL y calidad de tarea a igual Flash/RAM, más exactitud de kernel y coste de dequant. |
| DSP/SIMD | Super-mini declara GEMV 128-bit SIMD; Oído aporta medición física y una advertencia sobre paralelismo dual-core. | Replicar kernel aislado y comprobar salida exacta; no asumir que multicore mejora. |
| Rust vs C | Bellman ya conocido ofrece 28,2% de mejora declarada con paridad byte a byte; fast-mspi es experimental. | Auditoría primero; no sustituir C por Rust sin medir mismo workload. |
| KV/contexto | Super-mini: KV 24,5 KB y ring buffer deslizante; greenhouse: KV int8, pero placa pendiente. | Registrar truncado, sliding window, posiciones RoPE y coste/token; contexto nominal no equivale a útil. |
| NL→JSON/tool calling | Greenhouse valida acciones en firmware tras salida del modelo. | Modelo sin autoridad: parser + allowlist + estado + interlocks + rechazo. |
| Clusters SPI/ESP-NOW | Sin novedad verificable esta semana. | Mantener exploratorio hasta publicar trazas de tráfico, pérdida, backpressure, tokens/s y energía. |

### Papers, Reddit y X

- **ArXiv:** no se encontró un paper nuevo de LLM generativo autónomo en MCU. Oído (09-10-2026) es ASR, pero aporta evidencia metodológica transferible para cuantización/SIMD y validación física.
- **Reddit:** el post reciente del 05-12 no ejecuta el LLM en el ESP32; la inferencia está en teléfono. No se encontró una nueva implementación LLM-MCU verificable en r/esp32 o r/esp32projects en la ventana semanal.
- **X.com:** las búsquedas indexadas no devolvieron publicaciones individuales nuevas atribuibles con suficiente certeza. No afirmar cobertura exhaustiva de X.
- **Blogs:** el artículo ESP32-C3/500M es previo al corte semanal (25-11), por tanto hallazgo tardío, no novedad de esta semana. Depende de host externo y queda fuera de ejecución autónoma.

### Experimentos recomendados

| Prioridad | Experimento | Gate de aceptación |
|---|---|---|
| P0 | Auditoría host de Super-mini AI: fijar commit, modelo/tokenizer, scripts, board revision y protocolo | Rebuild limpio; hashes; golden logits/tokens; PPL reproducible; verificar si 20 tok/s incluye web/UI y si energía mide placa completa. No flashear todavía. |
| P1 | Comparación de kernels SIMD Super-mini vs ESP-DSP/PIE con vectores comunes | Igualdad de logits/tolerancias documentadas; ciclos por GEMV, tamaño LUT, RAM/Flash y energía; no aceptar sólo speedup microkernel. |
| P1 | ESP32-Tiny-LLM: auditar manifests/licencias y ejecutar pipeline host/QEMU | Reproducir export INT8/Q4, paridad PyTorch↔C, safety suite y hechos recuperados; QEMU no equivale a HIL. |
| P1 | Reconciliar Rust PLE vs C reference | Mismo firmware, modelo, 400 token IDs y condiciones térmicas; medir clock/temperatura; excluir fast-mspi del baseline. |
| P2 | Oído como caso de estudio SIMD/INT8 | Extraer operador/layout/quantization y contrastar con ESP-DSP; no portar el Conformer completo como LLM. |
| P2 | ESP32-C3 offload externo | Sólo si interesa host-assisted: medir throughput del enlace, overhead de serialización, jitter, backpressure y fallos; etiquetar como no autónomo. |

**Criterio de promoción LEONES:** fijar commit, licencia de código y pesos, hashes, placa/revisión, firmware, protocolo, corpus, tokenizer, contexto y artefactos. Tests host y QEMU conservan etiqueta distinta de HIL físico.


### Verificación de actividad GitHub (revisión API, 2026-12-07)

- Super-mini AI: el repositorio declara última publicación/push el **2026-08-21**; el último commit de la rama principal inspeccionado es una actualización de autor/documentación. Por tanto, es un descubrimiento tardío, no un proyecto con mantenimiento reciente.
- ESP32-Tiny-LLM greenhouse: último push/commit observado **2026-09-30**. La documentación está muy elaborada, pero el proyecto está pausado esperando hardware; no tratarlo como firmware físicamente validado.
- Bellman Rust PLE: último push/commit observado **2026-08-20**. El README detalla 10,50 tok/s, mientras que la descripción corta del repositorio aún indica 9,4 tok/s; conservar la cifra del benchmark documentado con su protocolo y anotar que el metadata/About está desactualizado.
- Los tres repositorios no presentan actividad de código en la ventana 30-11 a 07-12. Esta comprobación de actividad evita confundir la fecha de descubrimiento o de indexación web con la fecha de actualización upstream.
