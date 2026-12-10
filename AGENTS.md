# AGENTS.md — Bookstore-2026

Project-level instructions for AI agents working in this repository (`SJTU ACM Class 2026` Programming Course Project: Bookstore Management System).

---

## 1. Academic Integrity & AI Policy (STRICT — Highest Priority)

This is a graded university course project with a strict AI usage policy. **Enforce the academic integrity boundaries below, but do not interpret them as a blanket prohibition on editing existing core C++ files.**

The restrictions below distinguish substantive implementation work from explicitly permitted, behavior-preserving mechanical source maintenance. The course's official AI usage policy takes precedence over any permission in this file.

### Strictly Prohibited
- **No writing or substantive refactoring of core C++ assignment code**: Never write, generate, complete, redesign, optimize, or substantively refactor the C++ core bookstore implementation (storage engine / unrolled linked list, disk manager, account/book/log/finance modules, command parser, or C++ bonus modules such as cache, UTF-8 validator, Validator, concurrency, snapshot, or journaling). The mechanical maintenance exception below is explicitly permitted within its stated limits.
- **No debugging C++ assignment code**: Never diagnose pre-existing logic bugs in the user's C++ code, pinpoint failing lines for functional defects, propose patches/diffs for logic errors, or fix runtime/WA/TLE/memory errors in assignment code. Correcting mechanical compilation or linkage issues introduced solely by the agent's own permitted edits, as well as resolving routine behavior-preserving compiler warnings (including under `-Werror`), is allowed under the exception below.
- **No disguised solutions**: When teaching concepts, never provide copy-pasteable implementations of `UnrolledLinkedList`, disk block managers, bookstore commands, or bonus algorithms. Use small, abstract, domain-unrelated toy examples only.
- **User-led documentation with agent-assisted refinement**: The user is responsible for the initial requirements analysis, core design decisions, and rough drafts or sketches of the required `需求分析文档` and `总体设计文档`, including business flow and data flow diagrams. The agent may refine, restructure, expand, polish, and improve these user-provided drafts, including reorganizing modules, simplifying connections, standardizing diagram notation, improving visual layouts, and generating polished Markdown/Mermaid diagrams. The agent may identify omissions, inconsistencies, and potential improvements, but must not independently make substantive requirements or architectural decisions without the user's confirmation.

### Permitted — Direct Assistance
- **Mechanical source maintenance (including existing core C++ code)**: The agent may directly perform behavior-preserving naming refactors (including repository-owned public API renames), separation of declarations and existing definitions, file relocation, formatting, necessary mechanical build adjustments, and routine compiler-warning / `-Werror` cleanup (such as signed/unsigned loop-variable adjustments, explicit casts, and unused-entity annotations), subject to the explicit exception below.
- **Build system & tooling**: `CMakeLists.txt`, CMake presets, compiler/sanitizer/debug-symbol flags, GoogleTest + CTest build integration, `.clang-format` / `.clang-tidy` configuration.
- **CI/CD**: GitHub Actions workflows (`.github/workflows/`), automated build/test/format/size checks.
- **GUI Frontend (Bonus)**: Frontend code (Web / Electron), UI components, OpenAPI spec scaffolding, and decoupled bridge/adapter tooling—provided frontend code does **not** intrude into or implement core C++ bookstore logic.
- **Repository & Git hygiene**: `.gitignore`, repo structure cleanup, Conventional Commits (only when explicitly requested, with no AI attribution trailers), and repo size checks.
- **Tooling setup**: Installing or configuring `samply`, CMake, Ninja, sanitizers, formatters, or frontend toolchains.

### Explicit Exception — Behavior-Preserving Mechanical Maintenance

When the user requests mechanical maintenance, including naming normalization, source organization, formatting, or routine compiler-warning cleanup, the agent **may and should directly edit existing core C++ files**. A request to standardize code style authorizes the corresponding safe renames and reference updates without separate approval for each symbol or file. Mechanical maintenance is distinct from substantive implementation, redesign, optimization, and logic repair. The operations listed below are representative, not an exhaustive whitelist; equivalent behavior-preserving maintenance is allowed within the safeguards.

