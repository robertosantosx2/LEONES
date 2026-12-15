# Samsung Galaxy A30s — expediente de investigación móvil (2026-12-16)

**Proyecto padre:** [Mobile-LLMs-ARM](../README.md)  
**Estado:** investigación documental archivada; identificación física y validación pendientes.  
**Clasificación de evidencia:** `source_verified` para referencias documentales; dispositivo aún `pending_review`; ninguna ejecución LLM ni benchmark LEONES declarado.

## 1. Objetivo y alcance

Evaluar el Samsung Galaxy A30s como plataforma secundaria de experimentación para inferencia LLM compacta y Linux de usuario en ARM64. Las líneas cubiertas son:

- Android sin root: Termux, NDK/JNI y runtimes nativos.
- Debian ARM64 en espacio de usuario mediante PRoot, sin sustituir el kernel Android.
- Inferencia CPU con llama.cpp y modelos GGUF pequeños/cuanti­zados.
- Caracterización de memoria, almacenamiento, temperatura, consumo y throttling.
- Investigación posterior de GPU Mali/Vulkan y, separadamente, viabilidad de Linux nativo.
- Posible nodo edge de REDIL, únicamente si las pruebas de red, estabilidad y seguridad lo justifican.

El A30s se considera un candidato adicional; **no sustituye** al Xiaomi Mi 9T Pro, que sigue siendo la plataforma móvil de referencia de LEONES.

## 2. Identidad y hardware: ficha provisional

La familia Galaxy A30s se comercializó con SoC Samsung Exynos 7904 y configuraciones de memoria/almacenamiento dependientes del mercado. Las especificaciones publicadas habitualmente incluyen CPU ARM Cortex-A73/A53 y GPU Mali-G71 MP2. Estos datos son una referencia de modelo, no una identificación de la unidad física.

| Campo | Referencia de familia | Estado en la unidad LEONES |
|---|---|---|
| Modelo comercial | Samsung Galaxy A30s | Pendiente de ADB |
| Código de modelo | Familia SM-A307* | Desconocido |
| SoC | Exynos 7904 | Pendiente de confirmar |
| CPU | 2× Cortex-A73 + 6× Cortex-A53 | Referencia documental |
| GPU | Mali-G71 MP2 | Pendiente de confirmar controlador |
| RAM | Variantes comercializadas de 3/4 GB | Desconocida |
| Almacenamiento | Variantes de 32/64/128 GB según mercado | Desconocido |
| ABI | Se espera ARM64 en el sistema compatible | Pendiente de ADB |
| Android/API | No inferir por antigüedad del modelo | Desconocido |
| Kernel | Build exacto desconocido | Desconocido |
| Root/bootloader | No comprobado | No modificar |

### Estado de conexión e inventario

El MSI Ubuntu instaló correctamente el paquete `adb` de Ubuntu (`1:34.0.5-12build1`) y el daemon ADB arrancó en el puerto local 5037. En la primera consulta, ADB devolvió:

```text
adb: no devices/emulators found
```

Por tanto, **no se ha leído ninguna propiedad del teléfono**. No se conoce aún su código de modelo, RAM, Android, ABI, kernel ni GPU. La instalación de ADB en el MSI sí está confirmada; la conexión USB y la autorización RSA del teléfono siguen pendientes.

Comprobación inicial en el MSI (usuario normal):

```bash
adb version
lsusb | grep -iE 'samsung|04e8' || true
adb devices -l
```

Con el teléfono desbloqueado, cable USB de datos y Depuración USB autorizada, capturar:

```bash
OUT="$HOME/a30s-hardware-inventory.txt"
{
  adb shell getprop ro.product.model
  adb shell getprop ro.product.device
  adb shell getprop ro.product.vendor.device
  adb shell getprop ro.build.version.release
  adb shell getprop ro.build.version.sdk
  adb shell getprop ro.hardware
  adb shell getprop ro.board.platform
  adb shell getprop ro.product.cpu.abi
  adb shell uname -a
  adb shell cat /proc/meminfo | head -12
  adb shell cat /proc/cpuinfo | head -35
  adb shell dumpsys SurfaceFlinger | grep -iE 'mali|G71|G52' || true
  adb shell df -h /data
} 2>&1 | tee "$OUT"
```

No almacenar números de serie, IMEI, cuentas ni identificadores personales en el expediente público. Si se necesitan para diagnóstico local, mantenerlos fuera de Git.

## 3. Rutas de software evaluadas

### A. Android + Termux

Ruta inicial preferida: conservar Android y utilizar Termux para herramientas ARM64, Python, Git, compiladores y pruebas de runtime. Permite obtener una primera línea base con el menor riesgo de modificación del dispositivo.

### B. Debian ARM64 mediante PRoot

PRoot-Distro puede proporcionar un userspace Debian ARM64 dentro de Termux. Esto **no instala un kernel Debian**, no arranca una VM Linux independiente y no concede automáticamente acceso a GPU, dispositivos ni funciones privilegiadas. Las limitaciones de Android y del kernel anfitrión permanecen.

### C. Aplicación Android nativa / JNI

Comparar la ruta Termux con una app nativa basada en NDK/JNI. Candidatos documentales del proyecto Mobile-LLMs-ARM incluyen llama.cpp, llama.kt, MNN, MLC-LLM y ExecuTorch. La disponibilidad de un runtime no implica compatibilidad ni aceleración en el A30s.

