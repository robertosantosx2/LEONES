# Informe consolidado — llm.asm + Qwen3-4B en MSI

**Fecha de cierre de la evidencia:** 12 de diciembre de 2026  
**Repositorio de evidencia:** `robertosantosx2/LEONES`  
**PR de implementación relacionada:** [alesha-pro/llm.asm #181](https://github.com/alesha-pro/llm.asm/pull/181)

## 1. Resumen ejecutivo

Se ha validado la ruta UEFI → kernel bare-metal → carga del modelo → inferencia real de Qwen3-4B Q8_0 bajo QEMU/KVM en el MSI Thin 15 B12UC. La campaña confirma que el kernel puede cargar el fichero ASMBIN v2 completo de 4.28 GB, inicializar el heap y SMP, ejecutar prefill y decode, responder a una consulta en español y apagarse limpiamente.

Se realizaron dos comparativas de rendimiento, cada una con tres repeticiones por configuración (2, 4 y 8 vCPU invitadas):

- **Campaña corta:** prompt de 13 tokens; generación finalizada por EOS tras 13 tokens.
- **Campaña larga:** prompt de 181 tokens y generación greedy de 128 tokens en las nueve ejecuciones.

En la campaña larga, 4 vCPU dieron el mejor equilibrio medido: **21.50 tok/s de prefill y 9.58 tok/s de decode**. Ocho vCPU obtuvieron el prefill medio más alto (22.74 tok/s), pero un decode medio inferior (9.19 tok/s). La evidencia es preliminar: n=3, un único prompt, orden fijo de ejecución y temperaturas elevadas en algunos snapshots.

## 2. Plataforma y configuración

### Host

- MSI Thin 15 B12UC.
- Intel Core i7-12650H, 16 CPUs lógicas.
- 16 GB de RAM.
- CPU con AVX2 y FMA; sin AVX-512.
- GPU RTX 3050 Laptop 4 GB presente, pero **no utilizada** en estas pruebas.
- Linux host Ubuntu 26.04.1 LTS.
- KVM accesible; QEMU con aceleración KVM.

### Modelo

- Qwen3-4B Q8_0, formato ASMBIN v2.
- Tamaño: 4,284,422,336 bytes.
- SHA-256: `8d93d50192f834d592b3ac97ad333472d054b38aee9d609356eb57dd050bf7bc`.
- Cabecera: dim=2560, hidden_dim=9728, n_layers=36, n_heads=32, n_kv_heads=8, head_dim=128, vocab=151936, max_seq=4096.
- Contexto configurado en las pruebas: 1024.

### Máquina virtual

- OVMF + QEMU/KVM.
- `-accel kvm -cpu host -m 8G`.
- SMP invitado de 2, 4 u 8 vCPU.
- Modelo almacenado en ESP FAT32; integridad del fichero comprobada frente al original.
- Kernel bare-metal del proyecto; no es inferencia ejecutada dentro del Linux host.

## 3. Validación funcional anterior a los benchmarks

### 3.1 Loader UEFI y preflight

En el commit de PR #181 `fbeec17f3ef8143b1400f96bb3fd57d362b95b8e`:

- La compilación NASM produjo un ejecutable EFI PE32+.
- La limpieza/reintento del loader OVMF se comprobó: tras el error de modelo ausente, el segundo intento no repitió el error de rango físico de kernel ocupado.
- El preflight de memoria validó cabecera y necesidades antes de asignar memoria.
- La ruta de transferencia mediante `ExitBootServices` llegó a la entrada del kernel.
- Un fixture ASMBIN v2 sintético válido completó carga, inicialización, SMP 2/2, prompt interactivo, prefill/decode, `/status` ready y `/halt` con salida limpia.

El fixture sintético valida el flujo de ejecución, pero no sustituye la validación con el modelo real.

### 3.2 Carga del Qwen3-4B real

El fichero completo se cargó satisfactoriamente bajo KVM. La pantalla de arranque identificó Qwen3-4B Q8_0, 4086 MiB, 36 capas y contexto 1024. Se inicializaron los núcleos configurados y el kernel alcanzó el prompt interactivo.

En TCG la carga fue muy lenta y la inferencia no terminó en el presupuesto de tiempo empleado; esos resultados no se utilizan para comparar rendimiento. Las mediciones de rendimiento de este informe proceden de KVM.

### 3.3 Inferencia funcional

Una consulta `Hola` produjo una respuesta coherente en español. Se verificaron prefill, decode, `LLM_STATUS ready=true`, contexto esperado y apagado `/halt`. En las campañas posteriores las nueve ejecuciones de cada campaña terminaron con QEMU exit 0.

## 4. Campaña 1 — prompt corto

Protocolo: tres rondas intercaladas, 2 → 4 → 8 vCPU. Prompt de 13 tokens (`Hola`); el modelo terminó tras 13 tokens generados por EOS. Los valores son medias aritméticas de tres ejecuciones.

| vCPU invitadas | Prefill medio (tok/s) | Decode medio (tok/s) |
|---:|---:|---:|
| 2 | 17.843 | 7.803 |
| 4 | 24.663 | 9.017 |
| 8 | 23.227 | 8.907 |

En esta carga muy corta, 4 vCPU superaron a 2 vCPU en +38.2% de prefill y +15.5% de decode. Ocho vCPU quedaron ligeramente por debajo de cuatro en ambas medias. Por el reducido número de tokens, esta campaña se considera smoke benchmark y no referencia definitiva.

## 5. Campaña 2 — prompt largo y generación de 128 tokens

### 5.1 Protocolo

- Ejecución: 12-12-2026 15:50:35 a 16:51:37 (UTC+01:00).
- Tres rondas en orden 2 → 4 → 8 vCPU.
- Prompt idéntico: 729 bytes, 181 tokens.
- SHA-256 del prompt: `7dfe8b334270df3ae7fa8d05676658ed028144c2adb2af9660669d06d34a7e7f`.
- Muestreo greedy, límite de 128 tokens; las nueve ejecuciones generaron 128 tokens.
- En todas: SMP esperado, `LLM_STATUS ready=true`, contexto 309/1024 y QEMU exit 0 tras `/halt`.

### 5.2 Resultados por ejecución

| Ronda | vCPU | Prefill ms | Prefill tok/s | Generados | Decode ms | Decode tok/s |
|---:|---:|---:|---:|---:|---:|---:|
| 1 | 2 | 10561.37 | 17.14 | 128 | 17155.57 | 7.40 |
| 1 | 4 | 9302.20 | 19.46 | 128 | 13478.14 | 9.42 |
| 1 | 8 | 7719.09 | 23.45 | 128 | 13696.13 | 9.27 |
| 2 | 2 | 11597.64 | 15.61 | 128 | 17226.70 | 7.37 |
| 2 | 4 | 7940.12 | 22.80 | 128 | 13111.65 | 9.69 |
| 2 | 8 | 7710.50 | 23.47 | 128 | 13194.43 | 9.63 |
| 3 | 2 | 11662.35 | 15.52 | 128 | 17320.11 | 7.33 |
| 3 | 4 | 8134.06 | 22.25 | 128 | 13169.72 | 9.64 |
| 3 | 8 | 8497.16 | 21.30 | 128 | 14643.27 | 8.67 |

### 5.3 Estadística

Media ± desviación estándar muestral (n=3):

| vCPU | Prefill tok/s | Decode tok/s | CV prefill | CV decode |
|---:|---:|---:|---:|---:|
| 2 | 16.09 ± 0.91 | 7.37 ± 0.04 | 5.66% | 0.48% |
| 4 | 21.50 ± 1.79 | **9.58 ± 0.14** | 8.33% | 1.50% |
| 8 | **22.74 ± 1.25** | 9.19 ± 0.48 | 5.48% | 5.28% |

Escalado relativo:

- 4 frente a 2 vCPU: +33.6% prefill y +30.1% decode.
- 8 frente a 2 vCPU: +41.3% prefill y +24.8% decode.
- 8 frente a 4 vCPU: +5.8% prefill y -4.1% decode.

### 5.4 Lectura

Cuatro vCPU ofrecen el mejor equilibrio observado para este workload: decode medio más alto y una mejora sustancial en prefill respecto a dos vCPU. Ocho vCPU maximizan el prefill medio, pero la ganancia sobre cuatro es reducida y el decode medio cae. La variabilidad del decode a ocho vCPU también es mayor.

No debe interpretarse como una regla universal: el resultado corresponde a este prompt, esta longitud de generación, este contexto y esta configuración virtualizada.

## 6. Temperatura, frecuencia y posibles factores de confusión

Los snapshots facilitados registraron:

- Coretemp Package y Core 8: máximo observado de 95 °C.
- Sensor ACPI `acpitz`: hasta 97 °C; es una lectura distinta y no debe equipararse directamente con el paquete de CPU.
- Ventilador 1: aproximadamente 3555–3609 RPM.
- NVMe: aproximadamente 32.9–38.9 °C.
- Frecuencias `scaling_cur_freq` instantáneas variables; en algunas muestras los CPUs activos aparecieron aproximadamente entre 2.7 y 4.35 GHz.

Limitaciones térmicas:

1. Las temperaturas son muestras puntuales antes/después de las ejecuciones, no trazas continuas.
2. El orden fue fijo (2 → 4 → 8) y no hubo periodo de enfriamiento controlado entre todas las pruebas.
3. No se recogieron contadores de thermal throttling, package power limit ni frecuencias medias por ejecución.
4. Por tanto, **no se puede confirmar ni descartar throttling** ni atribuir causalmente a temperatura las diferencias de rendimiento.
5. Los cambios bruscos del sensor ACPI respecto a coretemp aconsejan tratar ambos canales por separado.

No se cambiaron BIOS, drivers ni perfiles de energía para esta campaña.

## 7. Conclusiones

1. La ruta UEFI/loader/kernel del proyecto ha superado validaciones de flujo con fixture sintético y carga completa del Qwen3-4B real bajo KVM.
2. Se ha demostrado inferencia funcional end-to-end con el modelo real, no solo lectura de cabecera o carga de pesos.
3. En el benchmark largo, 4 vCPU son la referencia equilibrada provisional: 21.50 tok/s prefill y 9.58 tok/s decode.
4. 8 vCPU son interesantes cuando prima el prefill (22.74 tok/s), pero no mejoran el decode frente a 4 vCPU.
5. La temperatura alcanzada y la ausencia de telemetría continua limitan la fuerza de las conclusiones de escalado.
6. No se ha demostrado inferencia GPU/CUDA, arranque UEFI nativo en el MSI, inferencia desde Linux host ni paridad numérica con Hugging Face.

## 8. Próxima validación recomendada

Antes de afirmar un óptimo de hilos, ejecutar una campaña controlada centrada en 4 vs 8 vCPU:

- enfriamiento inicial hasta una temperatura objetivo estable;
- orden aleatorizado o alternado entre configuraciones;
- mismo prompt y generación, con varias rondas;
- captura continua de temperatura y frecuencia;
- lectura de contadores de throttling y límites de potencia antes/después;
- conservar prefill y decode como métricas separadas.

No se recomienda una nueva carga sostenida inmediata sin dejar enfriar el equipo y preparar la telemetría necesaria.

## 9. Expediente reproducible

Los datos brutos y auxiliares se mantienen en:

[`projects/llm.asm-qwen4B/artifacts/msi-2026-12-12-kvm-qwen3-4b/`](https://github.com/robertosantosx2/LEONES/tree/research/llm-asm-qwen4b-2026-11-26/projects/llm.asm-qwen4B/artifacts/msi-2026-12-12-kvm-qwen3-4b)

- `benchmark-9.tsv` y `benchmark-9.state`: campaña corta.
- `benchmark-long-9.tsv`: nueve mediciones de la campaña larga.
- `prompt.txt` y `prompt.sha256`: carga exacta de la campaña larga.
- `thermal-summary.md`: observaciones térmicas y límites de interpretación.
- `README.md`: índice y resumen del expediente.

El modelo de 4.28 GB y las imágenes de disco no se incluyen en Git; se conservan sus hashes e identidades.

---
**Estado:** investigación documentada; PR #181 permanece sin fusionar.  