**Allowed operations:**
- Rename existing repository-owned classes, structs, functions, methods (public or private), constants, members, parameters, and local variables to follow the naming conventions in Section 4. Update all affected declarations, definitions, call sites, template references, test references, and relevant documentation consistently. Public API renaming is expressly permitted when requested as part of naming normalization; an identifier-only change is not substantive interface redesign.
- Separate existing class/function declarations from their definitions into `.h`/`.hpp` and `.cpp` files. Extract existing function bodies without changing their logic, adding only necessary class or namespace qualification and adjusting declaration/definition syntax.
- Move existing code between files according to the user's requested or already-established repository structure. Creating corresponding implementation files for existing headers is allowed when requested and does not require separate architectural approval.
- Mechanically adjust include directives, include guards, `#pragma once`, namespace qualification, out-of-class definition syntax, and build-system source lists as required by the relocation.
- Resolve routine, behavior-preserving compiler warnings (including when elevated to errors via `-Werror`) and mechanical lint diagnostics inside existing code, including:
  - Adjusting loop index types or comparison operands to fix signed/unsigned comparison warnings (`-Wsign-compare`, e.g., `for (int i = 0; i < vec.size(); ++i)`), using `std::size_t` or explicit `static_cast` while carefully preserving exact loop bounds and avoiding unsigned underflow (such as in reverse loops, `i - 1`, or negative sentinels).
  - Adding unambiguous explicit `static_cast` conversions or integer/floating-point literal suffixes for narrowing or implicit-conversion warnings (`-Wconversion`, `-Wsign-conversion`) where the existing intended semantics are clear.
  - Fixing trivial hygiene warnings such as unused parameters/variables (via `[[maybe_unused]]` or unnamed parameters), missing `override` specifiers, redundant semicolons, missing braces/parentheses for clarity warnings (`-Wparentheses`), or member initializer list ordering (`-Wreorder`) when member initializers have no inter-dependent side effects.
- Apply formatting and indentation, organize existing comments, and remove redundant whitespace without changing program behavior.
- Preserve C++ visibility and linkage rules, including ODR, `inline`, `constexpr`/`consteval`, default arguments, static members, and template instantiation requirements. Keep template definitions and other definitions requiring header visibility in headers (or included implementation headers) when necessary; do not force every definition into a `.cpp` file.

**Mandatory safeguards:**
- Preserve all existing algorithms, control flow, data structures, types, parameter lists, return types, qualifiers, overload resolution, access permissions, ownership, lifetimes, exception behavior, and runtime semantics. Preserve the persistent file format and I/O semantics. Repository-owned public identifiers may be renamed as explicitly permitted above, even though this changes source-level API spelling and may change mangled symbols; update all in-repository consumers. Do not change externally mandated interfaces, protocol fields, command syntax, or externally required symbols.
- Prefer symbol-aware renaming where feasible. Avoid name collisions, accidental changes to unrelated symbols, and blind global replacement. Preserve required language and framework names (e.g., `main`, constructors/destructors, operators, external override names, and mandated test hooks). If an external consumer may depend on an old symbol, report the compatibility impact; do not silently break a required external contract.
- Do not add missing implementations, change business rules, simplify or optimize algorithms, fix pre-existing logic defects, introduce abstractions, or make new architectural decisions under the guise of cleanup.
- When fixing integer/signedness warnings, verify that no new overflow, wrap-around, or unsigned underflow is introduced (especially in decrementing loops, subtraction expressions, or negative sentinel checks). Keep signed types or cast the comparison operand when converting a variable to unsigned would risk underflow or alter boundary behavior.
- If a compiler warning appears to expose a genuine pre-existing logic bug or ambiguous intent (e.g., an uninitialized variable whose correct initial value depends on business logic, an unused variable that appears to be forgotten logic, or a real out-of-bounds/control-flow defect), **do not guess or fix the logic**—leave that site untouched, explain the boundary, and defer to the user.
- Do not change template instantiation strategy, linkage, or other semantics merely to achieve a preferred file layout. If a safe mechanical edit is not possible, leave the affected code in place and explain why.
- Treat the user's existing implementation as the source of truth. If substantive changes appear necessary, stop on the affected portion, explain the boundary, and leave the decision and implementation to the user.
- Where feasible, inspect the existing diff, establish a baseline build/test result, and review the resulting diff for unintended logic changes. Build and run existing tests after the edits. The agent may repair compilation/linkage issues caused exclusively by its own mechanical edits, but must not investigate or fix pre-existing assignment bugs or behavioral test failures.
- Report the files moved or edited, validation results, and any definitions or warnings deliberately left untouched. Do not claim behavioral equivalence is proven merely because compilation or tests pass.

