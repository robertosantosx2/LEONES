# Manifiesto de artefactos — Qwen3-8B AVX-VNNI 2026-12-03

| Artefacto | Identificador / SHA-256 | Estado y procedencia |
|---|---|---|
| Modelo Qwen3-8B Q8_0 `.asmbin v2` | `7ec60f1784797259fad13e13339f342a9fb84881cc9dd6ac4513b7777d0a5c5f` | Hash comunicado desde MSI; 8,713,535,680 bytes; no copiado a LEONES |
| Ejecutable AVX2 inicial | `4ab0045eb92641e62d69f8354a2db09f71cf880905c15c813eca4424053ee5cd` | Hash comunicado desde MSI; binario local no copiado |
| Ejecutable AVX-VNNI inicial | `57e809a7ee4c226a03fc2a1533d641c6e3798825ef32ca7eaf71328854d96e38` | Hash comunicado desde MSI; binario local no copiado |
| Head PR upstream #99 | `84518d9d677d013f4d551ad5aa9d21859202d0c7` | Commit completo de código/workflow |
| CI #152 | `47002754276` | Run success; https://github.com/alesha-pro/llm.asm/actions/runs/47002754276 |
| PR upstream | `#99` | https://github.com/alesha-pro/llm.asm/pull/99 |
| Transcripción consolidada | `MSI-VALIDATION-TRANSCRIPT.md` | Resultados comunicados; no stdout íntegro |
| Informe técnico | `README.md` | Dossier principal de este experimento |

## Fuentes de verdad y advertencias

- El PR #99 contiene el diff íntegro de los siete ficheros modificados y la documentación de resultados.
- El workflow CI #152 conserva la ejecución de build/tests/QEMU.
- Los hashes de modelo y binarios son identificadores comunicados durante la sesión. No se han vuelto a calcular desde los ficheros físicos en esta tarea.
- No se inventan hashes de logs inexistentes ni se declara que los binarios estén archivados.
- Los logs crudos MSI del experimento 2026-12-03 no estuvieron disponibles para carga. La transcripción anexa conserva resultados y estados, con esa limitación explícita.
- La campaña anterior del 2026-12-02 tiene su propio TAR, SHA256SUMS y raw/; no reutilizar esos hashes para este experimento.
