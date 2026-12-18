# Samsung Galaxy S6 Edge+ — campaña Android, Linux y LLM

**Fecha de apertura:** 2026-12-16  
**Dispositivo:** Samsung Galaxy S6 Edge+ `SM-G928F` (`zenlte`, identidad de codename pendiente de lectura local).  
**Plataforma esperada:** Exynos 7420 · 4× Cortex-A57 + 4× Cortex-A53 · Mali-T760 MP8 · 4 GB RAM · ARM64.  
**Estado:** G0 de inventario y toolchain ARM64 completado; pruebas de inferencia LLM pendientes.  
**Perfil:** [hardware/SAMSUNG-GALAXY-S6-EDGE-PLUS.md](../../../../hardware/SAMSUNG-GALAXY-S6-EDGE-PLUS.md).  
**Subproyecto:** [Mobile-LLMs-ARM](../README.md) · [roadmap](../ROADMAP.md).

## 1. Objetivo

Determinar qué puede ejecutar realmente el SM-G928F en materia de LLMs locales y Linux ARM64, separando las rutas Android userspace, aplicación nativa, Linux nativo y delegación a servidor. La campaña debe producir evidencia reproducible sin poner en riesgo el dispositivo.

## 2. Estado inicial y confianza

| Afirmación | Estado | Nota |
|---|---|---|
| El teléfono es SM-G928F / `zenlte` | `DISCOVERED` | Leído por ADB/Termux; identificadores únicos excluidos |
| El dispositivo funciona correctamente | `DECLARED` | No equivale a inventario técnico |
| Android actual | `DISCOVERED` | LineageOS 21 / Android 14, build `lineage-21.0-20261124-UNOFFICIAL-zenlte` |
| Exynos 7420 / Cortex-A57+A53 | `SOURCE_VERIFIED` | Especificación de la variante |
| Mali-T760 MP8 / 4 GB RAM | `SOURCE_VERIFIED` | Especificación de la variante |
| ABI / CPU | `DISCOVERED` | `arm64-v8a`; 8 cores online; NEON/ASIMD y extensiones ARM visibles |
| Termux / SSH | `REPRODUCED` | Termux 0.118.3 y SSH operativo; toolchain C++/OpenBLAS, Rust y Go probada |
| llama.cpp funcional | `NOT_TESTED` | No hay ejecución en este teléfono |
| GPU compute | `NOT_TESTED` | No inferir OpenCL/Vulkan compute de Mali-T760 |
| Debian/Linux arrancable en SM-G928F | `NOT_PROVEN` | El port localizado es SM-G9280, no SM-G928F |
| Rendimiento / tokens por segundo | `NOT_MEASURED` | Sin benchmarks físicos |

## 3. Rutas de investigación

### A. Android sin root — primera ruta

Objetivo: probar inferencia CPU desde un entorno de usuario sin modificar el sistema.

1. Identificar Android/API, ABI, kernel, RAM disponible y almacenamiento.
2. Comprobar si existe una versión de Termux mantenida compatible con la versión Android instalada.
3. Si Termux es viable, compilar o instalar un build reproducible de `llama.cpp` para ARM64.
4. Comenzar con un modelo pequeño (p. ej. SmolLM2-360M o Qwen3-0.6B) en cuantización Q4, solo después de comprobar espacio y memoria.
5. Limitar inicialmente contexto a 512–1024 tokens y concurrencia a una sesión.
6. Registrar carga, prompt, decode, RAM, duración, temperatura y cierres OOM.

La documentación oficial de llama.cpp describe expresamente la compilación/ejecución mediante Termux sin root y la ruta Android NDK: https://github.com/ggml-org/llama.cpp/blob/master/docs/android.md. Esa documentación genérica no demuestra compatibilidad de la versión Android desconocida de este teléfono.

### B. APK nativa — segunda ruta

Si la ruta Termux no es apropiada o se necesita una interfaz persistente:

