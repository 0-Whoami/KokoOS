# Documentation work-unit ownership

Each Phase 1 unit may edit only the files listed in its row. Requests for terms
not in the Phase 0 glossary belong in `.work/requests/<unit-id>.txt`.

| Unit | Owned files |
| --- | --- |
| R1 | `README.md` |
| G1 | `docs/glossary.md` |
| C1 | `docs/guide/Getting-Started.md`, `docs/guide/App-Development.md`, `docs/guide/Reading-Guide.md` |
| A1 | `docs/internals/Architecture.md`, `docs/internals/Porting-and-Hardware-Accel.md` |
| A2 | `docs/reference/Build-and-Config.md`, `docs/reference/OS-API-Reference.md` |
| K1 | `kernel/readme.md`, `kernel/docs/architecture.md`, `kernel/docs/scheduler-and-sync.md`, `kernel/docs/arch-porting.md` |
| D1 | `docs/assets/*.svg` |
| CI1 | `AGENTS.md`, `.github/workflows/docs-check.yml`, `.github/pull_request_template.md`, `scripts/check_docs.py` |
| W1 | No files; read-only build check |

Phase 1 units must not edit `docs/glossary.md`, `README.md`, or
`docs/STYLE.md` outside their listed ownership. In particular, only G1 edits
the glossary, only R1 edits the README, and no Phase 1 unit edits the style
contract.
