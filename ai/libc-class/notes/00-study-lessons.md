# 00 — Design study: libc++ and glibc lessons for an iwant "super libc"

> **Campaign:** iwant super-libc (2027-01-01, R1 study).
> **Scope:** design study only. This file writes nothing under `src/` or `doc/`; it is input to
> `doc/libc-class/01-super-libc-architecture.md`, `ai/libc-class/PROGRESS.md`, and rounds R1–R10.
> **Snapshot:** 2027-01-01 ~19:15 +08:00. The worktree is being edited concurrently (R1/R2 work is
> in progress), so worktree-specific observations are labelled **[snapshot]**; committed HEAD at
> the time of writing was `2cab0347`.
> **Evidence labels:** **[fact]** = read from a local file or verified by a command in this session;
> **[web]** = external source cited with a link; **[assumption]** = a design choice or unverified
> inference; **(needs measurement)** = not yet proven by a run.

---

## 0. Executive summary

1. **libc++ and glibc give complementary rules.** libc++ is a *C++ standard library* whose public
   contract is the standard plus a documented ABI/hardening policy; glibc is a *C ABI / system
   runtime* whose contract is ISO C + POSIX + historical compatibility, with symbol versioning and
   an ABI-checking test suite. iwant's `src/libc` sits between them: it wraps C ABI functions
   (`C<name>::<name>_c`) and adds a **typed, interpretable call layer** (`ClibcRegistry`). Therefore
   the design must maintain **two explicitly different contracts**: the C ABI wrapper contract and
   the interpretation-level contract.
2. **The biggest correctness risk is not missing coverage; it is silent semantic drift.** Today
   there are two parallel value models (`Cexpr_value` and `LibcValue`) with hand-written conversion
   tables (`src/libc/libc.cpp:8-36`), and handles are flattened to integers when crossing the
   expression boundary (`src/libc/libc.cpp:32`). Generated bindings for 339 C names would multiply
   that drift. **Unify or mechanically lock the value model in R2/R3 before generating thunks.**
3. **Exact measured coverage (details in §4):** 7 wrapper packages expose **281 alias entries**
   (270 callable entries, **269 distinct callable aliases**, 11 non-callable master/utility
   entries), **343 static `*_c` methods** that map to **339 distinct C function names** (269 callable
   aliases + 70 math `f`/`l` method variants; `abs_c` has 4 overloads on the math `Cabs`).
   The current registry has **5 native signatures** (`strlen`, `memcpy`, `printf`, two `abs`).
   The existing docs say "275 callable aliases" and "61 math callable classes"; both are off by
   the five non-libc math utilities / one class respectively — correct them in R1/R9.
4. **The "math global loader" was the right R1 catch, and it needed a loader on `Cmath`, not just a
   call site.** **[snapshot]** `Cmath` now has `add_global_objects()` delegating to
   `math_add_objects`, and the R2 suite checks a 64-object idempotent load
   (`src/math/_math.cpp:10-13`, `src/global/g_code_func.i:83`,
   `ai/libc-class/validation/libc_suite.cpp:278-284`). The loader intentionally covers 64 of 67
   math classes (excludes `Cmath` itself, which the global loader adds separately, and `Crsa`/`Csum`).
5. **Wrapper audit items are real, not cosmetic.** R1 already fixed `Cabs` floating-point
   truncation (`src/math/abs.cpp:22-41`). **[snapshot]** 65 `src/math/*.cpp` files do not include
   `<cmath>`/`<math.h>` and the new Linux gate currently compensates with `-include math.h`
   (`ai/libc-class/validation/libc_check.py:70`); a full framework build hides this because
   `all/all_h_include.h` pulls the header in. Fix the package includes rather than carrying the
   workaround. Also: `Cmath` has no `my_init` (`src/math/_math.cpp:4-8`), so it is invisible to
   `alias_inventory.py`; `sha.h` relies on `uint8`/`uint64` typedefs from elsewhere
   (`src/math/sha.h:19-29`).
6. **A world-class super libc is a layered product, not a bigger switch statement.** The design in
   §2 has six layers: wrappers (C ABI) → shared values/handles → signature registry → formatting,
   scanning and resource operations → scanner/expression/script interpreter + policy → CLI/tests.
   The interpretation layer must never pretend to be C ABI: raw pointers become handles/offsets,
   `va_list` becomes a typed format engine, `%n` is rejected, callbacks are described/unsupported,
   and every C-level failure is distinguished from a protocol/validation failure.
7. **Hardening should be tiered the way libc++ does it** (none / fast / extensive / debug, with
   ABI-neutral checks and death tests), and **conformance should be differential the way glibc
   tests it** (same-platform native comparison + ABI/count checks), with fuzz/ASan/UBSan/debug
   gates added in R8.
8. **Proposed target:** 100% of the 339 distinct C names `describe`-able; 100% of the 270 callable
   alias entries resolvable; **≥ 220 signatures callable (policy-permitting)** and **≥ 170
   executable with the default safe policy** by R8 (the remainder — process control, callbacks,
   unsafe legacy, struct-tm/wide adapters — are explicitly policy-gated or describe-only); ≥ 2,000
   format differential cases and ≥ 1,000 scan differential cases in R4; plus the 10-round
   acceptance gates in §3. Optional post-campaign growth: `locale.h` (6) and `inttypes.h` (7) add
   ~13 aliases.

---

## 1. Lessons from libc++ and glibc mapped to iwant

### 1.1 libc++ (LLVM)