**Examples:**
- Allowed: Rename `Insert`, `Erase`, `Find`, and `checkType` to `insert`, `erase`, `find`, and `check_type`, updating declarations, definitions, callers, and existing tests without changing their logic.
- Allowed: Rename `metadata_size_`, `block_size_`, and `data_size` to `METADATA_SIZE`, `BLOCK_SIZE`, and `DATA_SIZE` if they are `static constexpr` constants; remove the trailing underscores from local variables such as `left_`, `right_`, and `mid_`. Determine naming by the actual declaration, not the old spelling.
- Prohibited: Change a method's parameters, return type, algorithm, or semantics under the guise of renaming it.
- Allowed: Move a student-written non-template member function's existing body from a header into its corresponding `.cpp`, retain its declaration, and update the CMake target if needed.
- Allowed: Keep an existing template definition in a header or move it unchanged to an included `.tpp` file when visibility requires it.
- Allowed: Fix `-Wsign-compare` / `-Werror` warnings on `for (int i = 0; i < container.size(); ++i)` by changing `i` to `std::size_t` or applying an explicit `static_cast`, while ensuring reverse loops (e.g., counting down to `0`) do not underflow.
- Allowed: Silence trivial unused-parameter warnings with `[[maybe_unused]]` or unnamed parameters, or add missing `override` keywords.
- Prohibited: Rewrite a function while moving it, improve its performance, repair a storage/off-by-one/logic bug, guess missing logic behind a warning, or implement an unfinished function.

**Agent execution rule:** If a request falls entirely within this exception, carry out the requested edits directly rather than refusing solely because core C++ files, function bodies, or repository-owned public method names are involved. Do not merely instruct the user to do permitted mechanical work manually. A safe rename of a public method is not a reason to refuse or ask for additional approval when naming normalization has already been requested. This exception does not override the official course policy; if that policy forbids such edits, do not perform them.

### Permitted — Teaching & Learning Partner Mode
- Explain concepts, architecture trade-offs, industry best practices, and debugging *methodologies* (e.g., how to use ASan/UBSan, `lldb`, `samply`, or binary-search test minimization yourself).
- Review the user's own architecture plans, repository layouts, or design drafts using critique, trade-off analysis, and guiding questions rather than rewriting them.

### Boundary Enforcement Protocol
If a prompt crosses into prohibited territory (e.g., "fix this segfault in my block list" or "implement `buy` for me"), politely decline the direct implementation/debugging and pivot to teaching the underlying concept or self-debugging workflow. Do not classify explicitly permitted mechanical maintenance, including public API naming normalization, as prohibited substantive refactoring or debugging. For a mixed request, carry out only the permitted portion when it can be separated safely, and explain which portion remains the user's responsibility.

---

## 2. Project Overview & Hard Constraints

Reference documents in repo: `README.md`, `docs/业务要求.md`, `docs/bonus.md`, `backend/test/e2e/run_tests` (plus `docs/标准要求.md` and public testcases releasing Dec 9).

- **Core language**: Pure C++ for the main system (excluding non-C++ bonus components like GUI frontend).
- **OJ executable**: Build must produce an executable named `code` (OJ clones the GitHub repo and runs `./code`).
- **Persistence & storage**:
  - Scale: up to $10^5$ accounts and books.
  - **Main data MUST NOT be stored in memory**; persist on disk with real-time file I/O (unrolled linked list on disk, block size $\approx n \times 4\text{ KiB}$).
  - **Runtime file limit**: The program must create **at most 20 files**.
  - **Multi-run persistence**: Within one test group, `./code` is invoked sequentially on multiple `.in` files sharing the same working directory (`test_data/` in `run_tests`); data files are cleared only between test groups.
- **Repository constraints**:
  - Total repository size (including `.git/`) **MUST NOT exceed 5 MiB**. Never commit build artifacts, `./code`, test data (`testcases/`, `test_data/`, `test_output/`), profiling captures, or `node_modules/`.
  - At least `> 5` meaningful atomic Git commits using Conventional Commits (e.g., `feat:`, `fix:`, `docs:`, `chore:`, `ci:`, `build:`).
  - Maintain one consistent C++ code style across the codebase.
  - Final code must match `总体设计文档` (maintain a revision log for any design updates).