- estudiar Android NDK y ABI `arm64-v8a`;
- integrar llama.cpp mediante JNI/C API;
- fijar versión y commit del runtime;
- usar almacenamiento privado de la aplicación para los modelos;
- medir límites de memoria del proceso Android;
- mantener un backend CPU portable; no habilitar aceleración GPU no verificada.

No construir la APK antes de conocer Android/API/NDK mínimo soportable.

### C. Linux ARM64 / Debian — investigación separada

Objetivo: evaluar viabilidad técnica, no instalar todavía.

Evidencia localizada:
- https://github.com/xtb123456789/zenlte-linux6 — port comunitario Linux 6.6 + Ubuntu 24.04 ARM64 para **SM-G9280**, con cambios de dispositivo en pantalla/IOMMU/touch y Panfrost/Mali-T760.
- https://github.com/samsungexynos7420 — organización comunitaria de Android/LineageOS para dispositivos Exynos 7420, incluido S6 Edge+.
- https://github.com/samsungexynos7420/android_device_samsung_zenlte — device tree Android para SM-G928F/I/C.

Interpretación: hay actividad comunitaria de Linux en la familia Exynos 7420, pero el port Linux 6.6 localizado se declara para SM-G9280. No asumir que sus imágenes, kernel, device tree o procedimiento de flasheo sirven para SM-G928F. Debian ARM64 requeriría resolver cadena de arranque, DT, panel, táctil, almacenamiento, Wi-Fi/BT, audio, energía, thermal y GPU. La documentación de exynos-linux/postmarketOS describe un ecosistema de ports por dispositivo, no un soporte genérico automático: https://exynos-linux.github.io/.

**No ejecutar flasheos ni desbloqueos en esta campaña documental.** Primero se necesita una matriz de compatibilidad específica SM-G928F y un procedimiento de recuperación comprobado.

### D. Nodo móvil conectado — ruta de bajo riesgo

El teléfono puede actuar como cliente Android/web/SSH hacia un servidor LEONES, evitando que el Exynos ejecute los pesos. Esta ruta es útil para probar interfaz, API local/remota, observabilidad y participación futura en REDIL, sin presentarla como inferencia on-device.

## 4. Modelos candidatos

Candidatos para evaluación, no compatibilidades declaradas:

| Modelo | Tamaño nominal | Prioridad | Gate |
|---|---:|---:|---|
| SmolLM2-360M | 360M | Alta | Verificar formato/runtime, memoria y calidad |
| Qwen3-0.6B | 0.6B | Alta | Verificar tokenizer, template, memoria y rendimiento |
| Qwen2.5-0.5B | 0.5B | Media | Alternativa compacta |
| Llama 3.2-1B | 1B | Baja/experimental | Solo si los modelos menores dejan margen |
| Modelos 1.5B+ | 1.5B+ | No priorizar | Riesgo elevado de memoria y throttling |

El tamaño del archivo no es el coste total: runtime, tokenizer, buffers, KV cache, contexto y Android compiten por RAM. No seleccionar un modelo solo por el número de parámetros. Empezar por modelos pequeños y medir memoria real.

## 5. Protocolo de benchmark NEPENTHES móvil

Cuando la inferencia sea funcional, registrar como mínimo:

- identificación no sensible del dispositivo y build Android;
- runtime, commit, flags de compilación y backend;
- modelo, cuantización, hash SHA-256, tokenizer y plantilla;
- contexto, prompt, batch, hilos y afinidad si procede;
- tiempo de carga y TTFT;
- prefill tokens/s y decode tokens/s;
- RAM antes/durante/después, picos y OOM;
- temperatura y estado térmico antes/durante/después;
- duración y repetición (mínimo tres ejecuciones para una primera serie);
- logs íntegros, comandos, CSV/JSON y hashes.

Separar resultado exploratorio de benchmark sostenido. No comparar cifras de este dispositivo con Xiaomi Mi 9T Pro o MSI si modelo, runtime, protocolo y contexto no son equivalentes.

## 6. Gates y criterios de aceptación

### G0 — Inventario físico (completado)

