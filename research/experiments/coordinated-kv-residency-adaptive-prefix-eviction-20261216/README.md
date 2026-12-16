# CoRE / APP — Coordinated KV Residency and Adaptive Prefix Eviction

**Fecha de expediente:** 2026-12-16  
**Estado LEONES:** `RESEARCH_ONLY / REVIEWED — documental`  
**Validación propia:** ninguna; no se ha ejecutado, compilado ni integrado CoRE/APP.  
**Repositorio:** [robertosantosx2/LEONES](https://github.com/robertosantosx2/LEONES)  
**Fuente primaria:** [Ling et al., arXiv:2612.16206](https://arxiv.org/abs/2612.16206), enviado el 2026-12-10.  
**Rama:** `research/core-app-kv-residency-2026-12-16`

---

## 1. Objetivo

Archivar y evaluar una política de gestión de KV para cargas agenciales multi-turno, donde varias instancias de servicio comparten memoria de host y mantienen cachés de prefijos parcialmente redundantes.

La investigación se separa en dos problemas:

1. **Residencia coordinada (CoRE):** maximizar los bloques de prefijo reutilizables bajo un presupuesto global de memoria, evitando copias redundantes entre instancias y niveles.
2. **Desalojo adaptativo de prefijos (APP):** identificar qué partes de un prefijo han quedado inutilizables después de reescrituras del historial y decidir qué bloques inactivos conservar según la probabilidad/coste de reutilización.

No es una propuesta para reemplazar el almacenamiento KV, la cuantización ni el motor de inferencia. Es una capa de coordinación y política de caché.

## 2. Fuente y contribuciones descritas por los autores

El artículo estudia serving agencial con prompts largos, respuestas cortas y reenvío repetido del historial. Formula la caché KV multi-instancia como maximización de reutilización de prefijos alcanzables con un presupuesto global.

### 2.1 CoRE — Coordinated Residency Engine

- Trata cada bloque KV como un objeto lógico globalmente compartido y alcanzable desde las instancias participantes.
- Mantiene una visión coordinada de la residencia en las GPU de las instancias y el pool compartido de host.
- Prioriza recuperar capacidad eliminando copias redundantes antes de desalojar contenido único reutilizable.
- Busca reducir la fragmentación lógica causada por cachés aisladas por instancia y por nivel.

### 2.2 APP — Adaptive Prefix Portfolio

- Reconoce que una reescritura del contexto puede invalidar un sufijo entero aunque el prefijo anterior siga siendo reutilizable.
- Prioriza desalojar primero los sufijos que ya no pueden reutilizarse debido a esas reescrituras.
- Modela los intervalos entre reapariciones teniendo en cuenta solicitudes intercaladas, no solo el tiempo transcurrido.
- Cambia en línea entre tres modelos de tiempo de retorno para adaptar la decisión a los patrones observados.

El artículo implementa CoRE y APP sobre vLLM con Mooncake y evalúa cuatro cargas agenciales de programación. Los resultados publicados son afirmaciones de los autores, no resultados reproducidos por LEONES.

## 3. Resultados publicados y límites

El resumen del artículo informa de:

- CoRE: reducción de TTFT medio de hasta el 38 % con nivel host y hasta el 52 % sin ese nivel en los escenarios reportados.
- APP por sí solo: reducción de TTFT de hasta el 34 %.
- Simulación APP: mejora de 6,4 puntos porcentuales en aciertos de prefijo contiguo frente a LRU.

La evaluación ampliada también reporta mejoras de CoRE del 29–38 % en tres cargas de contexto largo con host y del 39–52 % sin host. La afinidad de sesión aporta mejoras adicionales en esos escenarios.

**Límites relevantes:**

- En SWE-agent, cuyo baseline ya presenta un hit rate de prefijo alto (94,7 %), la coordinación de CoRE con host introduce un aumento de TTFT de 9,7 % (41 ms) en el escenario descrito. La coordinación no es gratis y puede perjudicar cargas próximas al techo de reutilización.
- APP se evalúa/despliega en el pool compartido de host; extenderlo a los pools HBM de cada instancia queda como trabajo futuro en el artículo.
- Las cifras son específicas de las trazas, topología, runtime y configuración de los autores. No se deben trasladar a MSI, Strata, llm.asm ni a un servicio de una sola GPU.
- El artículo es un preprint; LEONES no ha validado independientemente su método ni sus resultados.

Fuente: [arXiv:2612.16206](https://arxiv.org/abs/2612.16206).

## 4. Auditoría de solapamientos en LEONES

La inspección de `main` y de las ramas remotas conocidas no encontró un expediente previo dedicado a CoRE, APP, Mooncake o residencia KV multi-instancia. Sí existen líneas próximas que deben mantenerse separadas:

| Línea | Responsabilidad principal | Relación con CoRE/APP | Límite de separación |
|---|---|---|---|
| **MFlashKV / FlashKV** | Persistencia, recuperación y transporte de bloques KV; almacenamiento fuera de HBM | CoRE podría coordinar qué instancia/nivel mantiene una copia alcanzable; MFlashKV/FlashKV podrían proporcionar transporte o persistencia | No confundir política de residencia con formato, ledger, snapshot o backend NVMe |
| **Mooncake** | Infraestructura de serving/transferencia y pool de KV compartido usado por el artículo | Es el entorno de integración publicado para CoRE/APP | No asumir que LEONES ya dispone de Mooncake integrado o validado |
| **KVarN** | Cuantización y reducción de bytes por bloque KV | Podría reducir el coste de capacidad de los bloques que CoRE administra | No resuelve directorio global, deduplicación entre instancias ni predicción de reutilización |
| **KVarN prefix restore** | Contratos de restauración y publicación de prefijos en la línea experimental KVarN | Intersección en identidad, validez y recuperación de prefijos | Es un contrato local de restauración; no equivale a APP ni a coordinación multi-instancia |
| **Lux / PHOTON** | Compresión jerárquica, recuperación dinámica, prefetch y optimización de inferencia | Comparte problemas de recuperación, localidad y residencia | La auditoría PHOTON del 08-12 es documental; no hay integración aceptada ni equivalencia con CoRE |
| **SoloSpec / MTP / DFlash2** | Aceleración de generación mediante propuestas especulativas | Podrían cambiar el patrón temporal de acceso a KV | No son políticas de residencia ni de desalojo |
| **NEPENTHES** | Perfilado, capacidad y ejecución out-of-core | Aporta metodología para medir memoria, transferencias, presión y degradación | No sustituye una política de caché agencial ni un directorio global |

Referencias internas:
- [Auditoría comparativa PHOTON (08-12-2026)](https://github.com/robertosantosx2/LEONES/tree/research/photon-ecosystem-comparative-audit-2026-12-08/research/experiments/photon-ecosystem-comparative-audit-20261208).
- [NEPENTHES — issue #148](https://github.com/robertosantosx2/LEONES/issues/148).
- [KVarN prefix restore contract](https://github.com/robertosantosx2/LEONES/tree/research/kvarn-pr-prefix-restore-contract-20261214).

La ausencia de coincidencias en esta auditoría no demuestra que ningún experimento local no archivado exista; significa que no se ha localizado evidencia versionada suficiente en LEONES para atribuirle esa implementación.

## 5. Preguntas técnicas que LEONES debe resolver

### CoRE

1. ¿Cuál es la identidad canónica de un bloque? Debe incorporar modelo/revisión, configuración de atención, posición, tokens/prefijo y formato KV; un hash de tokens aislado no basta para garantizar compatibilidad.
2. ¿Cómo se representa un objeto lógico con varias ubicaciones físicas (HBM, RAM, almacenamiento)?
3. ¿Cómo se gestionan referencias activas, leases, pinning, expiración y liberación segura?
4. ¿Cómo se evita que dos instancias publiquen simultáneamente copias incompatibles o que una ubicación se libere mientras existe un lector?
5. ¿Cuándo compensa consultar el directorio global frente a reutilizar una caché local?
6. ¿Qué coste añaden lookup, transferencia entre peers, sincronización y backpressure?

### APP

1. ¿Cómo detectar exactamente el punto de divergencia cuando se reescribe el historial?
2. ¿Cómo invalidar el sufijo dependiente sin borrar un prefijo común todavía válido?
3. ¿Qué observaciones se necesitan para estimar la distribución de retorno de una sesión?
4. ¿Cómo distinguir solicitudes intercaladas de una sesión de las de otras sesiones?
5. ¿Qué política se usa cuando no hay historial suficiente para seleccionar un modelo?
6. ¿Cómo evitar que la predicción desaloje bloques activos, fijados o necesarios para una operación en curso?

## 6. Plan de evaluación LEONES

### Fase 0 — Auditoría documental (actual)

- [x] Identificar el artículo y registrar sus contribuciones.
- [x] Revisar inventario maestro y ramas remotas de LEONES para evitar duplicados.
- [x] Separar CoRE, APP, Mooncake, MFlashKV/FlashKV, KVarN y PHOTON por responsabilidad.
- [x] Registrar límites y resultados como afirmaciones externas.
- [ ] Completar lectura técnica del paper y extraer pseudocódigo, estructuras y supuestos exactos.
- [ ] Auditar versiones/contratos actuales de vLLM y Mooncake antes de plantear un port.

### Fase 1 — Modelo de trazas y simulador (GitHub-first)

Crear un simulador determinista, sin servidor ni GPU, con trazas sintéticas y después trazas agenciales públicas o autorizadas.

Políticas mínimas:
- LRU por bloque.
- LRU consciente de prefijo contiguo.
- APP simplificado con invalidación de sufijos y predicción de retorno.
- CoRE simplificado con directorio global y deduplicación lógica.
- CoRE + APP.

Métricas:
- hit rate de prefijo contiguo (no solo hits de bloques aislados).
- tokens reutilizados por solicitud.
- TTFT estimado desglosado: lookup, transferencia y prefill residual.
- bytes residentes y bytes duplicados por nivel/instancia.
- número de lookups, transferencias y desalojos.
- falsos desalojos de prefijos que vuelven a utilizarse.
- coste de coordinación y degradación en cargas con hit rate ya alto.

Cada resultado debe incluir semilla, traza, configuración, versión del simulador y hashes.

### Fase 2 — Contratos e invariantes

Especificar sin integrar todavía en un runtime:
- identidad de bloque y prefijo;
- directorio lógico y ubicaciones físicas;
- estados active/inactive/evicting/transferring;
- leases/refcounts y protección de lectores;
- publicación atómica y recuperación tras fallo;
- invalidación de sufijos tras reescritura;
- backpressure y fallback local cuando el directorio no está disponible.

### Fase 3 — Prototipo de una sola máquina

Solo después de superar la simulación:
- emular varias instancias lógicas en un único host;
- separar pools por instancia y un pool host compartido;
- medir el coste de directorio y deduplicación;
- ejecutar pruebas unitarias, deterministas y de presión de memoria;
- no presentar emulación como resultado distribuido real.

### Fase 4 — Integración opcional

Evaluar una integración con Mooncake/vLLM únicamente si:
- los contratos anteriores están estables;
- existe una línea base comparable;
- se puede reproducir un workload agencial;
- el coste de coordinación no anula el ahorro de TTFT;
- la compatibilidad de versiones y licencias está auditada.

No se propone todavía portar CoRE/APP a llm.asm, Strata o FlashKV.

## 7. Protocolo de comparación

La comparación debe separar las variables:

| Experimento | Directorio global | APP | Nivel host | Propósito |
|---|---:|---:|---:|---|
| Baseline LRU | No | No | Sí | Referencia simple |
| Prefix-LRU | No | No | Sí | Aislar el efecto de preservar prefijos contiguos |
| CoRE | Sí | No | Sí / No | Medir deduplicación y coordinación |
| APP | No | Sí | Sí | Medir invalidación y predicción de retorno |
| CoRE + APP | Sí | Sí | Sí | Medir interacción y coste combinado |
| CoRE con afinidad | Sí | No | Sí | Separar efecto de routing del de residencia |

No mezclar resultados de simulación, emulación single-host y clúster físico. Comparar por separado cargas con alta reutilización y cargas cercanas al techo de hit rate.

## 8. Adecuación al laboratorio LEONES

El MSI Thin 15 B12UC (i7-12650H, 14 GiB RAM, RTX 3050 Laptop 4 GiB) no reproduce el entorno multi-GPU distribuido del artículo. Es adecuado para:
- simulación CPU de políticas y trazas;
- pruebas de identidad, invalidación y contabilidad;
- emulación de varias instancias lógicas;
- microbenchmarks locales de hashing/directorio.

No es evidencia válida de escalabilidad multi-GPU, transferencia peer-to-peer distribuida ni rendimiento de un clúster vLLM/Mooncake. No lanzar pruebas físicas hasta que el simulador y los contratos definan una hipótesis concreta y un presupuesto seguro.

## 9. Criterios de aceptación del expediente

El trabajo solo podrá avanzar de REVIEWED a TESTED cuando:
- el simulador tenga tests de determinismo y casos de prefijo común/divergente;
- la invalidación de sufijos no afecte a bloques activos ni a prefijos comunes;
- el directorio no libere ubicaciones con lectores o leases vigentes;
- exista comparación LRU / Prefix-LRU / APP y CoRE / CoRE+APP;
- los costes de coordinación y casos de regresión estén documentados;
- cada afirmación esté vinculada a un artefacto y hash reproducible.

La integración runtime requiere una fase de aceptación separada.

## 10. Decisión provisional

**Mantener como investigación independiente de LEONES.** La contribución potencial está en coordinar la alcanzabilidad y la vida útil de prefijos compartidos, no en crear otro formato KV.

Orden recomendado:
1. cerrar auditoría del paper;
2. simulador APP/CoRE con trazas;
3. contratos de identidad, lease, invalidación y directorio;
4. emulación local;
5. evaluar Mooncake/vLLM;
6. estudiar interoperabilidad con FlashKV y KVarN sin acoplarlos prematuramente.

No se autoriza por este expediente ninguna integración upstream, modificación de runtime, descarga de modelos, benchmark MSI ni cambio en los worktrees locales.

---

## Fuentes

- Ling et al., [Coordinated KV Cache Residency and Adaptive Prefix Eviction for Agentic LLM Serving](https://arxiv.org/abs/2612.16206), arXiv:2612.16206 (2026).
- [LEONES — inventario maestro de modelos y motores](https://github.com/robertosantosx2/LEONES/blob/main/docs/benchmarks/INVENTARIO_MODELOS_Y_MOTORES.md).
- [LEONES — auditoría PHOTON y arquitecturas relacionadas](https://github.com/robertosantosx2/LEONES/tree/research/photon-ecosystem-comparative-audit-2026-12-08/research/experiments/photon-ecosystem-comparative-audit-20261208).
- [LEONES — NEPENTHES issue #148](https://github.com/robertosantosx2/LEONES/issues/148).