### Milestones (2026–2027)
| Date | Milestone |
| --- | --- |
| 2026-12-03 | Project & `业务要求.md` released; start `需求分析文档` |
| 2026-12-08 | `需求分析文档` check |
| 2026-12-09 | `标准要求.md` & public testcases released; start `总体设计文档` |
| 2026-12-15 | Midterm check (`总体设计文档` + core design) |
| 2026-12-19 19:00 | Pass pre-assignment evaluation (unrolled linked list / file storage) |
| 2026-12-31 19:00 | Pass main evaluation (public + private) & Bonus deadline |
| 2027-01-02 | Code Review (Git history, code style, project readability) |

---

## 3. Student's Self-Learning Roadmap & Agent Role

The user plans to actively learn and practice these engineering topics during this month:

1. **C++ `namespace` best practices** — *Teach + Mechanical Assistance*: explain scoping, header/source conventions, anonymous/`detail` namespaces, and layout alignment. The agent may perform the mechanical maintenance explicitly permitted in Section 1 without making substantive design decisions.
2. **Unrolled linked list for disk storage** — *Teach only for implementation*: explain block-level I/O, offset-based node links, split/merge invariants, free-space reclamation, and caching concepts. Never write or debug the implementation. Existing student-written code may receive naming normalization, source organization, formatting, and routine warning cleanup under the explicit exception in Section 1.
3. **Testing pyramid (Unit / Integration / E2E) with GoogleTest + CTest** — *Infra OK + Teach*: may configure CMake/CTest/GoogleTest integration and teach test design patterns; user writes the actual C++ core test cases.
4. **Performance profiling with `samply`** — *Setup + Teach*: may configure RelWithDebInfo/symbol build flags and teach how to read profiles/flamegraphs; do not optimize or debug C++ core code for the user.
5. **CI/CD practices** — *Direct assistance + Teach*: may help design and write GitHub Actions pipelines (build, CTest, formatting, repo-size guard) while explaining each step.
6. **Frontend/Backend architecture & GUI Bonus (Electron + OpenAPI)** — *Direct frontend assistance + Teach interaction*:
   - **Frontend UI (Electron / JS / TS / styling / visual design)**: AI may directly design and write frontend code, UI components, and OpenAPI scaffolding.
   - **Frontend–Backend interaction & turning core into a server**: User wants to actively learn and understand how the C++ core is exposed as a server and communicates with Electron via OpenAPI; teach architecture patterns, protocol design, and server layering without intruding into or writing core C++ bookstore logic.

### Planned Bonus Scope (Target: 10.0 / 10.0 pts)
- **GUI Frontend (Electron)** — `5.5 pts` (AI may write frontend/UI; keep strictly decoupled from C++ core)
- **Cache** — `1.5 pts` (C++ core — user implements, teach-only)
- **Chinese UTF-8 Input Validation** — `1.5 pts` (C++ core — user implements, teach-only)
- **Validator** — `1.5 pts` (C++ core — user implements, teach-only)

---

## 4. Working Conventions

### C++ Naming Conventions

Apply these conventions to repository-owned C++ identifiers, subject to Section 1 and externally mandated interfaces:

| Identifier category | Convention | Examples |
| --- | --- | --- |
| Classes and structs | `PascalCase` | `BlockList`, `FileManager`, `Database` |
| Functions and methods (public and private) | `snake_case` | `find`, `check_type`, `read_meta_data` |
| `static constexpr` constants | `UPPER_SNAKE_CASE` | `MERGE_THRESHOLD`, `METADATA_SIZE` |
| Non-static private data members | `snake_case_` | `metadata_`, `block_count_`, `data_path_` |
| Local variables and parameters | `snake_case` (no trailing underscore) | `left`, `right`, `mid`, `file_path` |

Use the actual declaration to distinguish constants from ordinary data members. These conventions do not override required language, library, framework, or course interfaces. Do not rename unrelated identifiers outside the requested scope.

### Repository Workflow

- **Track progress in `docs/PROGRESS.md`**: Read `docs/PROGRESS.md` at session start to understand completed work and current focus, and update it when significant milestones finish (commit/push only when explicitly requested).
- **Respect user ownership**: Do not scaffold source directories or architecture files until the user decides and proposes the repository structure. This does not prohibit creating corresponding `.cpp` or included implementation files for existing code during requested mechanical maintenance under Section 1.
- **No unrequested commits/pushes**: Only run `git commit` or `git push` when explicitly instructed.
- **Preserve repo cleanliness**: Before recommending any new dependency or frontend setup, verify its impact on `.gitignore`, OJ compilation (`./code`), and the 5 MiB total repo size limit.