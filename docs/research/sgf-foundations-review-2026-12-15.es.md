# SGF: trabajos de partida y fundamentos de la implementación

**Fecha:** 15 de diciembre de 2026  
**Ámbito:** referencias utilizadas antes de iniciar SGF-RS y la posterior integración con motores.  
**Naturaleza:** síntesis técnica de fuentes públicas. Los resultados atribuidos a sus autores no constituyen una reproducción independiente de LEONES.

## Resumen ejecutivo

El trabajo de Semantic Gravity Fields (SGF) parte de dos referencias complementarias, pero no equivalentes:

1. **Curtis Siemens, _Fixed Memory, Long Context: Semantic Gravity Fields for Unmodified Language Models_**, artículo de investigación publicado como arXiv:2612.17084.
2. **Kyle «esSOBi» Stone, repositorio data2json/sgf**, implementación clean-room de código abierto en PyTorch. No es un segundo paper académico, sino una materialización independiente de las ideas del artículo de Siemens.

El paper proporciona la hipótesis y la arquitectura conceptual: sustituir el crecimiento ilimitado de la KV cache por un estado residente de tamaño fijo, conservar detalles exactos fuera de ese estado y recuperarlos cuando sean necesarios. La implementación de Stone ofrece una referencia de ingeniería concreta, con un campo GPU preasignado, tratamiento híbrido de capas de atención y memoria orbital con recuperación de KV.

Nuestra decisión fue no convertir ninguna referencia en dependencia ni intentar reproducir sin más sus resultados. SGF-RS se desarrolló como una implementación Rust independiente, priorizando invariantes, estructuras verificables, identidad exacta y separación entre representación semántica, política de residencia y ciclo de vida físico.

## 1. Paper original: Curtis Siemens

