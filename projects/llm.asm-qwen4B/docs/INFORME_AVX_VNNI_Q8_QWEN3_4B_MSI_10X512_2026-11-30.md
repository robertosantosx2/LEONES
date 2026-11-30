# Qwen3-4B Q8_0 — AVX2 vs AVX-VNNI, campaña MSI 10×512

**Fecha:** 2026-11-30  
**Estado:** campaña completada, `STATUS=PASS`  
**Runner:** [qwen3-4b-vnni-ab-10x512-r2.sh](../benchmarks/qwen3-4b-vnni-ab-10x512-r2.sh)  
**Commit del runner:** `33adbb4036730f5e47feb7d73a20b937ebba83f1`

## Objetivo y configuración

Validar en inferencia real la señal preliminar del kernel AVX-VNNI frente a AVX2 en Qwen3-4B Q8_0.

- 10 pares A/B (20 ejecuciones medidas).
- 2 turnos por ejecución; 512 tokens generados por turno.
- Contexto 2048; 4 hilos fijados a CPU 4–7.
- CPU-only.
- Warmups excluidos del análisis.
- Orden alternado entre AVX2 y VNNI.
- Modelo SHA-256: `8d93d50192f834d592b3ac97ad333472d054b38aee9d609356eb57dd050bf7bc`.
- AVX2 SHA-256: `c344d83f526849f4fee5cc399449ce381c554f2e707d2bd1780d6bfc4bff8398`.
- AVX-VNNI SHA-256: `bc271f3a79331009242c7e68b84a0b75b8182a3378da9f82cd5fc14f419f3ab1`.
- Input SHA-256: `fd2aa0495698b73432f7c3c66cf5140e63151be3149ae402effe8c24a577eee7`.

## Resultado agregado

| Métrica | AVX2 | AVX-VNNI |
|---|---:|---:|
| Decode agregado | 8.4680 tok/s | 8.5395 tok/s |
| Prefill agregado | 9.8623 tok/s | 9.9638 tok/s |

La diferencia pareada comunicada por el runner (VNNI − AVX2) fue:

| Métrica | Diferencia media | IC pareado 95 % |
|---|---:|---:|
| Decode | −1012.4740 ms | [−2035.9473, +10.9993] ms |
| Prefill | −220.8400 ms | [−478.9583, +37.2783] ms |
| Tiempo total | −1.2390 s | [−2.5167, +0.0387] s |

- Pares que favorecen VNNI: 9/10 en decode, 9/10 en prefill y 9/10 en tiempo total.
- Variabilidad del tiempo total: CV AVX2 1.344 %; CV VNNI 0.306 %.
- El valor p no se calculó (`P_VALUE=NOT_COMPUTED`).

## Integridad y recursos

El runner registró `PREFLIGHT=PASS`, hashes coincidentes, 20 ejecuciones y `CAMPAIGN_PASS`. La campaña comenzó a las 07:14:41 UTC y terminó a las 08:08:25 UTC del 2026-11-30.

En las filas medidas compartidas, RSS se mantuvo alrededor de 4.54 GiB; major page faults y deltas globales de swap registrados fueron cero. Estos contadores no deben interpretarse como métricas de swap por proceso.

## Interpretación

La tasa agregada de decode VNNI fue aproximadamente **0.84 % superior** a AVX2; el prefill fue aproximadamente **1.03 % superior**. Nueve de diez pares favorecieron VNNI en ambas fases y en tiempo total, y la dispersión de tiempo total fue menor con VNNI.

Sin embargo, los tres intervalos de confianza pareados del 95 % incluyen cero. Por tanto, esta campaña **no demuestra una mejora estadísticamente concluyente** y no se declara un ganador. El resultado es una señal pequeña y consistente que merece conservarse como evidencia, no una prueba definitiva de aceleración de extremo a extremo. `P_VALUE=NOT_COMPUTED` se mantiene explícito.

## Artefactos primarios

El paquete íntegro de evidencias ya está versionado en [`benchmarks/evidence/qwen3-4b-vnni-ab-10x512-r2/`](../benchmarks/evidence/qwen3-4b-vnni-ab-10x512-r2/). Incluye `results.tsv` (20 ejecuciones medidas), `paired.tsv`, `summary.txt`, `campaign.state`, `campaign.log`, `chat.input`, las salidas y tiempos individuales de las 20 ejecuciones, los dos warmups y el manifiesto `SHA256SUMS`.

**Integridad:** los 72 ficheros originales están cubiertos por el manifiesto SHA-256; la comprobación `sha256sum -c SHA256SUMS` pasó íntegramente antes de publicar. El paquete se incorporó a LEONES en el commit `fc765889ea4852ca7d9b9dc3fedb2f102c914785` (72 ficheros, 1.971 líneas añadidas). La rama remota se verificó contra el mismo SHA.
