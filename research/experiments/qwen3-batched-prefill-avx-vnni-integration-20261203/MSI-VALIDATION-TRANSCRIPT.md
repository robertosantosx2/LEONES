# Transcript consolidado — validación MSI Qwen3 batched-prefill + AVX-VNNI

**Run:** `msi-avx-vnni-integration-20261203T211440Z`  
**OUT real:** `/home/ssantos/llm-asm-integration-20261203/artifacts/msi-avx-vnni-integration-20261203T211442Z`  
**Commit:** `46228fcf8f64b2086ac08c90ff467e8ea2b49fcd`

## Extracto de cierre del runner

```text
=== RESULT ===
PASS: AVX2/VNNI kernel differential matrix and six end-to-end runs completed.
PASS: all six normalized generation outputs are identical.
Logs and hashes: /home/ssantos/llm-asm-integration-20261203/artifacts/msi-avx-vnni-integration-20261203T211442Z
```

## Mediciones end-to-end comunicadas por el runner

```text
pair1 avx2: prefill 572 tok / 39550.92 ms / 14.46 tok/s
            decode 64 tok / 16133.79 ms / 3.90 tok/s
pair1 vnni: prefill 572 tok / 30445.50 ms / 18.79 tok/s
            decode 64 tok / 12436.75 ms / 5.07 tok/s
pair2 vnni: prefill 572 tok / 30155.54 ms / 18.97 tok/s
            decode 64 tok / 13132.25 ms / 4.80 tok/s
pair2 avx2: prefill 572 tok / 33506.46 ms / 17.07 tok/s
            decode 64 tok / 11847.80 ms / 5.32 tok/s
pair3 avx2: prefill 572 tok / 35355.92 ms / 16.18 tok/s
            decode 64 tok / 11828.53 ms / 5.33 tok/s
pair3 vnni: prefill 572 tok / 32890.01 ms / 17.39 tok/s
            decode 64 tok / 11684.91 ms / 5.39 tok/s
```

## Builds y hashes

```text
4dbb183383f9699d12a335342d6b9ad4a433492c5a42fcf48500f563297b41fc  build-msi-avx2/asm-llm
dab6c3df2d8841ea94b69e3491347d73acb96cb9ea6fea4aa88e0cc46f76c178  build-msi-vnni/asm-llm
```

Modelo SHA-256:
`7ec60f1784797259fad13e13339f342a9fb84881cc9dd6ac4513b7777d0a5c5f`.

## Procedencia y límites del transcript

Este documento es una consolidación fiel de los fragmentos de salida de terminal compartidos durante la sesión. **No es una copia byte-a-byte del stdout/stderr original**. Los logs completos, ficheros `.normalized` y `validation.log` permanecen en el directorio local OUT indicado arriba. Los binarios y el modelo no se incluyen en GitHub. No se atribuyen aquí métricas que no aparezcan en las salidas conservadas.
