# Inference Optimization — integración documental LEONES

**Estado:** incorporado como referencia externa fijada; no es una dependencia del núcleo ni un runtime aprobado.

## Procedencia y pin

- Upstream: https://github.com/lxe/inference-optimization
- Rama observada: `main`
- Commit fijado: `2a7b6faac1f216c32977a21b7e036f0f755e7aa0`
- Ruta Git: `subprojects/inference-optimization` (submódulo; conserva historial upstream).
- README upstream: [README](https://github.com/lxe/inference-optimization/blob/2a7b6faac1f216c32977a21b7e036f0f755e7aa0/README.md)

## Alcance

El corpus reúne técnicas para acelerar y hacer más eficiente la inferencia: kernels, cuantización, caché, speculative decoding, scheduling, serving y medición. Markdown es la fuente de verdad upstream; las bases SQLite/FTS5 se generan a partir de ese contenido.

LEONES lo incorpora para investigación, descubrimiento y contraste de técnicas candidatas, especialmente en las líneas de llm.asm, NEPENTHES, MoE y runtimes de memoria limitada. No se importa ni se adapta código al núcleo en esta fase.

## Licencias y procedencia

El upstream declara CC0 1.0 Universal para su contenido y software originales, en la medida en que sus contribuyentes tengan los derechos necesarios. Se deben conservar y respetar:
- [LICENSE](https://github.com/lxe/inference-optimization/blob/2a7b6faac1f216c32977a21b7e036f0f755e7aa0/LICENSE)
- [NOTICE.md](https://github.com/lxe/inference-optimization/blob/2a7b6faac1f216c32977a21b7e036f0f755e7aa0/NOTICE.md)

Las referencias, citas, texto o código adaptado de terceros, y dependencias del navegador, no quedan automáticamente bajo CC0: cada fuente y su licencia deben revisarse antes de reutilizar material. CC0 tampoco concede derechos de patentes o marcas.

## Reglas HDAE y límites de evidencia

1. El corpus es una fuente externa; sus resultados permanecen como `reported` hasta reproducirlos.
2. Una técnica no se adopta por aparecer en el catálogo: requiere hipótesis, compatibilidad, riesgos, baseline y gate de aceptación.
3. No ejecutar scripts, instalar dependencias, construir el browser ni descargar artefactos como parte de esta incorporación documental.
4. Antes de portar código, revisar licencia del archivo concreto, dependencias, procedencia, seguridad y compatibilidad con las reglas estrictas del proyecto destino.
5. Las mediciones LEONES requieren protocolo reproducible y hardware propio; claims upstream no son MEASURED.

## Actualización

El submódulo queda fijado al commit indicado. Las actualizaciones futuras deben revisar el diff upstream, licencias y notices, y proponer un nuevo pin mediante PR; no seguir automáticamente `main`.

## Fuentes

- https://github.com/lxe/inference-optimization
- https://github.com/lxe/inference-optimization/blob/2a7b6faac1f216c32977a21b7e036f0f755e7aa0/README.md
- https://github.com/lxe/inference-optimization/blob/2a7b6faac1f216c32977a21b7e036f0f755e7aa0/LICENSE
- https://github.com/lxe/inference-optimization/blob/2a7b6faac1f216c32977a21b7e036f0f755e7aa0/NOTICE.md
