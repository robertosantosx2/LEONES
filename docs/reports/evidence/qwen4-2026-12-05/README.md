# Qwen4-35B-A3B — evidencias MSI (2026-12-05)

Paquetes originales de validación en MSI con RTX 3050 Laptop.

| Paquete | Contenido |
|---|---|
| pithos/pithos-evidence.tar.gz | Pithos 0.9.2, Vulkan, benchmark y telemetría |
| llama-cpp-cuda/llama-cpp-cuda-evidence.tar.gz | llama.cpp v1.1.1, CUDA, cinco muestras y compilación |
| comparison/comparison-evidence.tar.gz | Resultados CSV, resumen y manifiestos |

Los archivos no incluyen modelos GGUF ni ejecutables.

La ejecución exploratoria con reasoning activado se conserva en el paquete
llama.cpp, pero no forma parte de las cinco muestras comparables.

`process.csv` de la telemetría Pithos se conserva como NO VALIDADO y no se
utiliza para extraer métricas.

La comparación es entre motores y backends diferentes; no demuestra por sí
sola una ventaja causal de CUDA frente a Vulkan.

Los manifiestos SHA-256 permiten verificar los archivos incluidos.
