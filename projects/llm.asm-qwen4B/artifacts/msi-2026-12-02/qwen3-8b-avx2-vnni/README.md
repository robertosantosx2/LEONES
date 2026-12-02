# Qwen3-8B Q8_0 — campaña A/B AVX2 vs AVX-VNNI (MSI, 2026-12-02)

**Estado de ejecución:** PASS · exit code 0  
**Estado de archivo en Git:** expediente descriptivo creado; incorporación de los ficheros binarios/textuales originales del MSI pendiente.  
**Tipo:** benchmark CPU-only, A/B emparejado, 10 pares medidos.  
**Equipo:** MSI Thin 15 B12UC.

> Este expediente distingue los datos agregados confirmados en `summary.txt` de los ficheros brutos que todavía residen en el MSI. No se reconstruyen ni se inventan logs, filas TSV o capturas de sistema que no hayan sido transferidos.

## 1. Identidad de la campaña

| Campo | Valor |
|---|---|
| JOB | `$HOME/.local/state/qwen3-8b-avx2-vnni-10x512-ctx2048-20261202-073534` |
| Inicio / fin | 2026-12-02; fin UTC `2026-12-02T08:21:03Z` |
| Resultado final | `STATUS=PASS`, `EXIT_CODE=0` |
| PID comunicado al lanzamiento | `10654` |
| Runner local | `$HOME/run_qwen3_8b_validated.sh` |
| SHA-256 del runner | `93adc51a648ff8fff55adcebecc830c96f6ceba7c24545b4706ec49c25051f84` |
| Runner fuente | [run_qwen3_8b_avx2_vnni_ab_10x512_msi.sh](https://github.com/robertosantosx2/LEONES/blob/research/llm-asm-qwen8b-2026-11-30/projects/llm.asm-qwen4B/tools/run_qwen3_8b_avx2_vnni_ab_10x512_msi.sh) |
| LEONES commit de runner/fixes | [`c5cff715971b713114de1f5e7b4b7448a3f786f8`](https://github.com/robertosantosx2/LEONES/commit/c5cff715971b713114de1f5e7b4b7448a3f786f8) |
| Upstream llm.asm | [`48feccbfd57cb669440f31ff64958d95bb8b848e`](https://github.com/alesha-pro/llm.asm/commit/48feccbfd57cb669440f31ff64958d95bb8b848e) |
| Modelo | Qwen3-8B Q8_0 |
| Tamaño del modelo | 8,713,535,680 bytes |
| SHA-256 del modelo | `7ec60f1784797259fad13e13339f342a9fb84881cc9dd6ac4513b7777d0a5c5f` |

La validación de preflight comunicada por el runner fue:

```text
ASMBIN v2 / tokenizer / independent LM-head manifest: PASS
```

## 2. Plataforma y condiciones

- Portátil MSI Thin 15 B12UC.
- CPU Intel Core i7-12650H (6 P-cores + 4 E-cores, 16 hilos lógicos).
- Memoria física: 16 GB.
- GPU NVIDIA RTX 3050 Laptop, 4 GiB; **no utilizada**.
- Sistema operativo: Ubuntu 26.04.1 LTS.
- Ejecución exclusivamente CPU.
- Afinidad: CPU 4–7.
- Hilos del motor: 4.
- Contexto: 2048 tokens.
- Generación: 512 tokens por turno, 2 turnos por ejecución.
- Dos prompts: 130 y 84 tokens, respectivamente.
- `FAST_Q8=1`.
- Dos warmups excluidos del conjunto medido.
- Diez pares A/B (20 ejecuciones medidas).
- Orden alternado por pares para reducir sesgo de orden: AVX2/VNNI o VNNI/AVX2.

Los resultados son específicos de este equipo, modelo, compilación, afinidad y condiciones de memoria. No deben extrapolarse a GPU ni a otros procesadores.

## 3. Resultado agregado

Valores agregados declarados por el `summary.txt` de la campaña. Se conservan como fuente primaria de throughput; no son la media aritmética simple de las velocidades redondeadas de cada turno.

| Métrica | AVX2 | AVX-VNNI | Diferencia descriptiva VNNI vs AVX2 |
|---|---:|---:|---:|
| Prefill agregado | 4.8779 tok/s | 4.8242 tok/s | -1.10% |
| Decode agregado | 4.3264 tok/s | 4.2730 tok/s | -1.23% |
| RSS máximo | 8,254,700 KB | 8,254,700 KB | Igual |
| Swap-in pages | 306,549 | 249,451 | VNNI: -18.6% |
| Swap-out pages | 563,156 | 99,532 | VNNI: -82.3% |

**Lectura:** AVX2 presenta una ventaja descriptiva pequeña en prefill y decode. La magnitud es reducida y no basta para declarar un ganador estadístico o una ventaja general de AVX2.

### 3.1 Análisis emparejado de duración

| Estadístico | Resultado |
|---|---:|
| Media de elapsed VNNI | 285.3480 s |
| Mediana de elapsed VNNI | 277.3350 s |
| Desviación estándar | 22.8228 s |
| Coeficiente de variación | 7.998% |
| Diferencia media emparejada VNNI − AVX2 | +3.3580 s |
| IC 95% de la diferencia | [-23.7525 s, +30.4685 s] |
| Pares que favorecen VNNI | 4 |
| Pares que favorecen AVX2 | 6 |
| P-value | NOT_COMPUTED |

El intervalo de confianza incluye cero. El runner no calculó p-value. Por tanto, no se afirma significación estadística ni se presenta una victoria concluyente de ninguna variante.

## 4. Presión de memoria y factores de confusión

La campaña registró actividad de paginación apreciable, que debe formar parte de la interpretación:

- AVX2: 306,549 páginas swap-in y 563,156 swap-out.
- VNNI: 249,451 páginas swap-in y 99,532 swap-out.
- RSS máximo reportado idéntico: 8,254,700 KB.
- ROUND-04 AVX2: 283 major faults, 127,879 páginas swap-in y 517,314 swap-out.
- ROUND-05 AVX2: 167 major faults.
- ROUND-09 VNNI: 326.77 s; decode del segundo turno 3.29 tok/s.
- ROUND-10 VNNI: 327.39 s; prefill 3.93/3.70 tok/s, decode 3.52/4.09 tok/s; 0 major faults y 48,957 páginas swap-out.

La paginación y la variabilidad entre rondas introducen ruido que impide atribuir causalmente las pequeñas diferencias de throughput a la instrucción AVX2 o AVX-VNNI. No se eliminan rondas lentas ni se aplican exclusiones post hoc.

## 5. Integridad y artefactos

### 5.1 Hashes comunicados por el MSI

| Artefacto | SHA-256 |
|---|---|
| `summary.txt` | `75b27adb1ffbecc601be2f913f5983c41d1b379f1059d38875194acfec43e0fd` |
| `results.tsv` | `964af441bc5b4ca722300d0b056ab4d0af60078dfadcc665b82ba07680b652c5` |
| `paired.tsv` | `76e0f3e844c5f69f2ab2eedd02874f88ffd73f4987c166b5a4a50ba05aa3e9b8` |
| `SHA256SUMS` | `a01a0306e7ea7287c3ffea86b29d0fd6eb40536f3efce1723a12381f5875db0a8` |
| Runner local validado | `93adc51a648ff8fff55adcebecc830c96f6ceba7c24545b4706ec49c25051f84` |
| Modelo Qwen3-8B Q8_0 | `7ec60f1784797259fad13e13339f342a9fb84881cc9dd6ac4513b7777d0a5c5f` |

Los hashes anteriores fueron comunicados en la salida de la campaña. Hasta incorporar los archivos originales, este repositorio no puede volver a calcularlos ni verificar sus bytes.

### 5.2 Inventario esperado del directorio de campaña

Ubicación original:

`$HOME/.local/state/qwen3-8b-avx2-vnni-10x512-ctx2048-20261202-073534/`

| Fichero | Función | Estado de archivo en este commit |
|---|---|---|
| `run.log` | Log completo de preflight, warmups, pares, métricas y finalización | Pendiente de copiar desde MSI |
| `run.state` | Estado y metadatos de ejecución; estado final PASS / exit 0 | Extracto final registrado arriba; fichero original pendiente |
| `results.tsv` | 20 ejecuciones medidas, una fila por run | Hash registrado; bytes pendientes |
| `paired.tsv` | Diferencias emparejadas y métricas por par | Hash registrado; bytes pendientes |
| `summary.txt` | Agregados y estadísticos resumidos | Valores y hash registrados; fichero original pendiente |
| `SHA256SUMS` | Manifiesto de integridad del directorio | Hash registrado; contenido original pendiente |
| Capturas de entorno | CPU, memoria, kernel, versión/binario y estado de swap, si las generó el runner | No acreditadas en el material transferido |

**No se ha afirmado que existan capturas de entorno adicionales**: se incorporarán solo si están presentes en el directorio real.

### 5.3 Transferencia pendiente

Para completar el archivo íntegro, copiar el directorio de campaña a:

`projects/llm.asm-qwen4B/artifacts/msi-2026-12-02/qwen3-8b-avx2-vnni/raw/`

Conservar nombres, bytes y timestamps originales cuando sea posible. No regenerar `results.tsv`, `paired.tsv` ni `run.log` a partir del resumen. Tras copiar:
1. ejecutar `sha256sum -c SHA256SUMS` dentro del directorio original;
2. verificar los cuatro hashes ya consignados;
3. registrar los hashes de todos los logs/capturas adicionales;
4. añadir los ficheros sin modificar los originales;
5. si el tamaño aconseja no versionar algún fichero, publicar un archivo comprimido verificable o un GitHub Release asset y enlazarlo desde aquí. No subir el modelo de 8.7 GB al repositorio.

## 6. Historial de correcciones del runner

La campaña anterior del 1 de diciembre no produjo un conjunto válido de medidas: el parser interpretaba incorrectamente los marcadores de tokens y el estado podía quedar en RUNNING tras finalizar el proceso. Sus warmups no se reutilizan como datos.

Las correcciones quedaron registradas en:
- [LEONES PR #303](https://github.com/robertosantosx2/LEONES/pull/303): parser inicial para marcadores `asm-llm>`, alcance del EXIT trap y fixture de regresión. Merge commit `39cc0ebbeeb9534c0d81e9c61a97c4164ae21a83`.
- [LEONES PR #304](https://github.com/robertosantosx2/LEONES/pull/304): soporte para listas de IDs en `PROMPT_TOKENS` / `GEN_TOKENS`, corrección de `WORKER_JOB` en EXIT trap, preservación del código de salida y regresiones. Merge commit `c5cff715971b713114de1f5e7b4b7448a3f786f8`.
- [CI de regresión del PR #304, run 46825594085](https://github.com/robertosantosx2/LEONES/actions/runs/46825594085): success.

La campaña del 2 de diciembre se lanzó con el runner actualizado, SHA-256 registrado en §1, y completó 2 warmups + 20 ejecuciones medidas con `STATUS=PASS` y `EXIT_CODE=0`.

## 7. Conclusión

1. La campaña completó el protocolo planificado: 10 pares, 20 runs medidos, dos warmups, CPU-only, cuatro hilos y afinidad fija.
2. El throughput agregado favorece descriptivamente AVX2 en aproximadamente 1.10% de prefill y 1.23% de decode.
3. La diferencia emparejada de elapsed (+3.358 s para VNNI) tiene un IC 95% que cruza cero; el p-value no fue calculado.
4. La paginación fue sustancial y desigual entre variantes. Es un factor de confusión relevante.
5. **No se demuestra que AVX-VNNI mejore el rendimiento end-to-end de Qwen3-8B en este MSI.** Tampoco se demuestra una superioridad estadística de AVX2.
6. Recomendación: conservar AVX2 como baseline de referencia para este equipo; no cambiar el camino predeterminado a VNNI basándose en esta campaña.
7. La conclusión es específica del Qwen3-8B Q8_0 y de estas condiciones. No invalida posibles beneficios de VNNI en otros modelos, tamaños de batch, kernels o CPUs.

## 8. Referencias y trazabilidad

- [Runner de campaña en LEONES](https://github.com/robertosantosx2/LEONES/blob/research/llm-asm-qwen8b-2026-11-30/projects/llm.asm-qwen4B/tools/run_qwen3_8b_avx2_vnni_ab_10x512_msi.sh)
- [PR #303 — primer arreglo del runner](https://github.com/robertosantosx2/LEONES/pull/303)
- [PR #304 — parser de listas y estado de fallo](https://github.com/robertosantosx2/LEONES/pull/304)
- [CI #13 / run 46825594085](https://github.com/robertosantosx2/LEONES/actions/runs/46825594085)
- [Upstream llm.asm, commit fijado](https://github.com/alesha-pro/llm.asm/commit/48feccbfd57cb669440f31ff64958d95bb8b848e)
- [Directorio de artefactos de esta campaña](./)

---

**Estado de cierre documental:** resultados agregados, condiciones, interpretación, hashes comunicados y trazabilidad del runner registrados. **Archivo de logs y datos brutos: incompleto hasta transferir los ficheros originales desde el MSI.**