### D. Linux nativo / postmarketOS

No se ha localizado una imagen Debian/postmarketOS lista y verificada para esta unidad. Un port nativo exigiría comprobar boot chain, desbloqueo, kernel, device tree, firmware, pantalla, táctil, almacenamiento, USB, Wi-Fi y energía. No se considera una ruta de instalación disponible.

Los repositorios de ROM o kernel de terceros son pistas de investigación, no prueba de soporte Linux mainline ni de compatibilidad de esta unidad.

## 4. Hipótesis de inferencia LLM

Primera hipótesis: inferencia CPU ARM64 con modelos compactos GGUF y contexto pequeño. Los candidatos deben seleccionarse después de conocer la RAM efectiva y el espacio disponible.

| Candidato de evaluación | Propósito | Estado |
|---|---|---|
| SmolLM2 135M cuantizado | Smoke test y latencia mínima | No ejecutado |
| Qwen2.5 0.5B cuantizado | Baseline compacto | No ejecutado |
| Qwen3 0.6B cuantizado | Comparación de familia/modelo | No ejecutado |
| TinyLlama 1.1B cuantizado | Límite superior exploratorio | No ejecutado |
| Modelos de 1.5B o mayores | Estudiar presión de memoria | No recomendar hasta medir RAM |

No se publican estimaciones de tokens/s ni garantías de que un modelo quepa. La memoria disponible, el tamaño real de pesos, el KV cache, el contexto, Android y los procesos residentes determinan la viabilidad. Los modelos de varios miles de millones de parámetros no son objetivo inicial.

## 5. Protocolo de validación LEONES

1. **G0 — Identidad:** modelo exacto, SoC, RAM, almacenamiento, Android/API, ABI, kernel y estado de depuración.
2. **G1 — Entorno:** Termux y Debian PRoot; registrar versiones, arquitectura y límites de permisos.
3. **G2 — Runtime:** compilar/instalar llama.cpp ARM64; registrar commit, flags y backend.
4. **G3 — Smoke test:** modelo pequeño, contexto limitado, prompt fijo y generación reproducible.
5. **G4 — Medición:** TTFT, prefill, decode, RAM pico, temperatura, duración, throttling, consumo si existe fuente fiable y estabilidad.
6. **G5 — Aceleración:** investigar Vulkan/Mali sólo tras identificar driver, API y soporte real; separar compilación de ejecución.
7. **G6 — Linux nativo:** estudio de portabilidad separado; no flashear como parte de esta campaña inicial.

Cada ejecución debe registrar dispositivo/código de modelo, sistema, runtime y commit, modelo/hash/cuanti­zación, contexto, hilos, comando, duración, logs y condiciones térmicas. Una ejecución exploratoria no se etiquetará como benchmark sostenido NEPENTHES.

## 6. Relación con LEONES

- **Mobile-LLMs-ARM:** expediente de dispositivo y matriz Android/Linux ARM.
- **NEPENTHES:** protocolo común de medición móvil, cuando exista una campaña reproducible.
- **Atlas:** identidad y procedencia del dispositivo, runtime y modelos.
- **Router:** futuro perfil hardware-aware, sólo con compatibilidad y mediciones suficientes.
- **REDIL:** candidato a nodo edge; no asumir que la inferencia distribuida será eficiente.
- **Xiaomi Mi 9T Pro:** conservar como referencia móvil existente; no mezclar sus resultados con los del A30s.

## 7. Seguridad y límites

- No desbloquear bootloader, rootear, flashear recovery, ROM, kernel ni firmware durante G0-G5.
- No asumir que USB debugging equivale a root ni que PRoot equivale a Linux nativo.
- No atribuir aceleración GPU/NPU sin evidencia de backend ejecutado.
- No mezclar especificaciones comerciales, estimaciones de encaje y mediciones LEONES.
- No incorporar repositorios externos como dependencias sin revisión de licencia, procedencia, mantenimiento y seguridad.

## 8. Fuentes primarias y referencias

- [Samsung Exynos 7904](https://semiconductor.samsung.com/processor/mobile-processor/exynos-7904/) — referencia del SoC.
- [Termux](https://termux.dev/) y [Termux app](https://github.com/termux/termux-app) — entorno Android.
- [PRoot-Distro](https://github.com/termux/proot-distro) — userspace Linux sin kernel independiente.
- [Debian ARM64](https://www.debian.org/ports/arm64/) — arquitectura de distribución.
- [llama.cpp](https://github.com/ggml-org/llama.cpp) — runtime candidato.
- [Android Debug Bridge](https://developer.android.com/tools/adb) — inventario y depuración.
- [Expediente Mobile-LLMs-ARM](../README.md) — marco de investigación y criterios de evidencia.

## 9. Estado y siguiente gate

**Estado archivado:** investigación documental y plan de validación creados.  
**Pendiente inmediato:** conectar el A30s por USB, autorizar ADB y completar G0.  
**No demostrado:** variante exacta, RAM, versión Android, GPU/driver, ejecución Debian, inferencia LLM, rendimiento, eficiencia energética y Linux nativo.

La campaña sólo avanzará de `pending_review` a `reproduced` o `measured` con evidencias identificables del dispositivo y artefactos reproducibles.
