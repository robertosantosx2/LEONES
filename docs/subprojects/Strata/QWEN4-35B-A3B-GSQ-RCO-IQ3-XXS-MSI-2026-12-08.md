# Qwen4-35B-A3B GSQ-RCO IQ3_XXS — Strata en MSI (2026-12-08)

**Clasificación:** inferencia física completada y medida; evaluación conversacional funcional completada con una incidencia de terminación pendiente.  
**Motor:** Strata fork `alesha-pro/Strata`, commit `6328e2f1e9a0a959a34080ea510818c6107efbd3`.  
**Plataforma:** MSI Thin 15 B12UC · Intel Core i7-12650H · 16 GiB RAM (≈14 GiB disponibles) · NVIDIA RTX 3050 Laptop 4 GiB, sm_86 · Ubuntu 26.04.1 LTS · NVIDIA driver 580.196.07 · CUDA Toolkit 13.4.92.  
**Fecha de ejecución:** 8 de diciembre de 2026 (CET).

## 1. Resultado ejecutivo

Se consiguió cargar y ejecutar localmente el modelo **Qwen4-35B-A3B-GSQ-RCO IQ3_XXS (3,25 bpw)** mediante el runtime nativo de Strata, combinando CPU, CUDA SM86, caché de expertos en RAM bloqueada, caché GPU, perfil experto 40×256 y PLE externa.

La inferencia produjo una respuesta en español técnicamente coherente que contestó la pregunta y enumeró dos limitaciones prácticas. La ejecución de 320 tokens cerró con código 0. La salida contiene, después de `<|im_end|>`, tokens/texto adicional no solicitado; por tanto, la calidad de la respuesta principal queda validada, pero el cierre limpio de turno y la parada en el token de fin **siguen pendientes**.

**Mejor resultado observado en esta campaña:** 15,47 tok/s de prefill y 6,34 tok/s de decode, con prompt de 49 tokens y generación limitada a 320 tokens. Son mediciones de una ejecución concreta, no una mediana ni un benchmark normalizado.

## 2. Modelo y artefactos