Primary sources: [libc++ documentation](https://libcxx.llvm.org/),
[Hardening Modes](https://libcxx.llvm.org/Hardening.html),
[ABI Guarantees](https://libcxx.llvm.org/ABIGuarantees.html),
[ABI stability](https://libcxx.llvm.org/DesignDocs/ABIVersioning.html),
[Testing libc++](https://libcxx.llvm.org/TestingLibcxx.html).

| # | libc++ principle (evidence) | What iwant should copy | What iwant should *not* copy blindly |
| --- | --- | --- | --- |
| L1 | **Correctness as defined by the standard; fast execution; minimal memory; fast compile; ABI compatibility for low-level features; extensive unit tests** ([index](https://libcxx.llvm.org/)). | Treat "matches native libc for the same inputs/errno" as the primary acceptance test. Keep the registry/thunk layer small and table-driven (no heavy templates, no RTTI) so compile time and memory stay bounded. | libc++ is a full C++ standard library; iwant libc is a call layer. Do not re-implement glibc algorithms (dtoa, locale, malloc) just to be "pure". |
| L2 | **Hardening is tiered**: none / fast / extensive / debug, each enabling a set of assertion categories; production modes trap, debug logs; hardening is ABI-neutral; per-TU overrides risk ODR; ABI tags encode the mode ([Hardening](https://libcxx.llvm.org/Hardening.html)). | Define explicit iwant tiers: **none** (wrappers as-is) → **fast** (registry validation, bounds, handle type checks, output caps) → **extensive** (non-null, overlap, domain checks) → **debug** (assertions + `_GLIBCXX_DEBUG` + ASan/UBSan). Make the mode a build/test configuration, not a semantic fork; test expected assertion/error failures. | Don't make production depend on `assert()` being present; don't change behavior based on include order or per-TU macros. |
| L3 | **ABI flags are opt-in and documented** (`_LIBCPP_ABI_*`), layout and meaning changes are flagged; back-compat is the default; forward-compat is explicitly *not* guaranteed; inline namespace `__1` keeps symbols stable ([ABI Guarantees](https://libcxx.llvm.org/ABIGuarantees.html)). | For iwant: append enum values/fields (as R2 does: `cexpr_uint`, `cexpr_bytes`, `libc_bool`, `libc_handle` were appended), keep old factory functions, version matrices/registries, and treat any existing aggregate initializer/`LibcThunk` signature change as a deliberate, documented break. | iwant is a source-level C++ codebase, not a shipped binary ABI; do not impose a binary-ABI burden, but **do** enforce source compatibility and one full-rebuild policy for value-layout changes. |
| L4 | **ABI versioning** (`LIBCXX_ABI_VERSION` 1 stable, 2 unstable) allows breaking improvements without breaking old users ([ABIVersioning](https://libcxx.llvm.org/DesignDocs/ABIVersioning.html)). | Keep `libc` data version fields (`version: 1` in `libc_aliases.json`, `libc_coverage.json`, matrices) and record breaking schema changes explicitly in `PROGRESS.md`/audit docs. | Don't silently change meanings of existing numeric status codes (`0`, `-1`, `-2`) that tests and callers already use. |
| L5 | **Extensive LIT tests**: `.pass`, `.compile.pass`, `.compile.fail`, `.verify`, `.link.*`, `.bench`, per-test temp dir, `FILE_DEPENDENCIES`, optional Python deps, test macros, death tests for hardening assertions; benchmarks are dry-run in CI and compared out-of-band ([Testing](https://libcxx.llvm.org/TestingLibcxx.html)). | Keep the lightweight C++ harness + Python driver style already used in this repo, but structure cases as named PASS/FAIL checks with categories: conformance/differential, boundary, error paths, death tests (expected `-1/-3`), fuzz seeds, benchmarks. Add deterministic snapshots for `describe/list` JSON. | Don't copy LIT's heavy config machinery; don't make tests depend on host paths or live network; don't rely on diagnostics text unless it is part of the contract. |
| L6 | **Implementation-defined behavior is documented**, and unspecified behavior is treated carefully (e.g., randomization in debug tooling). | Add explicit "interpretation-level strictness" documentation: which C behaviors iwant rejects (mixed positional formats, `%n`, negative `char` to `ctype`, overlapping `memcpy`) and which it preserves. | Don't claim conformance for implementation-defined or UB cases; mark them "platform/libc dependent". |
| L7 | **Modular headers / ownership boundaries** (`<span>`, containers, etc.) make costs and responsibilities visible. | Keep layers physically separate (`libc_registry.h`, `libc_handles.h`, future `libc_format.h`, `libc_scan.h`, `libc_scan_text.h`/`libc_interp.h`) and use one-way dependencies: interpretation → engines → registry → wrappers; wrappers must never include `src/libc`. | Don't let `object_expr` depend on `libc`; the shared value type must live in a neutral/object header if it is truly shared. |

**Key libc++ takeaway for iwant:** the most valuable transferable idea is *the test and hardening
discipline around a documented ABI*, not the container implementations. Two concrete practices:
(a) every hardening check must have a death/failure test; (b) any layout/meaning change must be
listed and either kept opt-in or accepted as a version bump.

### 1.2 GNU libc (glibc)

Primary sources: [GNU C Library](https://www.gnu.org/software/libc/),
[glibc wiki: Project Goals](https://sourceware.org/glibc/wiki/HomePage),
[glibc testsuite](https://sourceware.org/glibc/wiki/Testing/Testsuite),
[glibc 2.44 announcement](https://sourceware.org/pipermail/libc-alpha/2026-July/179183.html),
[glibc 2.44 release highlights (distro patch)](https://lore.kernel.org/openembedded-core/9881925e3270e249e1cdc9b8a80110530882ddb7.camel@linuxfoundation.org/T/),
[CORE-MATH](https://core-math.gitlabpages.inria.fr/),
[printf(3)](https://man7.org/linux/man-pages/man3/printf.3.html),
[scanf(3)](https://man7.org/linux/man-pages/man3/scanf.3.html),
[setlocale(3)](https://man7.org/linux/man-pages/man3/setlocale.3.html),
plus the local knowledge base [`ai/kb/39-glibc-kb.md`](../../kb/39-glibc-kb.md).
> Link fetches to `gnu.org`/`sourceware.org` timed out in this environment; the glibc home/wiki/2.44
> claims below rely on search-result snippets and on the local 2.44 source analysis in `39-glibc-kb.md`.
> The man pages and CORE-MATH page were fetched directly.

| # | glibc principle (evidence) | What iwant should copy | What iwant should *not* copy / needs care |
| --- | --- | --- | --- |
| G1 | **"backwards compatible, portable, and high performance ISO C library"**, following ISO C, POSIX, BSD, OS-specific APIs; internationalized ([libc home](https://www.gnu.org/software/libc/)). Project goals: portable/high-performance, standards-following, one of the most complete i18n interfaces, compatibility modes for Unix variants ([wiki](https://sourceware.org/glibc/wiki/HomePage)). | Define the *scope* explicitly: ISO C17 + selected C23/POSIX/glibc extras, **not** the Linux syscall surface. Panic-free, portable wrappers; document platform divergence (UCRT vs glibc) instead of pretending identical behavior. | Don't claim POSIX/BSD completeness where packages are missing (`locale`, `signal`, `setjmp`, `fenv`, `complex`, `threads`, `uchar` are still absent). Don't expand to raw syscalls. |
| G2 | **Backward compatibility is enforced mechanically**: ELF symbol versioning (`versioned_symbol`, `@@GLIBC_2.x`), compat symbols, and an ABI check comparing symbol names/versions/sizes against `*.abilist` (`make check-abi`, part of `make check`) ([testsuite](https://sourceware.org/glibc/wiki/Testing/Testsuite), [`include/shlib-compat.h` mirror](https://gitweb.gentoo.org/fork/glibc.git/diff/include/shlib-compat.h?h=gentoo/2.40&id=0923f74adaa2827264a0d7cbe51ba287fc0f0c16&id2=6d8fcee694b9581630a7f27fcbf0009fc44d7baa)). | Emulate with *data snapshots and count gates*: generated `libc_signature_matrix.json`, `libc_aliases.json`, coverage JSON, loader counts (`cstdio 89`, `math 64`, ...), `describe` JSON golden. Any change to counts/signatures must show up in a diff gate rather than silently drift. | ELF symbol versioning has no direct iwant analogue; a versioned catalog + count snapshot is the practical equivalent. |
| G3 | **Public headers are macros/inline + weak aliases + `sysdeps` overrides**, and the same name can have several implementations/versions; `ctype` macros expand to table lookups; `time/clock.c` is only an ENOSYS stub while Linux uses `sysdeps/.../clock.c` (`39-glibc-kb.md:9-20`). | Treat each wrapper as a **thin adapter to the system implementation**, and keep one canonical metadata source (`my_init` `name/alias` + static `_c` methods) rather than extrapolating from file names. This is exactly why `Cfabs` lives in `fabs_.cpp`, `Cdiv_c` is not `Cdiv`, and `_Exit` keeps its name (`doc/cstdio-class/02-libc-classization-plan.md:72-81`). | Don't infer semantics from a function's file name or from one `.c` file; and don't expose macro-only differences (e.g., `getc` macro, `ctype` table macro) as separate runtime semantics. |
| G4 | **Object-like resources, not scattered functions**: `FILE` has a jump table, buffers, flags, locks, wide-orientation, and a global link list; `malloc` has tcache/arenas/mmap thresholds; locale is per-category data; errno is thread-local (`39-glibc-kb.md:22-61, 94-107`). | Model resources as first-class state: **handles with kind, ownership, lifetime**, a handle table per `Clibc`/interpreter session; policy checks for modes/paths; leak reporting. Model time/locale/errno as explicit result/session context, not hidden globals. | Do not expose raw `FILE*`, `malloc` pointers, `struct tm*` or addresses to the interpretation layer. Do not silently copy libc's global-static behaviors (`ctime/asctime/localtime` static buffers, `strtok`, `rand`) without a statefulness flag. |
| G5 | **The edges are specified and heavily tested**: `strtol` base/endptr/ERANGE/`EINVAL`; `strtod` correct rounding and `ERANGE`; `printf` flags/width/precision/length/positional/`%n`/locale grouping ([printf(3)](https://man7.org/linux/man-pages/man3/printf.3.html)); `scanf` assignment count vs `EOF`, suppression, scansets, width ([scanf(3)](https://man7.org/linux/man-pages/man3/scanf.3.html)); `qsort` merge/indirect/heapsort fallback; `fread` short reads, `fwrite` partial writes; `mktime` normalization; `strftime` 0 ambiguity (`39-glibc-kb.md:37-116`). | Copy the *edge-case checklist* into every diff test: base 0/2/36/37, overflow/underflow, `endptr` at start/end, empty input, EOF, `0` width/precision, `*` negative, missing args, embedded NUL, locale-specific decimal point/grouping, wide/narrow mismatch, short write/read. | Don't paper over edges in the wrapper (e.g., don't "fix" `errno`, don't convert `EOF` to 0, don't make `strerror` allocate differently than the wrapper promise). |
| G6 | **CORE-MATH direction: correctly rounded functions across rounding modes**; 9 binary64 functions integrated into glibc 2.44 (`acosh`, `asinh`, `atanh`, `cosh`, `erf`, `erfc`, `lgamma`, `tanh`, `tgamma`) and many binary32 functions since 2.42 ([CORE-MATH](https://core-math.gitlabpages.inria.fr/)). | For `math`: treat the wrapper as authoritative platform math; add **math differential tests** (finite special values, signed zero, NaN/Inf, hard-to-round cases) against native `libm` on the same platform; record that exact bit results are platform/libm-version dependent. | Do not port CORE-MATH algorithms; iwant wrappers call system libc. Hard-coded bit-exact expectations across platforms are a trap; compare same-platform and use tolerance/ULP only where documented. |
| G7 | **Release engineering has visible hooks**: glibc 2.44 adds system-wide tunables (`/etc/tunables.conf` + `ldconfig`), the `glibc.elf.thp` tunable, malloc THP page-size cap, and more correctly rounded math ([2.44 highlights](https://lore.kernel.org/openembedded-core/9881925e3270e249e1cdc9b8a80110530882ddb7.camel@linuxfoundation.org/T/), [announcement](https://sourceware.org/pipermail/libc-alpha/2026-July/179183.html)). | Mirror the *idea* of tunables with `LibcPolicy`/limits and environment-independent defaults; expose limits/budgets in `describe`/`manifest` so behavior is inspectable. | Don't make iwant defaults depend on process environment variables or host tunables; if env affects behavior, surface it as an explicit flag and flag it in tests. |
| G8 | **Tests are a project artifact**: `make check`/`make xcheck`, per-test `.out`, ABI check, and test-design guidance (compare wrapper vs native; boundaries; locale; allocator metadata must not be compared) (`39-glibc-kb.md:158-179`, [testsuite](https://sourceware.org/glibc/wiki/Testing/Testsuite)). | Adopt the comparison rules: same-platform wrapper vs native; compare return value, `errno`, and output bytes; never compare allocator metadata or sort stability; add locale and width variants. | Don't copy GPL test code into the repo (`39-glibc-kb.md:187`); write independent tests and call the system libc. |
| G9 | **Format-string hardening**: `%n` writes through a pointer, and C11's `_s` printf family removed `%n` because format strings may come from untrusted input ([printf(3) BUGS](https://man7.org/linux/man-pages/man3/printf.3.html)). glibc also moves toward `_FORTIFY_SOURCE` by default (patch series, not confirmed as 2.44 behavior) ([patchwork](https://patchwork.ozlabs.org/project/glibc/patch/20261028175613.3779425-13-adhemerval.zanella@linaro.org/)). | Make `%n` a **hard rejection** in the interpretation layer (never write memory; optionally record the count in `outputs` under an explicit policy flag). Add format-string fuzz tests. Default-deny unsafe signatures (`gets`, `tmpnam`, `system`, `popen`). | Don't assume FORTIFY will save a bad wrapper; iwant's safety must come from typed args, handles, and policy, not from compiler macros. |

**Key glibc takeaway:** the *system-level contracts* (errno, EOF, return counts, out-params,
locale, resource lifetimes, compatibility) are the product. iwant's wrappers already preserve much
of this by calling native libc, but the **interpretation layer is a new contract** and needs its
own explicit edge-case matrix rather than inheriting assumptions.

### 1.3 Consolidated mapping (principles → iwant obligations)

| Obligation | Source lesson | Concrete iwant rule | Verified current state |
| --- | --- | --- | --- |
| **API stability** | libc++ ABI guarantees/versioning; glibc symbol versions | Append enum values/fields; keep old factories/status codes; version data; document breaking changes; snapshot counts in `--check` gates. | R2 appended `cexpr_uint/cexpr_bytes`, `libc_bool/libc_handle`; old `harness.cpp` still compiles/passes 6/6 (**[fact]**, verified on Linux 2027-01-01). |
| **Conformance** | libc++ standard correctness; glibc edge semantics | Differential tests against native libc; explicit edge checklist; platform deviations documented. | Only 6 sample checks + 17 parser checks exist at baseline; R2 suite in worktree (~71 literal `check(...)` calls). |
| **Layered architecture** | libc++ modules; glibc headers/overrides; existing iwant plan | One-way layers: wrappers → values/handles → registry → engines → interpreter → CLI. Wrappers never include `libc`. | Baseline had 3 layers; R2 adds handles/registry; engines/scanner/interpreter/CLI still to build. |
| **Resource/handle safety** | glibc `FILE`/`malloc` object model; libc++ ownership | Opaque monotonic handles, ownership/borrow flags, no reuse, close/free consumes, type-checked arguments, leak report, no raw pointers in values. | **[snapshot]** `ClibcHandles` exists (`src/libc/libc_handles.h:21-66`) with file/memory kinds, monotonic IDs, `owned`, `release_all`; not yet wired into thunks or expression handles. |
| **Hardening/assertions** | libc++ hardening modes + death tests | Tiers none/fast/extensive/debug; expected failures tested; `--asan/--debug` gates; no reliance on `assert` for production safety; explicit checks in thunks. | Baseline gate passes; R2 suite builds; ASan/UBSan gate script exists (`libc_check.py`) but full R2 run still in progress (**needs measurement**). |
| **Exhaustive tests/differential/fuzz** | libc++ LIT; glibc testsuite; local KB §7 | Named case corpus per family; same-platform oracle; boundary/error/locale/wchar; fuzz + sanitizers; golden JSON; benchmarks. | 6 + 17 checks verified; no differential matrix yet; R8 adds fuzz/bench. |
| **Codegen** | libc++ fast compile/minimal memory; glibc generated tables | Generate static const signature/thunk tables from inventory + curated metadata; deterministic sort; one freshness gate; no templates/RTTI; measure compile/memory in R8. | Baseline hand-written 5 signatures; `libc_auto.cpp` is a placeholder; generator not yet written. |
| **Locale/errno/UB boundaries** | glibc locale/errno/UB; libc++ implementation-defined docs | Capture errno without conflating it with `status`/`value`; locale-sensitive functions flagged; wide char size differences explicit; no `%n`; reject UB inputs at the interpretation boundary. | Registry clears/captures `errno`; `LibcFlag` includes `locale`, `wide`, `unsafe`, `variadic`; locale/wide paths not yet exercised. |

---

## 2. Proposed "super libc" layered architecture for `src/libc`

### 2.1 Layer map and dependency direction

```
L5  Interface        Clibc actions/CLI (describe/list/resolve/call/format/scan/run/selftest) + JSON/text
L4  Interpretation   ClibcScanner (text)  +  ClibcInterpreter (script VM)  +  LibcPolicy/limits
L3  Engines          ClibcFormat (printf)  +  ClibcScan (scanf)  +  resource operations (stdio/memory)
L2  Registry         ClibcRegistry: alias hash, signatures, params, flags, overload score, describe/resolve
L1  Values/Handles   shared Cexpr_value/LibcValue  +  LibcResult{status,err,value,output,outputs}  +  ClibcHandles
L0  Wrappers         src/{cstdio,cstdlib,ctime,ctype,string,wchar,math} C<name>::<name>_c  (C ABI, unchanged)
```

Rules:
- Dependencies point **down only**: L5 → L4 → L3 → L2 → L1 → L0. `src/libc` may include wrapper
  headers; wrappers must not include `src/libc` (preserve the current one-way direction).
- **L0 is the C ABI contract.** It remains a thin `return <cfunc>(...)` wrapper. Do not add
  interpretation semantics, policy, handles or error translation to `*_c` methods.
- **L1–L5 are the interpretation contract.** Every deviation from C (handles, offsets, rejects,
  capture, policy, limits) is documented and tested here.
- The Object system (`Object::eval_call_expression`) is an *adapter* to L2, not a second registry.
  `Clibc` stays a dispatcher; `Object::add_global_objects` must not become a prerequisite for
  lookup (family order is pointer-based and non-deterministic for catalogs).

Current mapping:
- L0 exists: 7 packages, 281 alias entries / 343 methods (§4).
- L1 existed as two small structs; **[snapshot]** R2 extended both (`src/object/object_expr.h:12-56`,
  `src/libc/libc_registry.h:13-131`) and added `ClibcHandles`.
- L2 exists in a first form (`src/libc/libc_registry.h:144-196`, `src/libc/libc_registry.cpp`);
  generated auto bindings are stubs (`src/libc/libc_auto.cpp`).
- L3, L4, L5 do not exist yet (beyond the sample printf formatter in
  `src/libc/libc_native.cpp:50-136`); they are the R4–R7 deliverables.

### 2.2 Value model

**Goal:** one canonical, explicit, lossless value model for both `Object` expressions and libc
calls, with no silent narrowing and no dual tables that can drift.

Proposed canonical `Cexpr_value` kinds (append-only; current worktree already has the first set):

| Kind | Payload | C mapping | Notes |
| --- | --- | --- | --- |
| `none` / null | — | `NULL` | Only where signature marks nullable; never dereferenced by interpretation. |
| `int` | `long long i` | `int`, `long`, `long long`, `ptrdiff_t` | 64-bit storage; **range-check/cast to the platform C type** declared by the signature (Windows `long` = 32-bit vs Linux LP64 = 64-bit; never store offsets in `long`). |
| `uint` | `unsigned long long u` | `unsigned`, `size_t`, `unsigned long long`, pointers as offsets | `size_t` values must fit; `-1` is not a valid uint. R2 added this. |
| `real` | `long double r` | `float`, `double`, `long double` | Keep `f`/`l` variants in signatures so rounding/width is explicit; `printf` `%Lf` needs long double. |
| `bool` | `bool b` | `_Bool` | Additive R2 kind; numeric promotion for C args. |
| `string` | `std::string s` | `const char*` C string | **C-string semantics**: thunks must pass a NUL-terminated buffer; reject embedded NUL for C-string parameters or document truncation, and prefer `bytes` for length-carrying APIs. |
| `bytes` | `std::vector<unsigned char> bytes` | `void*`/`char*` buffer, `(ptr,len)` | Raw buffer; no NUL assumption. Out/inout results returned as new bytes (or via handle for large/mutable resources). R2 added this. |
| `handle` | integer handle id | `FILE*`, `malloc` block, future `struct tm*`, etc. | **Additive R3 kind** (currently missing from `Cexpr_value`; see gap G-1 below). Handles are opaque, typed by handle kind, and checked at the boundary. |

Design decisions and rationale:
- **Single type vs two mirror types.** R2 currently extends `Cexpr_value` *and* `LibcValue` separately
  and converts in `src/libc/libc.cpp:8-36`. That is acceptable only if the conversion table stays
  exhaustive and parity is tested. Preferred: make `Cexpr_value` canonical (in a neutral
  `object/object_value.h` or in `object_expr.h`) and either `using LibcValue = Cexpr_value;` with
  compatibility constants (`libc_int = cexpr_int`, ...) or a thin wrapper with one conversion
  function. The cost is a small field-name migration (`b` vs `bytes`); the benefit is no drift and
  one `describe()`/`typeName()` implementation. **[assumption]** iwant has no external binary ABI
  consumer for these types, so an internal unification before generated bindings are frozen is the
  right time.
- **Handles must not become ints.** Current worktree `from_libc` maps `libc_handle` to
  `Cexpr_value::makeInt(v.i)` (`src/libc/libc.cpp:32`). An integer can be passed to any numeric
  function or arithmetic; the type tag is lost. Add `cexpr_handle` (append) and have
  `to_libc/from_libc` preserve it; only signatures declaring a handle parameter accept it, and
  policy/ownership checks remain in the handle layer.
- **Out-parameters belong in `outputs`.** `LibcResult` has `outputs` (`src/libc/libc_registry.h:126`);
  `Cexpr_result` does not (`src/object/object_expr.h:60-66`). Add `std::vector<Cexpr_value> outputs`
  to `Cexpr_result` (append), otherwise `strtol` endptr, `modf`/`frexp`, `div`, `localtime` fields,
  `timespec_get`, etc. cannot round-trip through expressions/scripts. A shared result base or one
  converter avoids a third mapping table.
- **Pointers returned as values.** C functions returning pointers (`strchr`, `strstr`, `memchr`,
  `strpbrk`, `strrchr`, `fgets`/`fread` buffers) map to:
  - offsets into the input (`int`, `-1`/`none` for not found), for `strchr`/`strstr`/`memchr`;
  - `bytes` (copied result), for `fread`/`fgets`/`malloc` returns (or handles for large/mutable);
  - never raw addresses. `%p` must not print process addresses; print a handle label or reject.
- **String/NUL boundary.** R2's `thunk_strlen` calls `asString()` and `strlen_c` for both `string`
  and `bytes` (`src/libc/libc_native.cpp:16-25`); its suite expects `strlen` of `{'x','x'}` = 2.
  That is a *byte-length convenience*, not C `strlen` semantics: a `bytes` value with an embedded
  NUL would yield the prefix length under C rules, not `size()`. Decision for R3: either (a) require
  a terminating NUL for C-string functions on `bytes` and return a protocol error otherwise, or
  (b) explicitly document `bytes` → C-string NUL appending/truncation rules per function. Do not
  leave it implicit. For `memcpy`/`memcmp`/`fwrite`, use `bytes` + explicit length (the R2
  `memcpy` bounds check is a good model: `n > dst.size()` → `-1`).
- **Platform widths.** `long`, `size_t`, `off_t`, `time_t`, `wchar_t`, `long double` differ between
  Windows (LLP64 / UCRT) and Linux (LP64 / glibc). The registry's types are 64-bit fixed; thunks
  must cast with range checks and record flags (e.g., `libc_flag_wide`). Tests compare
  same-platform native behavior; cross-platform expectations must be marked.
- **Aggregate initialization compatibility.** Appending fields to `Cexpr_value`/`LibcValue` changes
  layout; any prebuilt object/TU mixing old and new headers is an ODR hazard. Iwant's build is
  source-based, so require a full rebuild after R2/R3 layout changes and document it in `PROGRESS.md`.

### 2.3 Signature and registry

Current shape (worktree, `src/libc/libc_registry.h:144-156`): `alias`, `header`, `package`,
`category`, `summary`, `flags`, `ret_type`, `argc`, `variadic`, `params`, `thunk`. This is close to
the right contract; recommended refinements:

- **Params:** `LibcParam{type, mode, name}` with `mode ∈ {in, out, inout}`; add optional `nullable`
  and `count_from` (for buffer+length pairs) or encode in flags. `char*` vs `void*` vs `bytes`
  distinctions must be visible for overload resolution.
- **Flags = capabilities/risks, not enforcement alone.** R2's `LibcFlag` bitmap
  (`src/libc/libc_registry.h:26-58`: pure, memory, stdio, fs_read, fs_write, process, env, time,
  locale, stateful, unsafe, variadic, out, resource, wide, deprecated, nondeterministic, io) is a
  good start. Policy = `allow_flags & sig.flags == sig.flags` plus **mode-dependent** checks in the
  thunk (e.g., `fopen` with `"w"` requires `fs_write`; `"r"` only `fs_read`). Document that flags
  are a *declared superset*; the thunk must enforce the actual capability.
- **Overload resolution:** deterministic scoring by (exact type match > string→bytes coercion >
  bool→int/numeric promotion), arity, variadic minimum, optional header/package pin. Ties must be
  broken by a stable rule (e.g., package order or signature id), never by registration/pointer
  order. `abs` is the canonical case: int → `cstdlib`, real → `math`
  (`ai/libc-class/validation/libc_suite.cpp:150-170`). Add a test that shuffles/duplicates
  registration and asserts the same resolution.
- **Alias governance:** `abs` appears in `cstdlib` and `math`; `time` also names a domain package
  (`src/time` vs `src/ctime`); `remove` exists in cstdio and file/domain packages. Resolution rules:
  1. exact alias + type/arity score;
  2. optional `header`/`package` pin;
  3. if still ambiguous, return a **resolve error listing candidates** (do not silently pick the
     first); `describe`/`resolve` CLI shows both.
- **Self-description:** `describe(alias[,json])`, `list(package,category,callable_only[,json])`,
  `resolve`; stable machine-readable JSON (sorted by alias then signature id) for snapshot gates.
- **Status and error contract (do not overload result values):**
  - `status == 0`: the C call executed (even if the C return indicates failure, e.g., `fopen` NULL,
    `sscanf` 0/EOF, `strtol` overflow with `ERANGE`); `value` holds the C return, `err` holds errno.
  - `status == -1`: invalid/unknown alias or argument validation/arity/type failure.
  - `status == -2`: unsupported/describe-only capability (callbacks, `va_list` function, wide
    struct adapter not yet implemented).
  - `status == -3`: policy denied.
  - `status == -4`: invalid/stale/closed/wrong-kind handle.
  - `status == -5`: limit exceeded (output/string/bytes/handle/steps).
  - `status == -6`: internal/engine error (allocation, invariant).
  - Keep old `-1` for unknown alias and `-2` for expression unknown-alias compatibility (the
    expression path returns `-2`/`ENOENT` in `src/object/object_expr.cpp:383-386`); document the
    layering so `Clibc` and `Object` statuses are not confused.
- **Identity/versioning:** add a stable `id` (e.g., `package/class/method` or numeric, append-only)
  to each signature for trace/golden output; avoid pointer values in output. Version the catalog
  and matrices.

### 2.4 Wrapper-backed thunks and generated coverage

**Two thunk classes (explicitly distinguished):**

1. **Wrapper-backed (generated) thunks.** For every C symbol represented by a `*_c` method, a
   generated binding declares `LibcSignature` metadata and a small thunk that:
   - validates arg count/types and converts `LibcValue` → C types safely;
   - checks handles (kind, validity) and translates handle IDs ↔ pointers;
   - clears `errno`, calls the wrapper `C<name>::<name>_c` (or a hand-written adapter for
     out-params/pointer-return/format-engine cases), captures `errno`;
   - stores the C return in `result.value` and out-params in `result.outputs`;
   - never exposes addresses, never writes caller memory.
   - Includes method-derived names, not just class aliases: 343 methods → 339 distinct names, of
     which 70 are math `f`/`l` names (`acoshf`, `acoshl`, ...) not present in `libc_aliases.json`.
     The generator must map `C<Name>::<method>_c` → C name (`method` minus `_c`) and merge class
     alias metadata from `my_init`.
2. **Hand-written adapters.** Needed where C ABI is not representable directly:
   - `printf`/`fprintf`/`sprintf`/`snprintf`/`*scanf` → format/scan engines (R4) rather than
     `va_list` calls;
   - pointer-returning string/memory functions → offsets or bytes;
   - `strtol`/`strtod` `endptr` → offsets in `outputs`; `modf`/`frexp`/`remquo`/`div` → `outputs`;
   - `FILE*`/`malloc` acquire/release → `ClibcHandles`;
   - `ctime`/struct `tm` functions → handle or output fields (see §5);
   - `qsort`/`bsearch` callbacks → describe-only/unsupported initially.
   Hand-written adapters are explicitly listed in a manifest and assigned to R3–R5; generated code
   never silently falls back to a stub.

**Generation pipeline (R3):**
- Inputs: `ai/cstdio-class/libc_aliases.json` (or its generator), headers for method lists, and a
  curated `ai/libc-class/catalog.json` (or `.py`) with signature specs: param types/modes/names,
  return type, flags, category, summary, adapter notes. The metadata is hand-curated once; the
  binding skeleton is generated.
- Outputs:
  - `src/libc/libc_auto.cpp` (+ generated header/table) — deterministic, sorted by (package,
    alias, method); generated file marked do-not-edit;
  - `ai/libc-class/libc_signature_matrix.json` and a generated Markdown matrix (counts must match
    the inventory);
  - `ai/libc-class/tools/gen_libc_registry.py --check` freshness gate (fail if generated output is
    stale).
- Constraints: no RTTI/templates in the table; `const char*` literals; one TU per package group if
  compile time grows; no dependence on object addresses; generated table order independent of
  `Object::family`.
- **Test coverage generated too:** for each signature, at least a `describe` check and, where
  applicable, a smoke call; aggregate count check (343 methods / 339 names / 270 callable entries)
  to catch accidental omissions.

**What stays C ABI wrapper (L0):** all `C<name>::<name>_c` methods and their raw pointer/`FILE*`/
`errno` semantics. They are not regenerated, not policy-gated, and not changed for interpretation
needs except genuine bug fixes (e.g., `Cabs` truncation, missing includes).

### 2.5 Resource handles

Current worktree `ClibcHandles` (`src/libc/libc_handles.h:21-66`, `libc_handles.cpp`) provides:
handle kinds (`file`, `memory`), monotonic non-reused IDs, `add_file`, `add_memory`,
`allocate_memory`, `lookup(id, kind)`, `valid`, `close`, `release_all`, `open_count`, `describe`,
ownership, and a destructor releasing owned resources. This matches the glibc object-model lesson
well. Required extensions for R5:

- **Standard streams:** pre-register borrowed handles for `stdin`/`stdout`/`stderr` (owned=false,
  closing denied by policy or allowed only with explicit unsafe flag); document IDs. Prefer
  reserved deterministic IDs (e.g., 1/2/3) over relying on registration order; add `stdin_handle()`
  accessors or named lookup.
- **Handle kind for time/struct resources:** if `localtime`/`gmtime`/`mktime`/`strftime` are made
  callable, add `libc_handle_tm` (owned `struct tm`, fields accessible via `describe`/JSON or an
  `outputs` field map). Alternative: keep those functions describe-only until a time adapter is
  specified; do not expose a raw `struct tm*`.
- **Acquire/release hygiene:** `fopen`/`tmpfile`/`malloc`/`calloc`/`realloc` create handles;
  `fclose`/`free` consume them; double close/free returns `-4`/C failure, never UB; `realloc`
  updates the same handle (or returns a new one and invalidates the old; pick one and test);
  `malloc(0)` behavior follows native (may return non-NULL; returns a handle whose size is 0, or
  C failure; test native first).
- **Bounds:** `fread`/`fwrite`/`fgets`/`memcpy` use explicit sizes; `fread`/`fgets` allocate/copy into
  result `bytes`; never ask the caller for a buffer pointer. For functions whose C signature writes
  to a caller buffer (`sprintf`, `snprintf`, `strfry`, `getcwd` etc.), the interpretation layer
  either returns a new `string`/`bytes` value or exposes an explicit `(handle, offset, length)`
  target; it never takes a raw address.
- **Leaks:** `release_all()` at session/CLI end; `open_count()` and `describe(true)` JSON for leak
  reports; tests must assert both clean close and reported leaks.
- **Ownership crossing API calls:** a handle obtained from one `Clibc`/`ClibcHandles` must not be
  accepted by another session's registry; document and test (`-4`/wrong session).
- **Policy interaction:** `ClibcHandles` itself does not enforce policy; the invoke path checks
  capability flags and mode/path before calling the wrapper. A policy denial must not allocate a
  handle.

Current gaps **[snapshot]**: handles exist and are unit-tested, but no native thunk consumes them
yet; `libc_native.cpp` uses only `strlen/memcpy/printf/abs`; `ClibcContext` has `handles` and
`max_output` only (`src/libc/libc_registry.h:131-140`), no policy/trace/sink yet.

### 2.6 printf engine (`ClibcFormat`)

**Problem:** C `printf` is variadic; the registry has typed runtime values. You cannot build a
`va_list` portably from runtime values. **Strategy:** a hybrid, per-directive engine:

1. **Parse** the format once into an array of directives: literal runs, `%` conversions, flags
   (`# 0 - + ' I`), width (`digits`/`*`/`*m$`), precision (`.` + digits/`*`), length
   (`hh h l ll j z t L`), conversion, positional index (`m$`). Reject malformed/truncated specs
   with a precise error offset.
2. **Resolve** width/precision (`*` consumes an int; negative width = `-` + positive; negative
   precision = omitted), positional arguments (validate no gaps/mixing; if mixed positional and
   sequential argument use, return a protocol error or document a strict subset), and arity
   (too few/extra args).
3. **Format each directive using native `snprintf`** with one typed argument, after removing `*`
   and positional syntax and passing explicit width/precision (or computed `*` args). This keeps
   exact libc semantics for integer/float conversion, rounding, `NaN`/`Inf`, hex floats, locale
   decimal point/grouping (`'`), alternative digits (`I`), and platform formatting, without
   reimplementing dtoa. Use a two-pass length query (`snprintf(NULL,0,...)`) then exact allocation;
   never silently truncate at 512 bytes (current sample `format_printf_sample` uses `char buf[512]`).
4. **Conversions:**
   - `d i o u x X`: cast to the length-modifier C type (matching C varargs promotion rules; range
     checks/warnings where the value is out of range); support `hh/h/l/ll/j/z/t`; no `%n`.
   - `f F e E g G a A`: `double` except `L` → `long double`; preserve `#`/precision.
   - `c`: int → char; `lc` wide via locale conversion; `s`: C string (precision = max bytes;
     embedded NUL truncates like C); `ls`: wide string → multibyte via the current locale, precision
     in bytes with no partial multibyte character (C rule; verify on glibc/UCRT differences).
   - `p`: **never print a raw address**. Either format a handle id/label (`<handle:file:7>`) under
     an explicit policy allowance, or reject `%p` by default; document divergence from C.
   - `n`: **default reject** with a distinct error; never write memory. Optional safe mode: append
     the current output count to `outputs` only if policy allows; clearly not C `%n`.
   - `m`/`#m`: glibc extension (`strerror(errno)`/`strerrorname_np`); support only when the
     platform has it and policy/time/errno context is defined; otherwise reject.
   - `%%`: literal `%`; no argument.
5. **Output/sink semantics:** `ClibcFormat::format(fmt,args) -> string` is pure and side-effect
   free. `sprintf` returns the formatted string (`value`/`output`); `snprintf` also returns the
   would-be length and flags truncation; `printf` writes to a **sink** (captured by default in
   interpretation; optional stdout handle with policy/io); `fprintf` writes to the FILE handle
   (check write errors/short writes; capture `errno`); `dprintf` writes to fd (R5, policy).
   **Decision needed:** the current R2 sample `printf` writes to process stdout via
   `Cfwrite::fwrite_c(..., stdout)` (`src/libc/libc_native.cpp:132`) *and* returns `result.output`.
   That produces real side effects during `eval_call_expression` (tests print `x=42 s=hi`, `7`,
   `hello` interleaved with PASS output). R4 must define: interpretation default = capture only;
   C ABI wrapper `Cprintf::printf_c` still writes to stdout; direct `ClibcRegistry::invoke` can
   opt into `io` side effects via a context/sink flag. Keep a compatibility test for callers that
   relied on the sample behavior, or document the R4 change in `PROGRESS.md`.
6. **Limits/error handling:** `max_output` bytes; reject width/precision/strings that exceed limits
   before allocation; return `-5` on limit; distinguish format error (`-1`) from C output error
   (`status=0`, negative `value`/`err=EIO`, as C does).
7. **Differential tests:** same-platform `snprintf` oracle for supported specs/values; golden
   strings for positional/width/precision/length combos; locale cases in both `C` and one UTF-8
   locale (set/restore in a controlled test); `%n`/`%p`/`m` policy tests; long-output truncation
   and `max_output`; partial multibyte `%ls`; float special values (`-0.0`, `inf`, `nan`, `1e-320`,
   `LDBL_MAX`); integer boundaries (`INT_MIN`, `LLONG_MIN`, `UINT_MAX`); embedded NUL in `%s`
   (C truncates at NUL); missing/extra args; malformed formats. Target ≥2,000 cases in R4.

### 2.7 scanf engine (`ClibcScan`)

**Problem:** C `scanf` writes through pointers and has subtle matching/consumption rules; the
interpretation layer must return values, not write memory.
**Strategy:**
1. Parse the format into directives: whitespace, literal match, `%` conversion with `*`
   suppression, width, length (`hh h l ll j z t L`), positional (`m$`; POSIX/glibc), conversion
   (`d i o u x X a e f g s c [ p n` etc.), and `%m` allocation extension.
2. Input source: for R4, **in-memory input only** (`string`/`bytes`) → implements `sscanf` semantics
   first. `fscanf`/`scanf` over `FILE` handles are harder because C consumes exactly from the stream
   and only `ungetc` can push back one character; do not fake it by reading the whole stream unless
   policy/documentation says so. Options for R5: (a) implement incremental scanning with a
   buffered reader that preserves unconsumed bytes in the handle abstraction (deviates from C's
   underlying `FILE` position), or (b) leave `fscanf` describe-only/unsupported and direct users to
   read with `fgets` then `sscanf` (the man page itself recommends this: "very difficult to use
   correctly ... prefer fgets and sscanf") ([scanf(3)](https://man7.org/linux/man-pages/man3/scanf.3.html)).
   Recommend (b) initially and document.
3. For each directive, match per C rules. Numeric conversions can reuse native `strtol/strtoul/
   strtod` on the bounded input item; scansets/strings must follow width and whitespace rules;
   `%c` does not skip whitespace; `%[` scanset includes `]`/ranges/`^`; `%%` literal; `%n` records
   consumed chars (safe: store in `outputs`, not memory; not counted as assignment); `*` suppresses
   assignment but still consumes/matches.
4. **Results:** `value` = number of assigned items, or `EOF` (-1) exactly per C; `outputs` = assigned
   values in order (including `%n` if we choose to expose it, flagged); `consumed` = bytes consumed
   (useful for recovery; add an explicit field/extension, documented as interpretation-level);
   `status=0` for normal scan results including `0`/`EOF`; protocol error only for malformed format,
   type/arity mismatch, invalid `%m` policy, or limit exceeded. `errno` captured/returned for read
   errors.
5. **Limits:** input size, per-item width, `%m` allocation cap, output count; default-deny `%m`
   unless policy allows (avoid unbounded allocation from input).
6. **Differential tests:** same-platform `sscanf` oracle for assignment count, values, and (where
   feasible) consumed offset; EOF vs matching failure cases; `%d %d` on `"123\n a"` (man page's
   unrecoverable example); width; suppression; scanset; `%c` whitespace; `%n`; negative/overflow
   values; locale decimal point; non-matching literals; trailing input; `%m`; wide conversions
   (defer or test in R5). Target ≥1,000 cases in R4.

### 2.8 Text scanner (`ClibcScanner`)

Purpose: given arbitrary text (source code, a string, a log, a chat message), find references to
libc functions and report metadata; optionally feed the expression/script layer. It is a **read-only
analysis** unless explicitly chained to execution.

- **Alias source:** 339 distinct wrapped C names (269 callable aliases + 70 math `f`/`l` names) plus
  curated extra built-ins/aliases (e.g., `printf` etc. already). Exclude master/utility names
  (`cstdio`, `cstdlib`, `cmath`, `crc`, ...) from "callable" but optionally report them as package
  names (`kind=package`). `alias_inventory.py` is class-alias-based; the scanner catalog must come
  from the registry/method-derived table, not the 270-entry alias list alone (otherwise `acoshf`,
  `acoshl`, etc. are missed).
- **Two modes:**
  - **Identifier mode (default):** tokenize identifiers `[A-Za-z_][A-Za-z0-9_]*`, skip comments
    (`//`, `/* */`) and string/char literals in code mode; exact hash lookup; require identifier
    boundary; check call syntax `alias (` (allow whitespace/comments); optionally report plain
    references too (function pointers). This is O(n), deterministic, and sufficient for C source.
  - **Substring mode (optional):** Aho-Corasick over the same names for raw text where identifiers
    are not separated; still enforce left/right boundaries where appropriate; bound automaton size
    (~339 names, average ~8 chars → small; an ASCII automaton is well under 1 MB; build time
    measured in R8). Use only when explicitly requested (`--substring`) because it increases false
    positives.
- **False-positive traps:** `abs` inside `fabs`/`labs`; `time` inside `timespec_get`/`difftime`;
  `sin` inside `sinh`/`asin`/`sinpi`; `exp` inside `exp2`/`expm1`; `log` inside `log10`; prefix
  matching must not match longer identifiers; comments/strings skipped in code mode; escaped quotes;
  raw strings (C++ `R"(...)"`), preprocessor lines; Unicode identifiers (C allows UCN); macros that
  hide calls (`#define F(x) f(x)`), function pointers, and `getc`/`isalpha` macros cannot be
  resolved statically — document limits.
- **Output:** `{alias, candidate(signature), offset, line, column, header, package, callable,
  kind}`; JSON lines/text; deterministic order by offset; multiple candidates for overloaded
  aliases (e.g., `abs`); include `resolution` only when unambiguous. No execution, no file writes,
  no network.
- **Follow-on:** expression extraction (`parse_call_expression` compatible syntax) and report
  generation; the scanner should not itself invoke. If a "scan and run" workflow is desired, it
  must go through the interpreter's policy and be opt-in.

### 2.9 Expression and script interpreter

- **Expression syntax (extend existing):** `alias '(' [arg (',' arg)*] ')'` with nested calls,
  string/char literals and escapes, comments, grouping, `$1`/`${1}` positional args
  (`ai/object-expression/README.md:26-41`). Extensions needed for the super libc:
  - `uint` literals (e.g., `42u`, `0xffffu`), `bytes` literals (e.g., `b"..."` or `h"00ff"`),
    `null`, and handles only as results of calls (no literal addresses);
  - values from `outputs` accessible in the script (e.g., `strtol("123x", 0, 10)` returns value 123
    and `outputs[0]=3`); either add a `outputs` accessor or bind out params as variable-like
    outputs;
  - numeric/comparison/boolean operators are optional; if added later, keep them side-effect free
    and bounded. The existing boundary (no variables/arithmetic/member access) should remain
    documented until implemented.
- **Script VM (R6):** statements `let x = expr;`, `x = expr;`, `expr;`, `print expr;`; semicolon or
  newline separators; comments; variables hold shared values; calls go through the registry; error
  messages carry line/column/offset; execution trace records `{alias, args, status, err, value,
  outputs, policy}`; deterministic budget. Start with **no arbitrary control flow** (bounded/no
  loops), or add bounded `if`/`while` only with step budgets; no user-defined functions/lambdas
  initially. This matches the architecture doc's "why not a general C interpreter" (`doc/libc-class/01-super-libc-architecture.md:73-80`).
- **Distinguish two "positional" concepts:** `$1` in `Object` expressions is an expression
  placeholder (`ai/object-expression/README.md:37-40`), while `%2$d` in printf is a format-level
  argument selector ([printf(3)](https://man7.org/linux/man-pages/man3/printf.3.html)). Do not
  merge them in the parser or documentation; the format engine owns `n$`.
- **`Object` integration:** keep `Clibc::can_call_expression/invoke_call_expression` as the
  adapter; `Object::eval_call_expression` currently checks self, then family exact alias, then any
  dispatcher (`src/object/object_expr.cpp:322-361`). For large catalogs, call `Clibc` directly
  rather than scanning `family` (which is a `std::list<void*>` and is pointer-ordered). Document
  precedence and keep tests for `root.addMe(&libc)` plus direct `Clibc` calls. `Clibc` is not yet
  in the global loader (`src/libc/libc_g_code_func.i` exists, but `add_objects` does not call
  `libc_add_objects`); adding it in R7 changes global family counts and must be tested/updated in
  docs/snapshots (or leave it explicit-add-only and document).
- **Error/status mapping:** parse error → `-1`/`EINVAL`; unknown alias → `-2`/`ENOENT` (existing
  expression contract); policy → `-3`; handle → `-4`; limit → `-5`. Preserve existing tests
  (`EXPR pass=17 fail=0`) as compatibility tests.

### 2.10 Policy, trace and limits

- **Policy:** `LibcPolicy` bitmask over the capability flags; profiles:
  - `safe` (default): pure + memory + capture-io + time-read; deny fs_read/fs_write/env/process/
    unsafe/wide-locale unless explicitly enabled; `nondeterministic`/`stateful` allowed only if
    their specific flag is granted; `getenv` requires env-read, `fopen("r")` requires fs_read,
    `fopen("w")` requires fs_write; `remove`/`rename` require fs_write; `system`/`exit`/`abort`/
    `atexit` are **never** enabled by default and should be permanently denied in-process (see
    §5); `gets`, `tmpnam`, `%n` always denied.
  - CLI `--allow=<flags>` / `--deny=<flags>`, `--read-root=<dir>` (if fs read is enabled) for
    path-confinement; no environment-variable-driven defaults.
- **Enforcement point:** evaluate `sig.flags` before invoking; thunks enforce mode/path-dependent
  checks (because flags declare a superset); handle layer validates kind/ownership; never call a
  denied function. Policy applies to interpretation/CLI; direct C++ callers of `ClibcRegistry` and
  `*_c` wrappers are outside the sandbox (they already have full process privilege).
- **Budgets:** `max_steps` (script), `max_call_depth`, `max_output` bytes, `max_string`/`max_bytes`
  sizes, `max_handles`, `max_args`, `max_scan_input`/`max_hits`, `max_vars`, optionally CPU/time
  (best-effort, non-deterministic; prefer deterministic counters). Each limit has a distinct
  error/status and a test that hits it exactly.
- **Trace/audit:** optional per-call trace: alias, resolved signature id, args (with handles as
  ids, strings truncated with a marker), status, err, value summary, outputs, policy decision,
  duration optional. No raw addresses, no secret leaking (env values only if explicitly allowed).
- **Security caveat:** running real libc calls in-process is not a sandbox against memory-safety
  bugs in wrappers/libc; policy prevents *intended* dangerous capabilities, not native code
  exploits. Never execute untrusted scripts with fs/process/env allowed; combine path confinement
  with process-level isolation if needed (out of scope).

### 2.11 CLI / action table

Follow repository conventions (AGENTS.md §2): one command object `Clibc`, `libc_action.h/.i` with
the all-zero anchor and `LIBC_ACTION_COUNT`, `LIBC_*_HELP` macros, `deal_cmd` dispatch; add
standalone `#define LIBC_TEST` main and a CLI harness. Suggested actions:
`help`, `list` (filters: package/category/callable/header), `describe`, `resolve`, `call`
(JSON args or CLI literal args), `format`, `scan`, `scanf`, `run` (script), `manifest`/`matrix`,
`selftest`, possibly `policy`/`limits` introspection. Text + `--json` output; stable exit codes
(0 success, 2 usage/parse, 3 policy, 4 execution/protocol; avoid overloading with C return values).
No `system()`/`popen()`. Adding action rows/files requires sync with `codebase_survey`,
`vs_project_sync`, action/help consistency checks, and docs (R7/R9).

### 2.12 Tests

Test pyramid for the campaign:
- **Baseline/compat:** existing `LIBC` 6 checks and `EXPR` 17 checks must keep passing; old
  `ClibcRegistry::invoke` 3-arg call must keep working (R2 added defaults; verify).
- **Unit:** values, handles, registry resolve/score, describe/list JSON, limits, policy decisions.
- **Differential:** same-platform native oracle for each engine/thunk family; compare C return,
  `errno`, output bytes; never compare allocator metadata/sort stability. Platform-specific
  expectations marked.
- **Boundary/error:** edge checklist from §1.2 G5, plus malformed formats/scripts, truncated
  buffers, stale handles, denied policy, limit hits.
- **Hardening/death:** expected error codes for invalid args; sanitizer/assertion failures tested
  where a mode enables assertions (mirror libc++ death tests).
- **Fuzz:** format parser/engine, scanf parser/engine, scanner, expression/script parser, resolver
  with random aliases/args; seeds recorded; deterministic; ASan/UBSan/`_GLIBCXX_DEBUG` in R8.
- **Cross-platform:** Linux g++ + Windows branch syntax check (repo uses `-DWINDOWS_OS=1` stub);
  PowerShell scripts exist for Windows (not runnable in this environment — mark **needs
  measurement**).
- **Bench:** registry lookup (linear vs hash), format/scan throughput, scanner throughput, script
  steps; memory; compile time; record machine, compiler, flags, baseline.
- **Snapshot gates:** generated matrix/catalog freshness, counts, `describe` JSON golden, docs
  numbers; deterministic ordering.

### 2.13 C ABI wrapper vs interpretation-level semantics (must be explicit)

| Aspect | L0: C ABI wrapper (`C<name>::<name>_c`) | L1–L5: interpretation-level (`Clibc`) |
| --- | --- | --- |
| Entry point | C++ static method calling native libc | registry signature + thunk via `invoke` / expression / script |
| Arguments | Raw C types (`const char*`, `FILE*`, `int*`, `long`, `size_t`, `struct tm*`) | Tagged values (`int/uint/real/bool/string/bytes/handle`), explicit `in/out/inout` params, nullable flag |
| Pointers | Caller-provided pointers; caller owns memory | Handles (opaque IDs) or offsets/bytes; no raw addresses; `0`/null only where allowed |
| `FILE*` / `malloc` | Native pointer; caller must `fclose`/`free` | `ClibcHandles` entry: kind, ownership, monotonic id; close/free consumes; leak report |
| Varargs | Native `...` / `va_list` (`printf`, `scanf`, `fprintf`, ...) | Typed format/scan engines (`ClibcFormat`/`ClibcScan`); no `va_list` construction; `v*` functions describe-only |
| Out-params | Writes through caller pointers (`strtol` endptr, `modf`, `scanf`, `fgets` buffer) | `LibcResult.outputs` in declaration order; original args untouched; no memory writes |
| Return/status | C return value; `errno` on failure; `EOF`/negative; pointer returns | `status` protocol code, `value` C return, `err` captured errno, `output`, `outputs`; C failure is not protocol failure |
| `errno` | Thread-local global; functions set it on failure (some exceptions) | Cleared before call, captured after; never conflated with `status`; previous errno not preserved across calls |
| `%n` | Writes to pointer (dangerous; glibc supports it) | **Rejected by default**; never writes memory; optional count in `outputs` under explicit policy |
| Format strings | Full C/POSIX/glibc syntax with UB on mismatch | Strict validation, positional/`*`/length handled by engine; unsupported extensions rejected; no UB |
| Locale | Global process locale (`setlocale`); MT-Unsafe const:locale env | No implicit `setlocale`; locale-sensitive functions flagged; explicit policy/config; results platform/locale dependent; tests set/restore locale |
| Wide chars | `wchar_t` (16-bit Windows, 32-bit Linux), `wprintf` etc. | Wide values/encoding must be explicit; `wchar_t` size differences exposed; start with core wide strings, defer wide I/O; `%ls`/`%lc` locale-dependent |
| Strings/NUL | NUL-terminated, no embedded NUL | `string` = C-string contract; `bytes` = raw buffer; embedded NUL handled per documented rule; length-carrying APIs use `bytes` |
| Callbacks (`qsort`, `bsearch`, `atexit`, signals, threads) | Native function pointers | Describe-only/unsupported initially; never fake; later restricted, policy-gated callback descriptors |
| `exit`/`abort`/`longjmp` | Process/control-flow side effects | Denied in-process (would terminate/interrupt the host); `atexit` registration unsupported |
| Side effects | Whatever libc does (stdout, files, env, process) | Controlled: capture by default; files/env/process require policy; trace; limits |
| Thread-safety | As native (`errno` thread-local, `ctime`/`strtok` static state, `flockfile`) | Single session/thread model; static-buffer functions flagged `stateful`; no hidden global state in engines |
| Platform differences | Exactly the platform libc's behavior (UCRT vs glibc) | Same as wrapper for successful calls, but strict validation/policy may reject UB inputs; cross-platform differences documented and tested same-platform |
| Extra built-ins | No | `print`, variables, scan/report, policy/limits, `describe`/`list`/`resolve`, JSON |

**Rule of thumb:** if a user needs exact C semantics (raw pointers, `%n`, callbacks, `va_list`,
UB-compatible behavior), call the wrapper `_c` or native libc. If a user uses the typed/interpreted
layer, they get a *documented subset and stricter validation*, with handles and outputs instead of
pointers. Both must have tests; the interpretation layer must never silently claim to be C.

### 2.14 ABI/ODR and snapshot discipline for iwant

- **Layout changes:** extending `Cexpr_value`/`LibcValue`, `Cexpr_result`, `LibcSignature`,
  `LibcResult` changes object layout; all TUs must be rebuilt together. Record in `PROGRESS.md` when
  a layout/aggregate-init change lands; keep old public factories and enum names; avoid per-TU
  configuration macros (`LINUX_OS`/`WINDOWS_OS`/`_GLIBCXX_DEBUG`) mixing within a build.
- **ODR-like hazard observed:** compiling with `-I src` on g++ 15 resolves `<debug/debug.h>` to
  `src/debug/debug.h` and breaks libstdc++ headers; the R2 Linux gate works around this with a
  shadow include root excluding `debug` (`ai/libc-class/validation/libc_check.py:25-37`). Keep that
  workaround in gates and document it; do not "fix" `src/debug`.
- **Generated freshness:** `gen_libc_registry.py --check`, `alias_inventory.py --check`,
  `codebase_survey.py --check`, `vs_project_sync.py --check`, matrices/docs counts. New source
  files require VS project and filters updates and Makefile/`build_all.ps1` sync; new actions
  require action-table/help consistency; new data require docs regeneration.
- **Determinism:** sort generated tables/catalog and CLI output; no pointer values/addresses in
  output; fixed seeds for fuzz; `describe`/`list` JSON golden; don't depend on `Object::family`
  iteration order.

---

## 3. Concrete 10-round plan

Aligned with `ai/libc-class/PROGRESS.md` and `doc/libc-class/01-super-libc-architecture.md:88-101`,
but with measurable acceptance criteria and explicit shared-package work. Each round ends with a
commit (per repo commit rules) after gates pass; do not start the next round with a dirty failing
tree.

### 3.1 Round table

| Round | Theme | Main deliverables | Acceptance criteria (must be green) | Shared with other packages |
| --- | --- | --- | --- | --- |
| **R1** | Study & baseline | This study; wrapper audit; linux gate; `Cabs` fix; math loader; baseline docs/data; reconcile numbers | Baseline `LIBC pass=6 fail=0`; `EXPR pass=17 fail=0`; math loader idempotent count 64; `alias_inventory.py --check` ok (281/11); audit notes with exact counts; no regression in cstdio harness (if runnable); docs 01/02/PROGRESS consistency | `src/math/abs.cpp` (floats fixed); `src/math/_math.h/.cpp` + `src/global/g_code_func.i` (Cmath loader); `src/object/object_expr.*` (uint/bytes append); `src/libc/*`; `ai/cstdio-class/{libc_aliases,libc_coverage}.json`; `ai/kb/39-glibc-kb.md`; `doc/cstdio-class/02`, `doc/libc-class/01` |
| **R2** | Values, signatures, registry, handles | Shared value model (`Cexpr_value`/`LibcValue`, handle tag decision), `LibcResult.outputs`, `Cexpr_result.outputs`; `LibcParam`/flags; deterministic overload scoring; `describe/list/resolve`; `ClibcHandles` wired to context; gate includes new suite; fix math includes | R2 suite passes (≥70 checks in worktree; exact final count recorded); old 6/6 + 17/17 pass; deterministic resolve under shuffled registration; `describe` JSON valid; handles lifecycle tests pass; `--asan` + `--debug` pass on Linux; no warnings | `src/object/object_expr.*` (`Cexpr_result.outputs`, `cexpr_handle`); `src/libc/*`; `src/math/*` self-sufficient includes (replace `-include math.h`); gate script |
| **R3** | Generated coverage + scalar core | `gen_libc_registry.py`; `catalog.json` specs; generated `libc_auto.cpp`/matrix; thunks for math/ctype/string/ctime-scalar/cstdlib-scalar/wchar-core; pointer-return/out-param adapters; fix `Cmath` inventory/`my_init`; audit wrappers | 339/339 distinct C names `describe`-able; 270/270 callable alias entries resolvable; **≥150 callable signatures**; math 60 classes (133 methods), ctype 32, string 22, ctime scalar, cstdlib core, wchar core 20; differential tests for `strtol/strtod` (`endptr`/ERANGE/base), `abs` overloads, `memcpy` bounds; generated `--check` clean; zero warnings | `src/math/*` (includes/loader/audit); `src/wchar` (expand or document 20/108); `src/ctime` (struct-tm adapter decision); `src/cstdlib` wrappers; `src/cstdio` audit; `ai/cstdio-class/alias_inventory.py` (Cmath handling); `ai/libc-class/catalog` |
| **R4** | printf/scanf engines | `ClibcFormat`, `ClibcScan`; full spec parsing/validation; positional/`*`/length/flags/`%n` policy; printf capture/sink semantics; scanf in-memory engine; differential harness; docs 02/03 (engine APIs) | **cumulative ≥180 callable signatures**; ≥2,000 format cases vs native `snprintf` (0 diffs on supported set); ≥1,000 scan cases vs `sscanf` (count/values/consumed); `%n` rejected by default; `%p` safe; missing/extra args rejected; `max_output` enforced; locale C + one UTF-8 (skip/record if unavailable); no ASan/UBSan findings; old tests pass | `src/cstdio` wrapper audit if needed; `src/object/object_expr` (`outputs`, literals); `ai/libc-class/validation` differential harness; docs 02/03/05 |
| **R5** | stdio/FILE/malloc/resources + policy | Wire `ClibcHandles` to `fopen/fclose/fread/fwrite/fseek/ftell/fflush/fgets/fputs/fgetc/fputc/ungetc/feof/ferror/clearerr/rewind/tmpfile` + malloc/calloc/realloc/free; standard-stream handles; path/mode policy; leak report; wide I/O decision; `getenv`/`remove`/`rename` policy-gated | Handle lifecycle/double-close/leak tests; malloc/realloc/free; `fread` short read and `fwrite` short write; policy denies write/process/unsafe by default; `fopen("r")` vs `"w"` policy; differential for stdio on temp files; **cumulative ≥210 callable signatures**; no leaks under ASan; docs updated | `src/cstdio` (e.g., `fseeko/ftello`, `ftrylockfile`, `gets`, `tmpnam`, `swscanf` notes), `src/cstdlib` (`aligned_alloc` decision, malloc/free pairing), `src/object` if handle tag; `ai/kb/39-glibc-kb.md` updates |
| **R6** | Interpretation I: scanner, expression, VM, policy | `ClibcScanner` (identifier + substring modes); expression extension (uint/bytes literals, outputs, handles); `ClibcInterpreter` statements/variables/print/trace; `LibcPolicy` + limits; hardening tiers; tests | Scanner precision/recall corpus (≥40 cases; prefix/comment/string/macro traps; 70 f/l names found); AC vs identifier equivalence on corpus (where both apply); script corpus (≥60 cases) with variables/nesting/errors; policy denials (`system`, `exit`, fs write, env) tested; limit tests hit exact codes; no side effects from scan; expression old 17/17 plus new; fuzz smoke | `src/object/object_expr.*` (grammar extension; result outputs); `Clibc` integration; `ai/object-expression` tests; docs 03 |
| **R7** | Interpretation II + CLI + shared optimization + docs/data | `src/libc/libc_action.h/.i` + `deal_cmd`; JSON/text CLI; `describe/list/resolve/call/format/scan/scanf/run/selftest`; `Clibc` global-loader decision; examples; codegen/loader/wrapper shared work; docs 02–06, KB, README, PROGRESS; VS/Makefile/codebase/matrix sync | CLI smoke (each action; JSON parse; exit codes); `--json` golden; global loader idempotent (if added) and counts updated; `gen_libc_registry.py --check`, `alias_inventory.py --check`, `codebase_survey.py --check`, `vs_project_sync.py --check`, help/action consistency; docs generated; no regressions | `src/math` (loader audit); `src/global/g_code_func.i` (if libc added); wrapper fixes (`cstdio/cstdlib/ctime/wchar`); `ai/kb/39`, `doc/cstdio-class/02`; `ai/libc-class/PROGRESS.md`; VS project/filters; `ai/kb/codebase-map.json` |
| **R8** | Robustness & performance | Fuzz (format/scan/scanner/parser/script/resolver), ASan/UBSan/`_GLIBCXX_DEBUG`, Windows-branch compile checks, bench (registry, format, scan, scanner, script), error injection/limit tests, fix findings; hardening profiles | **Final target: ≥220 callable signatures (policy-permitting), ≥170 executable under the default safe policy, 339/339 described, 270/270 callable entries resolvable**; fuzz counts recorded with 0 crashes/UB (format ≥10k, scan ≥10k, scanner ≥20k, expressions/scripts ≥5k); ASan/UBSan/debug clean; bench table (before/after) with machine/compiler/flags; compile-time/memory budget recorded; no warning; regression suite green | Wrapper hardening (bounds/null/overlong/truncation) across `cstdio/cstdlib/ctime/ctype/string/wchar/math`; `object_expr` fuzz; gate scripts |
| **R9** | Docs, KB, matrices, full-repo gates, audit | Docs 02–06; KB 39/40; README/AGENTS relevant tables; generated matrices/coverage; full repo gates; audit/defect ledger; cleanup of stale numbers; archive/tag | All iwant gates relevant to changed packages pass: `check_hygiene.py`, `codebase_survey.py --check`, `vs_project_sync.py --check`, `portability64_audit.py --check`, cstdio package build/harness (Windows if available; Linux gate otherwise), object-expression, libc subset gates, matrix checks (tree objective only if campaign policy requires); docs/data stale check = 0; audit report lists residual limits | All touched packages; `ai/cstdio-class/libc_*`; `doc/cstdio-class/02`; `doc/libc-class/*`; `ai/kb/39`; `AGENTS.md` if new entry needed (only with user/lead intent) |
| **R10** | Close campaign | Final rerun of all gates; final counts; commit/push per repo rules; remote verification; tag/archive; close objective; final report | Clean worktree (except ignored artifacts); commit messages follow §7; push verified (retry ≤3 on failure); final numbers match docs; every round's acceptance recorded; no unresolved blocker | All; remote/branch |

### 3.2 Round notes: must-do shared work in other packages

1. **Math global loader (R1, verified in worktree).** The loader lives on `Cmath` now
   (`src/math/_math.cpp:10-13`) and is called from `src/global/g_code_func.i:83`; `math_all_h_include`
   / `math_g_code.i` load 64 classes (`math_g_code_func.i` has 64 `addMe` entries; excludes `Cmath`,
   `Crsa`, `Csum`). Keep the idempotency test (`libc_suite.cpp:278-284`, count 64); add a full
   `Object::add_global_objects()` test once the framework build blocker is resolved. Document the
   loader count (64, plus `g_math` separately) in `libc_coverage.json`; do not resurrect the
   "math not wired" text.
2. **`Cexpr_value` sharing (R2/R3, partially started).** Current R2 append is good; finish by:
   (a) adding `cexpr_handle` + preserving handles in `to_libc/from_libc`;
   (b) adding `outputs` to `Cexpr_result`; (c) either unifying `LibcValue` with `Cexpr_value` or
   adding compile-time parity assertions and a single conversion unit; (d) extending the parser
   with `uint`/`bytes` literals; (e) tests for every value kind round-trip through
   expression → registry → result. Coordinate with any other user of `object_expr.h` (e.g., code/keyword
   packages); full rebuild required.
3. **Wrapper fixes (R1–R5, audit-driven).**
   - R1: `Cabs` floats fixed (`src/math/abs.cpp:22-41`); math include self-sufficiency was worked
     around in the gate (`-include math.h`, `libc_check.py:70`) — fix `.cpp` includes (65 files) or
     header includes; keep gate strict without `-include` after fix.
   - R1/R3: `Cmath` lacks `my_init` (`src/math/_math.cpp:4-8`), so inventory misses it; decide
     whether to add `my_init` (making entries 282, missing 12, callable still 270) or exclude it
     explicitly from inventory scope; update `doc 02` and coverage JSON.
   - R3: math `f/l` method-derived names (70) must be in the generated catalog, not only in
     `libc_aliases.json`; check `Cabs`/`Cabs` package provenance (the sample's int `abs` thunk calls
     `math/abs.h` even for the `stdlib.h` signature) and map to the right package wrapper.
   - R3/R5: wrappers with platform/ABI caveats — `wchar` 20/108, `ctime` struct-`tm` functions
     (static buffers; `ctime`/`asctime` shared buffer; `strftime` 0 ambiguity), `cstdio`
     (`gets` bounded, `ftrylockfile` Windows semantics, `swscanf` temp-file simulation,
     `fseeko/ftello` `long long` public signature, `tmpnam` non-thread-safe, `popen` excluded),
     `cstdlib` (`aligned_alloc` absent, `qsort_r`/env/random extras), `sha.h` typedefs
     (`src/math/sha.h:19-29`), `math` C23 audit. Do not "fix" C semantics; document deviations.
   - R5/R8: `malloc/free` pairing, `FILE*` borrow/ownership, short read/write, `errno` preservation
     in wrappers; never add interpretation-only behavior to `_c`.
4. **Object expression/parser sharing (R2/R6).** Extend grammar/result with libc needs, but keep
   `Object::parse_call_expression`/`eval_call_expression` backward compatible (`EXPR pass=17`);
   coordinate with `src/libc` dispatch precedence and avoid a second parser for scripts if possible
   (reuse parser functions or a shared AST).
5. **Repo-sync work (R7/R9).** New `.h/.cpp` files in `src/libc` and any wrapper additions must be
   added to `winIwant` VS projects + filters (sync gate), Makefiles, `ai/kb/codebase-map.json` /
   code DB if applicable, and docs. New action tables must end with the anchor row and count
   includes it. Generated data must be regenerated, not hand-edited.

### 3.3 Concrete command set for gates (to be adapted as files land)

```bash
# Linux libc gate (baseline; extend as R2+ files land)
python3 ai/libc-class/validation/libc_check.py
python3 ai/libc-class/validation/libc_check.py --asan
python3 ai/libc-class/validation/libc_check.py --debug

# inventory / catalog / data freshness
python3 ai/cstdio-class/tools/alias_inventory.py --check
python3 ai/libc-class/tools/gen_libc_registry.py --check   # R3+

# object expression compatibility
# (build via ai/object-expression/validation; EXPR pass=17 fail=0)

# repo-wide gates relevant to changed packages (R7/R9; see AGENTS.md §5)
python3 ai/tools/check_hygiene.py
python3 ai/tools/codebase_survey.py --check
python3 ai/tools/vs_project_sync.py --check
python3 ai/tools/portability64_audit.py --check
# plus package-specific windows/PowerShell gates when a Windows toolchain is available
```

At this snapshot: `libc_check.py` baseline PASS (6/6), `alias_inventory.py --check` ok (281/11),
`EXPR` harness 17/17 (manual Linux build); R2 split/gate is being updated concurrently and needs a
clean R2 rerun before claiming R2 (**needs measurement**).

---

## 4. Coverage inventory (measured) and proposed callable target

### 4.1 Alias/method inventory

Source: `ai/cstdio-class/libc_aliases.json` (generated by `ai/cstdio-class/tools/alias_inventory.py`
from `my_init` `name`/`alias` + static `_c` methods), cross-checked against headers and loaders.
Commands used: Python aggregation of the JSON + grep/regex over `src/<pkg>/` (reproducible).

| Package | Alias entries | Callable entries | Distinct callable aliases | Non-callable entries | Static `_c` methods | Loader `addMe` count |
| --- | ---: | ---: | ---: | ---: | ---: | ---: |
| `cstdio` | 89 | 88 | 88 | 1 (`Ccstdio`) | 88 | 89 (88 + master) |
| `cstdlib` | 39 | 38 | 38 | 1 (`Ccstdlib`) | 38 | 39 (38 + master) |
| `ctime` | 10 | 10 | 10 | 0 | 10 | 10 (includes `Cctime` acting as function + master) |
| `ctype` | 33 | 32 | 32 | 1 (`Cctype`) | 32 | 33 (32 + master) |
| `string` | 23 | 22 | 22 | 1 (`Cstring`) | 22 | 23 (22 + master) |
| `wchar` | 21 | 20 | 20 | 1 (`Cwchar`) | 20 | 21 (20 + master) |
| `math` | 66 | 60 | 60 | 6 (`Ccmath`, `Ccrc`, `Cmd5`, `Crsa`, `Csha`, `Csum`) | 133 | 64 (60 callable + `Ccmath`, `Ccrc`, `Cmd5`, `Csha`; excludes `Cmath`, `Crsa`, `Csum`) |
| **Total** | **281** | **270** | **269** | **11** | **343** | — |

Notes:
- `abs` is the only duplicate alias: `cstdlib/Cabs` (one `abs_c(int)`) and `math/Cabs` (four
  overloads: int, double, float, long double) → 270 callable entries but 269 distinct callable
  aliases; 343 methods but **339 distinct C names** after deduplicating the four `abs_c` overloads
  (the same `Cabs::abs_c` name in math; cstdlib has a separate one).
- **70 extra C names** are math `f`/`l` method variants not present as class aliases:
  `acoshf acoshl asinhf asinhl atanhf atanhl cbrtf cbrtl copysignf copysignl erfcf erfcl erff erfl
  exp2f exp2l expm1f expm1l fdimf fdiml fmaf fmal fmaxf fmaxl fminf fminl hypotf hypotl ilogbf ilogbl
  lgammaf lgammal llrintf llrintl llroundf llroundl log1pf log1pl log2f log2l logbf logbl lrintf
  lrintl lroundf lroundl nanf nanl nearbyintf nearbyintl nextafterf nextafterl nexttowardf
  nexttowardl remainderf remainderl remquof remquol rintf rintl roundf roundl scalblnf scalblnl
  scalbnf scalbnl tgammaf tgammal truncf truncl` (plus `abs_c` overloads). `acosf`/`acosl` are not
  separate methods in this snapshot; the pattern is class-dependent — always derive from method
  names, not assumptions.
- **11 non-callable entries** = 6 masters (`Ccstdio`, `Ccstdlib`, `Cctype`, `Cstring`, `Cwchar`,
  `Ccmath`) + 5 non-libc math utilities (`Ccrc`, `Cmd5`, `Crsa`, `Csha`, `Csum`).
- `Cmath` (`alias = "math"`, `src/math/_math.cpp:4-8`) is **not in the alias inventory** because it
  has no `my_init`; adding it would make entries 282, non-callable 12, callable 270. `Cmath` is the
  package master/global (`src/global/g_code.i:44`) and has the loader added in R1.
- `cstdio_matrix.json` splits the 88 cstdio wrappers into 49 narrow + 22 wide + 17 POSIX/glibc;
  82 checked + 6 link-only, final `pass=91 fail=0` (historical Windows run); `wchar_matrix.json`
  records 20/108 (scope: core wide strings/memory; wide I/O and `mbrtowc`/`wcrtomb`/`wcsftime`
  remain); `cstdlib` 39, `ctime` 10, `ctype` 32, `string` 22 in their matrices.
- Existing `libc_coverage.json`/docs discrepancies to fix:
  - `ai/cstdio-class/libc_coverage.json:48-53` says math `callable: 61`, notes "61 callable function
    classes; 6 utility/master classes"; measured: **60 callable + 7 non-callable** (67 total).
    `doc/cstdio-class/02-libc-classization-plan.md:115` repeats 61 and lists 6 utilities (omitting
    `Cmath`); the R1/R2 worktree should correct both.
  - `doc/...:124-130` lists 10 non-callable entries and `Ccstdio/Ccstdlib/Cctype/Cstring/Cmath` +
    5 utilities; actual JSON missing list includes `Cwchar` + `Ccmath` (11). The list is stale
    relative to the data.
  - `ai/libc-class/PROGRESS.md:19`, `doc/libc-class/01-super-libc-architecture.md:59,84`,
    `libc_coverage.json:230` say "275 callable aliases"; measured **270 callable entries / 269
    distinct aliases**. 275 = 281 − 6 masters, which appears to count the 5 non-libc math utilities
    as callable (they have no `_c` methods). Use the measured numbers in R9.
  - `doc/cstdio-class/02:47,94,374` "math still not wired" is stale; R1 added
    `g_math.add_global_objects(p)` (`src/global/g_code_func.i:83`) and `Cmath`'s loader
    (`src/math/_math.cpp:10-13`). `libc_coverage.json:229` already carries the R1 note.
- Loader test coverage: `ai/cstdio-class/validation/harness_all.cpp:325-361` checks loaders for
  string/cstdio/cstdlib/ctime/ctype/wchar with expected counts 23/89/39/10/33/21; math is covered by
  the R2 suite (`libc_suite.cpp:278-284`, count 64). The full `Object::add_global_objects()` path is
  not currently exercised in a passing gate because the full `src/object` build is blocked by a
  pre-existing `src/path/path.h` duplicate `list(char*)` overload (`libc_coverage.json:230` note;
  **needs measurement/fix**); `src/code/code.cpp:975` calls `c.add_global_objects()` in a test block.
- Baseline call layer: 5 signatures (`strlen`, `memcpy`, `printf` partial, `abs` int/real); 6
  assertions; expression parser supports literals/nested calls/positional `$1`/comments
  (`src/libc/libc_native.cpp:176-187`, `ai/libc-class/libc_signature_matrix.json`).
- **R2 worktree snapshot:** `libc_suite.cpp` has ~71 literal `check(...)` calls; registry now carries flags/params/
  describe/list; handles exist; generated bindings still empty (`src/libc/libc_auto.cpp`). Final R2
  counts to be recorded when the R2 gate completes.

### 4.2 Proposed callable target

Baseline: 270 callable alias entries (269 distinct aliases), 339 distinct C names, 5 signatures.

| Phase | Callable signatures target | Catalog/describe target | Notes |
| --- | ---: | ---: | --- |
| R2 (done/in progress) | 5 native + tests | 5 | plus registry self-description; compatibility |
| R3 | **≥ 150 callable** | All math/ctype/string/ctime-scalar/cstdlib-scalar/wchar-core names | math 60 classes/133 methods; ctype 32; string 22; strto*/ato*/rand/div/abs; wchar core 20; pointer/out-param adapters |
| R4 | **≥ 180 callable** | All format/scan aliases catalogued | printf/scanf family (~24 aliases) via engines; `snprintf`/`sprintf`/`sscanf`/`printf`/`fprintf`/`fscanf`/`wprintf`...; wide variants may be describe-only |
| R5 | **≥ 210 callable** | All 339 names described; 270 callable entries resolvable | stdio/FILE/malloc/temps via handles; policy-gated (`fopen` write, `remove`, `rename`, `system`, `exit`, `gets`, `tmpnam`) |
| R6–R7 | ≥ 220 callable (≥ 170 default-safe) + scanner/VM; CLI | 339/339 described; 270/270 resolvable | policy/limits; expression/script; optional global loader |
| R8 (final target) | **≥ 220 callable (policy-permitting); ≥ 170 executable under the default safe policy; 339/339 described; 270/270 resolvable** | 339 names, 343 methods metadata, 70 method-only names | Remaining ≤ 50 are explicitly unsupported or policy-gated: process-control (`system`, `exit`, `_Exit`, `abort`, `atexit`, `at_quick_exit`), callbacks (`qsort`, `bsearch`), unsafe (`gets`, `tmpnam`), struct-`tm`/wide adapters, and POSIX lock/variadic forms not covered — each with a documented reason |
| Post-campaign (optional) | +13 aliases if `locale.h` (6) and `inttypes.h` (7) packages are added | 294 entries / ~283 callable entries | Not required for R10; keep scope honest |

Why 220 and not 270? The 270 callable entries include entries that should not be directly executable
in-process under a safe default: callbacks (`qsort`, `bsearch`), process/lifetime control (`system`,
`exit`, `_Exit`, `abort`, `atexit`, `at_quick_exit`), unsafe legacy (`gets`, `tmpnam`), wide I/O and
struct-`tm`/lock functions that need additional adapters (`localtime`/`gmtime`/`mktime`/`strftime`/
`asctime`/`ctime`, `flockfile`/`ftrylockfile`/`funlockfile`, wide `wprintf`/`fwprintf` families), and
dependent POSIX forms. Keeping those as `describe`-able, explicitly policy-gated or unsupported is
better than faking success (AGENTS.md §2.6 / §10: don't pretend). The count is a floor, not a
ceiling: if wide I/O and a `tm` adapter land in R5/R7, the callable count rises toward 250.

Scanner target: index all **339 wrapped C names** (not just 270 aliases), report overload candidates
for `abs`, and reach 100% recall on the curated corpus while rejecting prefix traps (`fabs`, `time`,
`sin`, `exp`, `log`) and occurrences in comments/strings.

Engine targets (R4): ≥2,000 format differential cases, ≥1,000 scan differential cases; fuzz counts
as in R8 (~10k format, ~10k scan, ~20k scanner, ~5k scripts) with zero crashes/UB.

---

## 5. Risks and pitfalls

| # | Risk | Why it bites | Mitigation / design rule | Verification | Round |
| --- | --- | --- | --- | --- | --- |
| P1 | **Buffer out-params** (`strtol` endptr, `modf`/`frexp`, `div`, `scanf`, `fgets`, `sprintf`) | Interpretation has no caller memory; C writes through pointers and returns counts/sentinels; misuse creates UB or silent truncation | Return values in `LibcResult.outputs`/`Cexpr_result.outputs`; engine allocates result strings/bytes; never expose caller pointers; document that C ABI wrappers keep `int*`/`char*` behavior | Differential tests (`endptr` offset, `ERANGE`, `modf` int+frac, scan outputs); outputs order tests | R2/R4 |
| P2 | **Pointers / `FILE*` / `malloc` handles** | Raw addresses are unsafe and non-portable; stale/double-close; wrong-kind use; standard streams are borrowed; allocating many handles is DoS | `ClibcHandles` monotonic ids, kind check, owned/borrow, no reuse; close/free consumes; page/size limits; pre-registered std streams; no raw pointers in values; `%p` safe; session-scoped handles | Lifecycle tests, double-close, wrong session, leak report, `malloc(0)`/size limits, `%p` tests | R2/R5 |
| P3 | **Callbacks** (`qsort`, `bsearch`, `atexit`, `signal`, threads) | Function pointers cannot be represented losslessly; invoking arbitrary scripts as C callbacks is unsafe/reentrant; `exit`/`longjmp` unwind across layers | Describe-only/unsupported initially (`status=-2`); never fake; later restricted callback descriptors under explicit policy, with reentrancy/depth limits; `atexit`/signals/threads out of scope | `describe` marks unsupported; policy/denial tests; ensure no `qsort` call can be triggered by scanner/script | R3/R6 |
| P4 | **Varargs** (`printf`/`scanf`/`fprintf`/`fscanf`/`v*`) | You cannot construct `va_list` from typed runtime args; length-modifier/arg mismatches are UB; format strings may be attacker-controlled; function-pointer/macro variants | Typed format/scan engines; validate specs/arity; `v*` wrappers describe-only; never call `vsnprintf` with a synthesized list; reject unknown/unsupported specs; fuzz formats; never pass user text as format to native code | Differential matrix vs `snprintf`/`sscanf`; malformed format fuzz; `%n` rejection; `-Wformat` clean | R4 |
| P5 | **Wide chars and locale** | `wchar_t` is 16-bit on Windows/32-bit on Linux; UTF-8/environment locales; `setlocale` is global and `MT-Unsafe const:locale env`; `MB_CUR_MAX`; `%ls`/`%lc` partial multibyte; `wcsftime`/era; `ctime` static buffers; `strcoll`/`strxfrm` locale-dependent | Flag `locale`/`wide`; never call `setlocale` implicitly; tests in `C` and one UTF-8 locale (set/restore); `wchar` 20/108 marked partial; wide I/O and wide scan may be describe-only; keep wide bytes explicit (e.g., UTF-8 `string`); use platform `wchar_t` only inside wrappers | Locale-specific tests (decimal point/grouping, `wcrtomb`, `%ls`), cross-platform width checks, `setlocale(3)` behavior docs | R3/R4/R5 |
| P6 | **`%n`** | Writes through an arbitrary pointer; the canonical format-string exploit; C11 `_s` removed it; untrusted format strings | Hard reject in interpretation by default; never write memory; optional safe count in `outputs` only under explicit policy; fuzz ensures rejection; scanner/policy flag `unsafe`; document C ABI wrappers still expose native `%n` (do not call with untrusted formats) | `%n` tests in format engine; policy test; grep for `%n` in generated specs; fuzz | R4/R8 |
| P7 | **Security of executing libc calls** | Real calls can read/write files, spawn processes, read env, terminate the host (`exit`/`abort`), hang, or exhaust memory; path traversal/symlink/TOCTOU; `system`/`popen`; untrusted scripts; wrappers still have native bugs | Default `safe` policy (pure/memory/capture/time-read); explicit opt-in for fs/env/process; permanent deny for `system`/`popen`/`exit`/`abort` in-process; path confinement + no shell; budgets (steps, args, output, handles, scan); trace/audit; no raw pointers; never execute from `scan`; treat policy as capability control, not memory sandbox (use process isolation for untrusted workloads); fuzz and denial tests | Policy matrix tests; adversarial scripts (path traversal, huge width, recursive calls, `system`, `%n`); budget tests; audit trace review | R5/R6/R8 |
| P8 | **ODR / compile / snapshot gates** | Layout changes in `Cexpr_value`/`LibcValue`/result/signature require full rebuild; aggregate init order breaks; generated tables/counts get stale; new files break VS/Makefile/codebase maps; action tables/help counts; `_GLIBCXX_DEBUG` and OS macros across TUs; `-I src` shadows `<debug/debug.h>` | Full rebuild after layout changes; append fields/enums; keep old factories/status codes; generated freshness checks; register files/actions in all manifests; use shadow include root or `-idirafter` for Linux stub builds; deterministic sorted outputs; no pointer/address in golden; record counts/versions | `gen_libc_registry.py --check`, `alias_inventory.py --check`, `codebase_survey.py --check`, `vs_project_sync.py --check`, `check_hygiene.py`, `portability64_audit.py --check`; full clean rebuild on Linux + Windows when available | R1–R10 |
| P9 | **Platform/libc divergence** (UCRT vs glibc) | `long` width (LLP64 vs LP64), `off_t`/`time_t`, `wchar_t`, `long double`, `getc` macro, `ftrylockfile`, `swscanf` temp-file simulation, `fseeko/ftello` `long long` signatures, `%m`/`I`/`'` GNU extensions, `strerror` text, `qsort` stability, allocator metadata | Wrappers call native and preserve differences; interpretation uses fixed 64-bit values + range checks; differential tests compare **same-platform** native; mark platform-specific expectations; document deviations in KB/coverage; do not "fix" a wrapper to look like another platform; portability gate (`ai/tools/portability64_audit.py`) | Differential on Linux g++ and Windows when available; portability audit; platform notes in docs | R3/R5/R9 |
| P10 | **Alias collisions / scanner false positives / resolver ambiguity** | `abs` (cstdlib vs math), `time` (ctime vs `src/time`), `remove`; prefix matches (`fabs`, `timespec_get`, `sinh`/`asin`, `exp2`); comments/strings; function pointers/macros; overloaded registries | Overload scoring + header/package pin; ambiguous → list candidates/error; scanner identifier-boundary + skip comments/strings + call-syntax check; index 339 method-derived names; corpus of traps; report candidates; don't rely on `Object::isMe`/family order | Resolver tie tests under shuffled registration; scanner precision/recall corpus; `abs` tests; duplicate-alias inventory | R3/R6 |
| P11 | **Data/inventory drift** | `my_init` extraction misses classes without `my_init` (`Cmath`); `_c` regex misses differently declared methods; docs say 275/61/10 while data says 270/60/11; math loader wording stale; coverage JSON notes wrong; tests assert counts tied to loader contents | Single source of truth + generators; `--check` gates; cross-check JSON ↔ headers ↔ loaders ↔ docs; record snapshot counts; update `doc 02`, coverage, `PROGRESS`, `doc 01` together; add Cmath or state scope explicitly | Reproducible aggregation script; `alias_inventory.py --check`; count assertions; doc/value diff review | R1/R9 |
| P12 | **`Object`/loader structure traps** | `Object::family` is `std::list<void*>` with pointer order; `isMe` linear (`src/object/object.cpp:329-355`); `add_global_objects` is non-virtual and calls global `add_objects`; `Cmath` loader vs `g_math` wiring; adding `Clibc`/new packages changes counts and recursion potential; `libc_g_code_func.i` is not connected | Never use family iteration as catalog; generated sorted table; explicit loader methods and idempotency tests; verify `add_global_objects` path with a framework build; if adding `Clibc`/`g_libc`, test recursion and update counts/snapshots; keep package loaders independent | Loader idempotency tests (counts per package); `add_global_objects` smoke when buildable; family-count snapshot updates | R1/R7 |
| P13 | **Test contamination / stdout side effects** | Sample `printf` writes to stdout during tests (`Cfwrite::fwrite_c(..., stdout)`, `src/libc/libc_native.cpp:132`); observed interleaving (`x=42 s=hi`, `7`, `hello`); global locale/errno/static buffers; ASan/debug timing | Capture-by-default in interpretation; flush/explicit sink in tests; isolate locale tests (set/restore; no parallel locale tests); reset `errno` per call; avoid relying on stdout ordering; avoid tests that depend on allocator/sort stability | Tests with captured output; deterministic harness; `--asan`/`--debug`; repeat runs | R2/R4/R8 |
| P14 | **Performance / memory / compile-time regressions** | Linear alias/overload scans, per-call allocations, 339 thunks in one TU, AC automaton memory, `%` formatting allocations, huge widths/outputs | Hash index alias→signatures; small vector/parameter metadata; compile-time sizing (split TUs if needed); reuse format parse; cap outputs/precision; benchmark baseline/after; measure compile time/memory | R8 bench table; profile hot paths; compile-time measurement; `max_output` tests | R8 |
| P15 | **Scope creep / false "libc complete" claims** | Missing `locale/signal/setjmp/fenv/complex/threads/uchar`; C23 math; syscalls; POSIX extras; wide I/O | Keep scope statement in docs; mark missing families in coverage; do not fake unsupported; choose optional packages after R10; 220-callable target with explicit exceptions | Coverage JSON honesty; docs; `describe` `unsupported` reasons; audit report | all |

### 5.1 Specific pitfalls already observed in this snapshot

1. **`from_libc` drops handle kind** (`src/libc/libc.cpp:32`) — add `cexpr_handle` in R2/R3.
2. **`Cexpr_result` lacks `outputs`** (`src/object/object_expr.h:60-66`) — out params lost through
   expression path.
3. **`printf` sample writes to stdout** (`src/libc/libc_native.cpp:132`) — define capture default
   in R4; current tests show interleaved output.
4. **`strlen` on `bytes`** (`src/libc/libc_native.cpp:16-25`, suite expectation) — document byte
   convenience vs C-string NUL semantics; embedded NUL must not silently produce size().
5. **Fixed 512-byte buffer in sample formatter** (`src/libc/libc_native.cpp:50-120`) — R4 engine
   must size exactly (query length) and enforce `max_output`.
6. **Math includes** — 65 `src/math/*.cpp` lack `<cmath>`/`<math.h>`; gate uses `-include math.h`
   (`libc_check.py:70`); fix includes in R1/R2/R3 audit.
7. **`Cmath` invisible to inventory** (no `my_init`, `src/math/_math.cpp:4-8`) and the 61/60 math
   count error.
8. **Loader `Cmath` vs `Ccmath`** — fixed in worktree via `Cmath::add_global_objects`; keep the
   64-object test and add a full `add_global_objects` test when buildable.
9. **`-I src` shadows `<debug/debug.h>`** on g++ 15 (observed compile failure); the new Linux gate
   already builds a shadow include root excluding `debug` (`ai/libc-class/validation/libc_check.py:25-37`).
10. **Generated bindings placeholder** (`src/libc/libc_auto.cpp`) and hand-curated matrix JSON vs
    generated catalog — do not let two sources of truth diverge.
11. **Stale docs** — 275/61/10, "math not wired", and `libc_coverage.json` notes; reconcile in R1/R9.
12. **`abs` provenance** — sample int `abs` thunk calls `math/abs.h`'s `Cabs` even for the
    `stdlib.h` signature; generated bindings should bind each alias to the right package wrapper
    (`cstdlib` vs `math`) and preserve overload semantics.

---

## 6. Verification evidence from this session

Environment: Linux x86_64, `g++` 15 (`/usr/bin/g++`), Python 3.14; no `ziglang` Python package and no
Windows PowerShell in this environment; `src/object/object_expr.cpp` + stub harness built manually.

| Check | Command (summary) | Result |
| --- | --- | --- |
| Baseline libc sample | Compile `src/object/object_expr.cpp`, `src/libc/libc.cpp`, `src/cstdio/fwrite.cpp`, `src/string/strlen.cpp`, `src/string/memcpy.cpp`, `src/math/abs.cpp`, `harness.cpp`, `stub_impl.cpp`; `-I ai/cstdio-class/validation/stub -idirafter src` (workaround for `src/debug` shadowing) | `LIBC pass=6 fail=0`, exit 0 (**fact**) |
| Object expression | Same with `ai/object-expression/validation/harness.cpp` | `EXPR pass=17 fail=0`, exit 0; observed stdout interleaving from `printf` (**fact**) |
| Alias inventory freshness | `python3 ai/cstdio-class/tools/alias_inventory.py --check` | `ok: aliases=281 missing=11` (**fact**) |
| R1 Linux gate (pre-R2 split) | `python3 ai/libc-class/validation/libc_check.py` | `LIBC pass=6 fail=0`, validation PASS (**fact**); later R2 split rerun was in progress concurrently (**needs measurement**) |
| ASan | `python3 ai/libc-class/validation/libc_check.py --asan` | Baseline PASS; R2 run over 60s in concurrent work; **needs measurement** for R2 |
| R2 suite | Worktree `ai/libc-class/validation/libc_suite.cpp` (~71 literal `check(...)` calls) | Not independently finalized here; gate and source were being edited concurrently; **needs measurement at R2 close** |
| `Cabs` fix | `src/math/abs.cpp` now uses `std::abs`/`std::fabs` for int/double/float/long double | Code review + baseline harness checks `abs(-7)` and `abs(-2.5)` pass; R2 suite adds all four overloads (**fact**) |
| Math loader | `Cmath::add_global_objects` → `math_add_objects`; `src/global/g_code_func.i:83`; `math_g_code_func.i` 64 `addMe` | Worktree tests expect 64 idempotent; full `Object::add_global_objects` path blocked by full `src/object` build issue (**needs measurement** for framework build) |

Reproduce the Linux baseline build (workaround documented):

```bash
mkdir -p /tmp/iwant-libc-check
g++ -std=c++11 -O1 -Wall -Wextra -Wno-unused-parameter \
  -DWINDOWS_OS=0 -DLINUX_OS=1 \
  -I ai/cstdio-class/validation/stub -idirafter src \
  -o /tmp/iwant-libc-check/libc_test \
  src/object/object_expr.cpp src/libc/libc.cpp src/cstdio/fwrite.cpp \
  src/string/strlen.cpp src/string/memcpy.cpp src/math/abs.cpp \
  ai/libc-class/validation/harness.cpp ai/cstdio-class/validation/stub_impl.cpp
/tmp/iwant-libc-check/libc_test
```

> Note: after the R2 split, `src/libc` has additional sources (`libc_registry.cpp`, `libc_handles.cpp`,
> `libc_native.cpp`, `libc_auto.cpp`); use `ai/libc-class/validation/libc_check.py` (shadow include
> root) instead of the one-liner above. `ai/libc-class/validation/libc_check.py` was concurrently
> updated to point at the suite and new sources; rerun it at R2 close.

---

## 7. Assumptions and open decisions (for the lead)

1. **[assumption]** iwant treats these C++ types as source-level, not binary-ABI-stable; layout
   changes are allowed with a full rebuild, but enum values/fields/factories/status codes are
   append-only by convention.
2. **[assumption]** The interpretation layer is a documented subset/strict superset of C behavior,
   not a C ABI replacement; exact C semantics remain available via `C<name>::<name>_c` wrappers and
   native libc.
3. **[assumption]** `ClibcHandles` are session/registry-owned, monotonic, non-reused integer IDs;
   standard streams are borrowed; process-control (`system`, `exit`, `abort`, `atexit`) is denied
   in-process; callbacks/`va_list`/remote pointers are initially describe-only.
4. **Decision needed (value model):** unify `LibcValue` and `Cexpr_value` now (preferred) or keep
   two structs with strict parity/conversion tests; add `cexpr_handle` and `Cexpr_result.outputs`.
5. **Decision needed (printf side effects):** interpretation `printf` capture-only by default vs
   preserving stdout writes for direct `ClibcRegistry::invoke`; recommend capture default, opt-in
   sink/io flag, C wrapper keeps stdout.
6. **Decision needed (`Cmath` inventory):** add `my_init` (entries become 282, missing 12) or exclude
   it explicitly; do not leave the docs ambiguous.
7. **Decision needed (struct/tm and wide):** whether `ctime` `struct tm` functions get a handle
   adapter in R3/R5 or are describe-only; whether `wchar` expands beyond 20/108 in this campaign or
   is documented as core-only. This directly bounds the "220 callable / 170 default-safe" target.
8. **Decision needed (scope):** include `locale.h`/`inttypes.h` packages in the campaign or defer.
9. **Measurement needs:** full `src/object` build failure (`src/path/path.h` duplicate
   `list(char*)` — `libc_coverage.json:230`), Windows PowerShell/Zig gates, R2 ASan/debug, R4
   differential counts, R8 benchmarks.
10. **Licensing/independence:** no GPL glibc code is copied; wrappers call system libc; the
    format/scan/parser/VM implementations are original and differential-tested. CORE-MATH is
    referenced as a quality benchmark, not imported.

---

### Reference index (external)

- libc++: [overview](https://libcxx.llvm.org/) · [Hardening Modes](https://libcxx.llvm.org/Hardening.html) · [ABI Guarantees](https://libcxx.llvm.org/ABIGuarantees.html) · [ABI stability](https://libcxx.llvm.org/DesignDocs/ABIVersioning.html) · [Testing](https://libcxx.llvm.org/TestingLibcxx.html)
- glibc: [home](https://www.gnu.org/software/libc/) · [wiki goals](https://sourceware.org/glibc/wiki/HomePage) · [testsuite](https://sourceware.org/glibc/wiki/Testing/Testsuite) · [2.44 announcement](https://sourceware.org/pipermail/libc-alpha/2026-July/179183.html) · [2.44 highlights](https://lore.kernel.org/openembedded-core/9881925e3270e249e1cdc9b8a80110530882ddb7.camel@linuxfoundation.org/T/) · [CORE-MATH](https://core-math.gitlabpages.inria.fr/) · [printf(3)](https://man7.org/linux/man-pages/man3/printf.3.html) · [scanf(3)](https://man7.org/linux/man-pages/man3/scanf.3.html) · [setlocale(3)](https://man7.org/linux/man-pages/man3/setlocale.3.html) · [symbol-versioning macros mirror](https://gitweb.gentoo.org/fork/glibc.git/diff/include/shlib-compat.h?h=gentoo/2.40&id=0923f74adaa2827264a0d7cbe51ba287fc0f0c16&id2=6d8fcee694b9581630a7f27fcbf0009fc44d7baa) · [FORTIFY_SOURCE patch series](https://patchwork.ozlabs.org/project/glibc/patch/20261028175613.3779425-13-adhemerval.zanella@linaro.org/)
- Local: [`ai/kb/39-glibc-kb.md`](../../kb/39-glibc-kb.md) · [`doc/cstdio-class/02-libc-classization-plan.md`](../../../doc/cstdio-class/02-libc-classization-plan.md) · [`ai/object-expression/README.md`](../../object-expression/README.md) · [`ai/libc-class/README.md`](../README.md) · [`doc/libc-class/01-super-libc-architecture.md`](../../../doc/libc-class/01-super-libc-architecture.md) · [`ai/libc-class/PROGRESS.md`](../PROGRESS.md)

> Fetch note: `libcxx.llvm.org`, `core-math.gitlabpages.inria.fr`, `man7.org` pages loaded directly;
> `gnu.org`, `sourceware.org` (including the 2.44 announcement and glibc home) and `lore.kernel.org`
> timed out from this environment, so their claims are cited from search-result snippets and the
> local glibc 2.44 source analysis. Re-verify those links when network access allows.