- [x] Leer modelo, codename, build fingerprint y Android release/API.
- [ ] Leer ABI, kernel y características CPU.
- [x] Leer RAM disponible y almacenamiento libre.
- [x] Identificar estado de batería y temperatura sin someterla a carga.
- [x] Confirmar entorno Termux operativo y toolchain ARM64; compatibilidad funcional de llama.cpp aún no probada.
- [x] No recopilar IMEI, serial, MAC ni cuentas.

**Aceptación G0:** ficha actualizada con salidas de solo lectura redactadas y procedencia clara.

### G1 — Runtime Android CPU

- [ ] Confirmar compilador/NDK disponible y toolchain compatible.
- [ ] Fijar commit de llama.cpp y configuración de build.
- [ ] Construir un binario portable ARM64 o una APK de prueba.
- [ ] Cargar un modelo compacto y generar una respuesta reproducible.
- [ ] Guardar logs y hash del modelo/binario.

**Aceptación G1:** inferencia repetida en el SM-G928F identificado; no basta con compilar.

### G2 — Rendimiento y estabilidad

- [ ] Ejecutar protocolo NEPENTHES.
- [ ] Medir TTFT, prefill, decode, RAM y térmica.
- [ ] Repetir pruebas y documentar variación.
- [ ] Comprobar throttling y recuperación térmica.

**Aceptación G2:** resultados reproducibles con artefactos; declarar límites y no-resultados.

### G3 — Linux/Debian

- [ ] Comparar el hardware SM-G928F con el port Linux SM-G9280.
- [ ] Auditar kernel, DT, boot chain, drivers y diferencias de variante.
- [ ] Establecer qué cambios serían necesarios para un port específico.
- [ ] Diseñar recuperación y pruebas no destructivas antes de cualquier intervención.

**Aceptación G3:** informe de viabilidad específico y revisado. No implica autorización para flashear.

## 7. Seguridad, invariantes y condición de parada

- Mantener Android y el estado actual del dispositivo intactos.
- No root, desbloqueo, recovery, flasheo, particionado ni cambio de firmware.
- No usar artefactos SM-G9280 como si fueran SM-G928F.
- No ejecutar benchmarks prolongados antes de verificar batería y temperatura.
- Detenerse ante reinicios, calentamiento anómalo, batería hinchada, OOM repetidos o riesgo de pérdida de datos.
- Cualquier cambio irreversible requiere autorización humana específica, procedimiento de recuperación y gate nueva.

## 8. Fuentes primarias y referencias

1. Samsung Exynos 7420 device tree, especificaciones SM-G928F/I/C: https://github.com/samsungexynos7420/android_device_samsung_zenlte
2. Samsung Exynos 7420 community organization y soporte Android: https://github.com/samsungexynos7420
3. Linux 6.6 para SM-G9280 (no asumir equivalencia con G928F): https://github.com/xtb123456789/zenlte-linux6
4. llama.cpp Android/Termux/NDK: https://github.com/ggml-org/llama.cpp/blob/master/docs/android.md
5. Exynos Linux / ports postmarketOS por dispositivo: https://exynos-linux.github.io/
6. Especificaciones Samsung Galaxy S6 Edge+ (documentación de operador Samsung): https://s7d2.scene7.com/is/content/SamsungUS/pim/migration/doc/sm-g928tzdetmb_HHP-CARRIERAGNOSTIC-GALS6EDGE-BRO-NOV15I_1.pdf

## 9. Checkpoint

**Último estado:** G0 completado el 2026-12-17; Termux/SSH y toolchain ARM64 operativos. LLM inference y benchmark siguen sin ejecutar.  
**Branch:** `research/samsung-galaxy-s6-edge-plus-llm-20261216`.  
**Commit inicial del perfil:** `bd17de9b10b537a622aa70fbe0c4e78c55ad0de6`.  
**Siguiente gate:** G1, runtime Android CPU e inferencia compacta, solo cuando se reanude expresamente esa campaña.  
**Condición de parada:** tras G0; no instalar ni modificar el dispositivo sin revisar evidencia y acordar la gate siguiente.
