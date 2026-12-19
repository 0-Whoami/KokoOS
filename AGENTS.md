# Coding Guidelines

## Structure

- Write code in flow-of-execution order: definitions appear before use.
- No prototype or forward declarations for internal functions.
- Keep reading top-down; avoid jumping between distant parts of a file.
- Keep header boundaries to two tiers: public (`<component>/include/<component>/`, exported to SDK; CPU-portable `arch_*` contract only in `kernel/include/kernel/arch.h`, board timer contract only in `kernel/include/kernel/board.h`) and private (`<component>/src/`). Enforce module visibility via per-module `-I` (`self + REQUIRES`) and `make check-boundaries` with zero `internal/` header trees.

## Economy

- Less code, fewer variables. No duplicated code; extract a function or constant instead.
- Prefer compile-time values (constexpr, const, macros, enums) over runtime variables.

## Abstraction

- Use functions, modules, and encapsulation only when they cost nothing at runtime.
- Verify the compiler removes the abstraction (check the output or assembly when it matters).

## Optimization

- Optimization is a priority. Choose efficient algorithms and data layouts first.
- Before writing, consider whether a faster or simpler approach exists, and say so briefly.
- Use compile-time selection whenever it removes runtime branches or variables: `#if`, `#ifdef`, `#elif`, `constexpr`, `if constexpr`, `static_assert`, `_Static_assert`, and templates.
- Resolve configuration, sizes, and feature flags at compile time instead of checking them at runtime.

## Naming

- Short, self-explanatory names. Avoid abbreviations that need a comment to decode.
- Use generic, domain-standard names without project or brand prefixes (e.g., `INIT_FS`, `MAX_TASKS`, `app_entry_t`, not `KOKO_INIT_FS` or `koko_app_entry_t`).

## Style

- Visually clean, consistently formatted code with clear spacing and alignment.
- Use Doxygen `@`-style comments (`/** @brief ... @param ... @return ... */`, `/**< ... */` for struct/enum members, `@file`/`@brief` file headers) across C/C++/ASM source and header files:
  - Public functions/macros/types: full Doxygen block on the `.h`/`.hpp` declaration (covering parameters, return/errno values, preconditions, IRQ/lock rules, and compile-time gating).
  - `.c` implementations: keep concise internal notes on public definitions where non-obvious (avoid duplicating `.h` blocks), and full Doxygen blocks on `static` functions, file-scope variables, internal structs/enums, and macros.
  - Skip trivial local variables inside function bodies.

## Documentation (Mandatory Before Pushing)

- **No push without updated docs**: Every change to build rules, `CONFIG_KEYS`, public headers, linker sections, boot flow, drivers, apps, or kernel behavior **must** update the affected documentation before pushing (`README.md`, `docs/`, component `README.md`s, and `kernel/readme.md` when `kernel/` changes).
- Run `python3 tools/check_docs.py` (`make check-docs`) before submitting changes; it is a developer verification check, not a build prerequisite. It verifies source-path coverage, glossary heading links, and relative Markdown links and images across `docs/`, `README.md`, component `README.md`s (`os/`, `fs/`, `drivers/`, `lib/`, `boards/`), and `kernel/readme.md` for source files under `kernel/src/`, `kernel/include/`, `kernel/arch/`, `os/`, `fs/`, `drivers/`, `lib/`, `boards/`, and `mk/`.
- Every first-use glossary link must point to an existing heading in `docs/glossary.md`. Fix broken relative Markdown links and images before submitting.
- The pull request template includes a documentation checkbox. Complete it for every pull request, including when a documentation update is not needed.
- **Verify against code**: State only exact file paths, symbol names, types, valid ranges, return/error conventions, and compile-time flags verified in the source.
- **Clarity & specification**: Lead with a concise mental model (how and why it works), then give the exact specification (tables, signatures, invariants) with minimal ambiguity.
- **Sync SDK & API docs**: Keep `mk/sdk.mk` header allowlists and `docs/Doxyfile` compatible with `make check-sdk` and `make docs` (`build/docs/html/index.html`) when adding new source/header directories.

## Responses

- Be concise. Give code and only the explanation that's needed.
- Confirm your understanding of the context before writing code when requirements are unclear.
- Revisit earlier decisions when new information appears.