- Repositorio HF: [alesha-pro/Qwen4-35B-A3B-GSQ-RCO-Uncensored-GGUF](https://huggingface.co/alesha-pro/Qwen4-35B-A3B-GSQ-RCO-Uncensored-GGUF).
- Archivo principal: `Qwen4-35B-A3B-GSQ-RCO-IQ3_XXS-00001-of-00002.gguf`.
- Tamaño del shard principal: 15.537.914.144 bytes.
- SHA-256 del shard principal: `187f5736fdbb6e5a9446ac3b84f3f161a5c031fb29ebd0d413d62b7ed3d5457d`.
- Archivo trunk preparado para Strata: `Qwen4-35B-A3B-GSQ-RCO-IQ3_XXS-trunk40.gguf`.
- Tamaño trunk40: 15.051.128.128 bytes.
- SHA-256 trunk40: `9d64929a3823271cf857eeae5e2e237c706dbbdb3fa5d976af8540be27d0a23b`.
- Perfil experto: `expert-profile-40x256.bin`, 81.944 bytes, SHA-256 `b4b6390adf9b89a3f81683632b1d36ad6cce1390d49ba7457a95f330b024ee36`.
- Pack Strata: `~/packs/qwen4-gsq-iq3xxs`; 901 tensores indexados, 231 servidos nativamente, 321 conversiones de tensores (80 exactas, 241 redondeadas), arena de 1,74 GiB y compat-BF16 de 0,63 GiB.
- PLE: `Qwen4-35B-A3B-ngram-IQ4_NL.gguf`, 11.520.258.240 bytes, SHA-256 `419b93856e79a6f23381698d3b6b75042c57786af92c3010405b7b808dc4b4`.
- Strata repo: [alesha-pro/Strata](https://github.com/alesha-pro/Strata), commit fijado arriba; binario local `build-msi-sm86/strata`.

Los GGUF, el pack, los pesos, el perfil, la PLE y el binario no se copian al repositorio LEONES. Se conservan en el MSI y se identifican aquí mediante ruta, tamaño y SHA-256 cuando se dispone de ellos.

## 3. Preparación y gates

1. Compilación Release CUDA para SM86 completada; el binario reconoce RTX 3050 Laptop 4 GiB / compute capability 8.6.
2. Perfil `STRP` v1 validado independientemente: geometría 40×256, 10.240 slots, pares únicos y tabla de ranking consistente.
3. GGUF principal descargado e íntegro; split a trunk40 completado: 1.021 tensores, trunk de 40 capas, MTP excluido.
4. Pack IQ3_XXS generado con tokenizer Qwen4; vocabulario 248.320 y 247.587 merges.
5. Carga e inferencia real con `--pack`, `--native`, `--ple-gguf` y `--expert-profile` completada con exit 0.
6. Tokenizer de salida decodificado con `Tokenizer.from_gguf()`; la decodificación recuperó exactamente 96, 192 y 320 IDs en las tres ejecuciones registradas.

**Limitación del verificador PLE:** `native_expert_parity --gguf-ple` no pudo validar la PLE como archivo único porque la PLE declara metadatos de split.count=2 y el verificador abre un único GGUF sin resolver el shard complementario. Esto es una limitación del camino del verificador, no evidencia de corrupción. La PLE sí fue utilizada durante las inferencias (tiempo de PLE reportado por Strata). No declarar validación independiente completa de ambos shards.

## 4. Configuración de inferencia

Configuración común:

- `--pack ~/packs/qwen4-gsq-iq3xxs`
- `--native ~/qwen4-gsq/Qwen4-35B-A3B-GSQ-RCO-IQ3_XXS-trunk40.gguf`
- `--ple-gguf ~/qwen4-gsq/ngram/Qwen4-35B-A3B-ngram-IQ4_NL.gguf`
- `--expert-profile ~/qwen4-gsq/expert-profile-40x256.bin`
- `--pool-workers 4 --prefill 128 --spec 2`
- afinidad CPU 4–7, `nice -n 10`, `ionice -c2 -n7`, supervisión `timeout --signal=TERM 20m`.
- Prompt de 49 tokens, contexto 256 en las dos primeras ejecuciones y 512 en la tercera.
- La plantilla manual empleó reasoning effort off y el formato de mensajes Qwen4; pregunta: definición de modelo de lenguaje y dos limitaciones prácticas.

## 5. Resultados medidos

| Ejecución | Contexto | max-new / tokens emitidos | Prefill | Decode | TTFT | Exit |
|---|---:|---:|---:|---:|---:|---:|
| Smoke conversacional 1 | 256 | 96 / 96 | 16,3 tok/s | 5,46 tok/s | 8,34 s | 0 |
| Conversacional 2 | 256 | 192 / 192 | 15,4 tok/s | 5,98 tok/s | 7,52 s | 0 |
| Conversacional 3 | 512 | 320 / 320 | 15,47 tok/s | 6,34 tok/s | 7,97 s | 0 |

La tercera ejecución tardó 50,476 s en decode; el prefill tomó 3,167 s. El tiempo total medido desde el inicio del proceso hasta el final fue aproximadamente 84 s, incluyendo preparación de memoria y captura de ventanas CUDA.

### Comportamiento de memoria y expertos

- En la segunda ejecución: aproximadamente 3,88–3,89 GiB de expertos residentes en RAM; 528 slots GPU; 3.274,3 MB leídos de archivos durante decode.
- En la tercera ejecución: 4,26 GiB de caché complementaria page-locked, 528 expertos en caché GPU; Strata liberó/reclamó páginas de caché durante la preparación. El log de preflight estimó una caché de archivos capaz de retener el 42 % del conjunto de lectura.
- Tercera ejecución: 2.655 MB de `pread` en 6.281 llamadas; espera de decode por fetches 52,2 ms/ronda; 0,15 GB/s por hilo de lectura según el resumen de tiers.
- Prefill tercero: 3.127 expertos streamed (1.285 por DMA), 213 residentes y 86 enviados a CPU; PLE 0,9 ms.
- Capturas CUDA de ventanas 1, 2, 8 y 16 tokens completadas sin errores (37 ms total).

La contabilidad de expertos y de lecturas depende de la fase (prefill/decode) y de la caché; no sumar métricas de fases distintas como si fueran un único conjunto.

### Especulación

- 96 tokens: 96 rondas; cero borradores aceptados (0/0).
- 192 tokens: 192 rondas; cero aceptados (0/1).
- 320 tokens: 320 rondas; cero aceptados (0/8).
- No hay evidencia de aceleración por speculative decoding en esta configuración. No se debe atribuir la mejora de decode entre ejecuciones a especulación.

## 6. Evaluación semántica

Prompt: «Responde en español, con precisión y brevedad. ¿Qué es un modelo de lenguaje? Explica dos limitaciones prácticas.»

La respuesta de 320 tokens definió correctamente un modelo de lenguaje como sistema de aprendizaje automático basado generalmente en transformers, describió el aprendizaje de patrones y la predicción de secuencias, y explicó:
1. Alucinaciones: información incorrecta o inventada presentada con confianza.
2. Desactualización temporal: límite de conocimiento respecto a la fecha de corte y ausencia de acceso automático a eventos posteriores sin herramientas externas.

La respuesta principal fue coherente, bien estructurada y en español natural. Sin embargo, después de `<|im_end|>` se generaron `<|endoftext|>` repetidos y contenido adicional de estilo prompt/respuesta que no pertenecía a la respuesta solicitada. Esto indica una incidencia de terminación/stop-token o de tratamiento del flujo de salida que requiere investigación en Strata. Por tanto:
- **Respuesta semántica principal:** PASS.
- **Generación de 320 tokens / ejecución completa:** PASS.
- **Parada limpia al cierre de turno:** PENDING.
- **Calidad general del modelo:** no extrapolar desde una sola pregunta.

## 7. Incidencias y trabajo pendiente

1. Inspeccionar en el código Strata la parada por turn-token (ID predeterminado observado: 248045) y el tratamiento de `<|im_end|>` (ID 248046) / `<|endoftext|>`; verificar si el runner sigue generando después del fin lógico de turno.
2. Investigar por qué speculative decoding no acepta borradores con `--spec 2`; medir baseline sin especulación antes de atribuir coste/beneficio.
3. Analizar el coste de lectura de expertos y la estrategia de page cache/pinned cache; no cambiar varios knobs simultáneamente.
4. Ejecutar varias repeticiones controladas si se pretende publicar una cifra de benchmark estable. Las velocidades de este informe son observaciones de ejecuciones individuales.
5. No declarar que los logs crudos están archivados en Git: el registro actual se basa en salidas de terminal aportadas durante la sesión. Los logs completos permanecen en MSI bajo `~/logs/strata-qwen4-chat/` y el modelo/pack en las rutas indicadas. La subida de un paquete reproducible con logs y manifiesto SHA-256 queda pendiente de una transferencia explícita desde MSI.

## 8. Archivos locales de evidencia

- `~/logs/strata-qwen4-chat/infer.log`, `infer.exit`, `infer.state`: smoke de 8 tokens inicial (IDs no decodificados en ese primer smoke).
- `~/logs/strata-qwen4-chat/infer.log`: primera prueba conversacional corta de 96 tokens según el registro posterior de campaña.
- `~/logs/strata-qwen4-chat/long.log`, `long.exit`, `long.state`, `long-decoded.txt`: ejecución 192 tokens.
- `~/logs/strata-qwen4-chat/complete.log`, `complete.exit`, `complete.state`, `complete-decoded.txt`: ejecución 320 tokens.
- `~/logs/strata-qwen4-chat/prompt.tokens`: prompt tokenizado de 49 tokens.
- Descargas y preparación: `~/logs/strata-qwen4-gguf/`, `~/logs/strata-qwen4-split/`, `~/logs/strata-qwen4-pack/`, `~/logs/strata-qwen4-ple/`.

**Nota de integridad documental:** los valores y estados se transcriben de la evidencia de terminal compartida en esta sesión. El informe no afirma haber inspeccionado directamente los ficheros locales ni incluye los logs binarios originales.

## 9. Reproducción

La invocación validada (adaptar rutas si el checkout difiere) fue:

```bash
nice -n 10 ionice -c2 -n7 taskset -c 4-7 \
  ~/Strata/build-msi-sm86/strata \
  --pack ~/packs/qwen4-gsq-iq3xxs \
  --native ~/qwen4-gsq/Qwen4-35B-A3B-GSQ-RCO-IQ3_XXS-trunk40.gguf \
  --ple-gguf ~/qwen4-gsq/ngram/Qwen4-35B-A3B-ngram-IQ4_NL.gguf \
  --expert-profile ~/qwen4-gsq/expert-profile-40x256.bin \
  --pool-workers 4 --prefill 128 --spec 2 \
  --max-context 512 --max-new 320 \
  --tokens-file ~/logs/strata-qwen4-chat/prompt.tokens
```

Tokenizer de salida: `PYTHONPATH=~/Strata/terminal/tools`, `from strata_tokenizer import Tokenizer`, `Tokenizer.from_gguf(<trunk40>).decode(<output_ids>)`.

---

**Conclusión:** Strata ejecutó físicamente Qwen4-35B-A3B GSQ-RCO IQ3_XXS en la RTX 3050 Laptop del MSI, con 15,47 tok/s prefill y 6,34 tok/s decode en la ejecución de 320 tokens. La respuesta principal fue semánticamente correcta. La parada limpia del turno y la utilidad de speculative decoding quedan abiertas; las cifras son observaciones de una ejecución, no una mediana de benchmark.