**Título:** _Fixed Memory, Long Context: Semantic Gravity Fields for Unmodified Language Models_  
**Autor:** Curtis Siemens  
**Referencia:** [arXiv:2612.17084](https://arxiv.org/abs/2612.17084)  
**Versión consultada:** v1, enviada el 10 de diciembre de 2026.

### Problema e idea central

En un Transformer convencional, la KV cache crece con cada token leído. A medida que aumenta el historial, crecen la memoria necesaria para conservar claves y valores y el coste de atender a ese historial. Las alternativas habituales —más memoria, extensión del contexto mediante entrenamiento, ventanas deslizantes o recuperación externa— implican compromisos distintos.

Siemens propone Semantic Gravity Fields como sustitución de la KV cache para modelos preentrenados, sin modificarlos ni volver a entrenarlos.

SGF mantiene una representación residente de tamaño fijo que resume el historial procesado. No se limita a conservar los tokens más recientes ni a descartar sin más los antiguos: incorpora la historia al campo y comprime la información mediante estructuras semánticas.

La arquitectura se complementa con **Orbital Memory**, almacenamiento externo que conserva detalles exactos que podrían ser necesarios más adelante. Cuando una consulta requiere esos detalles, **Orbital Recall** los recupera y los vuelve a introducir en el contexto del modelo.

En términos funcionales, la propuesta separa:

- **Estado residente:** representación acotada del historial, apta para permanecer en memoria principal y GPU.
- **Compresión semántica:** organización de la información histórica en estructuras del campo, en lugar de depender exclusivamente de una política de expulsión por antigüedad.
- **Memoria orbital:** conservación de detalles exactos fuera del campo residente.
- **Recuperación orbital:** selección y reintroducción de información recuperada cuando una consulta la necesita.
- **Contexto activo:** información reciente y recuperada que el modelo utiliza en su siguiente operación de inferencia.

El artículo desarrolla mecanismos de representación semántica —incluidas anclas y pozos (wells)— y trata el marco posicional para que el modelo pueda operar con posiciones acotadas dentro del rango para el que fue entrenado. El objetivo es que la longitud efectiva del historial no obligue a que el estado residente crezca proporcionalmente.

### Resultados comunicados por el artículo

El trabajo evalúa Gemma 4 E2B, un modelo de aproximadamente 2.000 millones de parámetros efectivos, entrenado con un contexto de 128K.

| Longitud de contexto | Puntuación RULER comunicada |
|---:|---:|
| 128K | 87,1 |
| 1M | 86,3 |
| 2M | 80,7 |
| 4M | 82,4 |

El artículo indica que el estado residente se mantiene alrededor de **19 MB** entre 4K y 4M tokens. También comunica dos conversaciones de 20.000 turnos, de 8,4M y 9,2M tokens, y una evaluación de 424 preguntas sobre hechos mencionados incidentalmente en una conversación de cuatro años y dos millones de tokens, con un 71 % de respuestas correctas para E2B usando *thinking*.

Estas cifras son resultados comunicados por el autor del paper. No son resultados reproducidos ni verificados independientemente por LEONES o SGF-RS.

### Límites de interpretación

- Los resultados corresponden a los modelos, tareas, protocolos y condiciones descritos en el artículo; no deben extrapolarse automáticamente a otros motores o arquitecturas.
- Una memoria residente pequeña no implica que desaparezcan los costes de almacenamiento, lectura, búsqueda, recuperación o rehidratación.
- La recuperación exacta depende de que Orbital Memory conserve el detalle necesario y de que el modelo utilice correctamente el material recuperado.
- El artículo identifica el método como *patent pending*. La referencia pública no equivale a una implementación oficial completa y reutilizable.

## 2. Implementación clean-room: Kyle «esSOBi» Stone

**Autor:** Kyle «esSOBi» Stone  
**Repositorio:** [github.com/data2json/sgf](https://github.com/data2json/sgf)  
**Base declarada:** implementación clean-room del paper de Siemens.  
**Tecnología:** Python, PyTorch y Triton.  
**Licencia indicada en el repositorio:** Apache-2.0.

### Propósito

El repositorio convierte las ideas generales de SGF en una implementación experimental concreta. Su valor como referencia es mostrar cómo abordar la reserva de memoria, la atención híbrida, el marco posicional y la recuperación de información exacta sin depender de una implementación oficial del paper.

El propio repositorio declara que ciertas piezas son aproximaciones clean-room, no una reproducción literal de todos los detalles internos del artículo. En particular, el presupuesto de slots se deriva de las tablas publicadas, mientras que el coste de fusión por pares, la puerta de escritura por *surprisal* y el scorer de recuperación se implementan como aproximaciones independientes.

### Decisiones técnicas principales

1. **Campo GPU preasignado:** reserva una estructura de tamaño fijo para evitar que la memoria residente crezca con cada token.
2. **Atención híbrida:** en Qwen3.5-0.8B, interviene únicamente en las seis capas full_attention identificadas por el proyecto (índices 3, 7, 11, 15, 19 y 23). Las capas linear_attention de Gated DeltaNet mantienen sus estados recurrentes y convolucionales nativos.
3. **Marco RoPE acotado:** utiliza un mapeo de posiciones acotado mediante torch.cummax, en vez de permitir que las posiciones presentadas al modelo crezcan indefinidamente.
4. **Memoria orbital:** combina un índice invertido y una política LRU en RAM con persistencia SQLite3 WAL.
5. **Admisión y recuperación:** utiliza señales de novedad/surprisal y recuperación por etapas para seleccionar información histórica.
6. **Rehidratación de KV:** vuelve a introducir los candidatos recuperados mediante prefill con los pesos compartidos del modelo, sin inyectar texto recuperado directamente en el prompt del usuario.

### Resultados declarados en el README

Para Qwen/Qwen3.5-0.8B, el README describe una caché KV residente de **16,63 MB** entre 16K y 1.048.576 tokens, con una deriva de memoria PyTorch asignada de aproximadamente −0,014 MB en ese intervalo. Un millón de tokens equivale a cuatro veces el límite posicional nativo de 262.144 tokens que el README atribuye a ese modelo.

El repositorio también publica experimentos de recuperación orbital, evaluaciones con formatos no vistos, comparaciones con atención completa y RAG, pruebas de escalado a 512K y 1M, y una integración experimental con el backend V1 de vLLM.

No deben mezclarse estos datos con los del paper: **16,63 MB y el ensayo de Qwen3.5-0.8B pertenecen a la implementación de Stone; los aproximadamente 19 MB y las puntuaciones RULER de Gemma 4 E2B pertenecen al artículo de Siemens.** Son modelos, implementaciones y protocolos distintos.

Los resultados del README son resultados declarados por el mantenedor del repositorio. No equivalen a una reproducción independiente de LEONES y no deben interpretarse como una garantía de rendimiento en otra GPU, otro modelo o un dispositivo móvil.

## 3. Comparación de las dos referencias

| Dimensión | Siemens: paper | Stone: implementación |
|---|---|---|
| Tipo de trabajo | Artículo de investigación | Repositorio de software clean-room |
| Aportación | Arquitectura y evaluación de SGF | Materialización experimental en PyTorch/Triton |
| Memoria residente | Campo de tamaño fijo | Campo GPU preasignado |
| Compresión | Representación semántica del historial | Heurísticas de fusión implementadas de forma independiente |
| Memoria exacta | Orbital Memory | Índice RAM/LRU y SQLite WAL |
| Recuperación | Orbital Recall | Recuperación por etapas y rehidratación de KV |
| Modelo destacado | Gemma 4 E2B | Qwen3.5-0.8B |
| Cifra destacada | ~19 MB; RULER hasta 4M | 16,63 MB; experimento hasta 1M |
| Naturaleza de la evidencia | Resultados del artículo | Resultados y benchmarks publicados por el repositorio |

## 4. Qué adoptamos como principios y qué construimos de forma independiente

Las dos referencias nos permitieron identificar principios útiles:

- Mantener un presupuesto residente acotado.
- Evitar que la memoria histórica dependa únicamente de una ventana deslizante.
- Separar la representación semántica aproximada de la conservación exacta de hechos.
- Recuperar detalles exactos bajo demanda.
- Tratar el marco posicional como parte del contrato de integración con el modelo.
- Tener en cuenta las diferencias entre capas de atención global y capas recurrentes en arquitecturas híbridas.

Sin embargo, no adoptamos como hechos demostrados para nuestra implementación las cifras de los autores. Tampoco asumimos que una estructura semántica pueda representar sin pérdida todas las claves y valores originales.

### Nuestra línea SGF-RS

Desarrollamos SGF-RS como proyecto Rust independiente. El prototipo se organiza en torno a:

- Un campo vectorial de capacidad fija.
- Ventana reciente exacta y acotada.
- Almacén append-only de fuentes exactas.
- Políticas léxicas de escritura y recuperación.
- Referencia de atención sintética y benchmarks de investigación.

A su alrededor se desarrollaron dos subsistemas complementarios:

- **APP:** política de acceso y residencia, con orden de solicitudes y simulación de caché por niveles.
- **CoRE:** autoridad sobre el ciclo de vida físico, las réplicas, las generaciones, las transferencias y las evicciones.

La separación es deliberada: una representación semántica no debe confundirse con la identidad física de una página KV. Un centroide puede representar de forma aproximada un conjunto de claves heterogéneas; no es una página original ni permite reconstruir automáticamente su KV exacta.

### Qué no está demostrado todavía en SGF-RS

El prototipo no es un runtime de inferencia ni un reemplazo productivo de una KV cache. No hemos demostrado todavía:

- Extracción de K/V desde un modelo real.
- Adaptación RoPE/frame por capa y cabeza.
- Integración completa con GQA/MQA y modelos híbridos.
- Restauración causal exacta de KV.
- Kernels GPU operativos.
- Benchmarks con modelos reales y evaluación de calidad de generación.
- Integración en vivo con el allocator o el ciclo de vida físico de TensorFold.

Los contratos y replay harness de CoRE/APP son pasos de ingeniería y validación de invariantes; no equivalen a transporte entre procesos ni a control real de memoria GPU.

## 5. Conclusión

La relación entre las referencias y nuestro trabajo puede resumirse así:

- **Siemens nos proporcionó la hipótesis arquitectónica:** un campo semántico residente de tamaño fijo, acompañado de almacenamiento exacto y recuperación orbital.
- **Stone nos proporcionó una referencia de ingeniería:** una implementación clean-room que muestra decisiones concretas para GPU, atención híbrida, posiciones acotadas y rehidratación de KV.
- **SGF-RS representa una tercera línea independiente:** una implementación Rust centrada en invariantes, trazabilidad, identidad exacta y contratos seguros entre memoria semántica, política de residencia y memoria física.

La conclusión técnica no es que SGF-RS haya reproducido los resultados de Siemens o Stone. La conclusión es que hemos convertido parte de la arquitectura conceptual en componentes independientes y verificables, y hemos preparado contratos para una integración futura con un motor real.

La siguiente validación sustantiva requiere instrumentar un motor real, observar su ciclo de vida de páginas KV y medir tanto el coste de recuperación como la calidad de generación. Hasta completar esas etapas, las cifras de los dos trabajos de partida deben permanecer atribuidas a sus respectivos autores.

## Fuentes primarias

1. Curtis Siemens, [arXiv:2612.17084 — _Fixed Memory, Long Context: Semantic Gravity Fields for Unmodified Language Models_](https://arxiv.org/abs/2612.17084).
2. Kyle «esSOBi» Stone, [repositorio data2json/sgf](https://github.com/data2json/sgf), especialmente su [README](https://github.com/data2json/sgf/blob/main/README.md).
3. [SGF-RS](https://github.com/robertosantosx2/sgf-rs), implementación Rust independiente desarrollada en el proyecto.
