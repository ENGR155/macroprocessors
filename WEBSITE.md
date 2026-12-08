# E155 Magnetic Levitation — Quarto report website

The report site documents the completed MicroPEs levitator and ESP32 dashboard. The team's final confirmation establishes working levitation and passing website specifications.

## Build

Run from the repository root:

~~~powershell
quarto render
node tools/check-site.mjs
quarto preview --no-browser
~~~

Output is generated in the ignored `_site/` folder. Local rendering does not publish. The existing GitHub Pages workflow can be updated with `quarto publish gh-pages` when publication is intended.

## Page map

| Source | Purpose |
|---|---|
| `index.qmd` | Project introduction and final outcome |
| `final-report.qmd` | Abstract, architecture, implementation, results, decisions, and source record |
| `design.qmd`, `mcu.qmd`, `fpga.qmd` | Final system responsibilities and implementation |
| `web.qmd` | ESP32 runtime interface and operation |
| `hardware.qmd` | Structure, sensing, power stage, inventory |
| `results.qmd`, `docs/checkoff.md` | Final acceptance and original proposal comparison |
| `documentation.qmd` | Report materials, sources, and build links |
| `progress.qmd`, `updates.qmd` | Historical development record |
| `about.qmd`, `references.qmd`, `ai.qmd` | Team, references, acknowledgements, and assistance |
| `hardware/final-components.csv` | Known final components; missing prices explicitly identified |

## Source and resources

The final runtime workspace is `final_test1/`. Keep published resources explicitly listed in `_quarto.yml`; do not copy MCU dependency trees, build directories, CAD environments, or graph caches. Root-anchor all resource globs with `/` to prevent recursive dependency matching.

The current matching source set is `fpga/pwm_sweeper2` with the STM32 and ESP32 in `final_test1`. It retains 24-bit position transfers and adds 152-bit PID transactions. The former 112-bit link is historical. Position targets remain estimates; PID gains have validated readback. Runtime UART is 500000 baud, and browser scheduling targets 30 Hz. Do not interpret internal counts as millimetres.

Current verified Jacquard downloads are published under `assets/final-build`. Preserve the manifest with the source zip and bitstream; tool timing reports do not establish a powered tuning test. The report links the team's demonstration video separately from latest-revision acceptance.

Historical pages keep dated wording below a current-status notice. CAD views and midpoint schematics retain their original labels; they are not final assembly photographs or updated power-stage drawings. Prices, measurements, and multimedia must come from the team.

Quarto Mermaid blocks use `{mermaid}` fences. `tools/check-site.mjs` checks local links, resources, and fragment IDs. The report uses local Quarto assets and native MathML.
