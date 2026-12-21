# Política estricta de implementación Rust

## Objetivo
Mantener una copia de referencia propia de [morganlinton/BeautifulRust](https://github.com/morganlinton/BeautifulRust) y sincronizarla semanalmente con upstream, preservando atribución y licencia MIT.

## Trabajo
- [ ] Crear el repositorio espejo/fork bajo `robertosantosx2` (nombre propuesto: `BeautifulRust`).
- [ ] Mantener `morganlinton/BeautifulRust` como upstream y la rama `main` como referencia.
- [ ] Configurar sincronización semanal automatizada desde upstream (GitHub Actions, cada lunes).
- [ ] Conservar LICENSE, avisos de copyright y atribución originales.
- [ ] Registrar el commit upstream sincronizado y cualquier conflicto/error.
- [ ] Validar los checks del proyecto upstream antes de adoptar cambios.
- [ ] Documentar en LEONES la versión/commit vigente y el historial de sincronización.

## Política obligatoria para Rust
Hasta que el espejo esté disponible, usar directamente el upstream como fuente normativa. En toda implementación Rust propia:
1. Consultar `rust-best-practices` antes de escribir o modificar Rust.
2. Ejecutar revisión `rust-review` para cambios sustanciales y antes de integrar.
3. Aplicar `rust-port` cuando se porte código a Rust, preservando comportamiento mediante tests.
4. Incorporar las reglas de Clippy compatibles con el proyecto y validar con `cargo fmt --check`, `cargo clippy --all-targets --all-features -- -D warnings` y `cargo test` (ajustando features/targets cuando proceda y documentando excepciones).
5. No copiar código ni textos extensos de terceros sin verificar licencia; usar la guía y sus referencias con atribución.

## Upstream
- Repository: https://github.com/morganlinton/BeautifulRust
- License declarada por upstream: MIT (verificar y conservar el archivo LICENSE en cada sincronización).
- README: https://github.com/morganlinton/BeautifulRust/blob/main/README.md

## Nota de ejecución
La integración GitHub disponible en esta sesión permite operar sobre repositorios existentes, pero no expone la operación de crear un repositorio o hacer un fork. Por ello, la creación del espejo y su workflow quedan como tareas explícitas; no se afirma que el fork ya exista.
