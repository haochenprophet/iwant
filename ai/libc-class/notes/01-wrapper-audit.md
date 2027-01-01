# 01 — Wrapper and package audit for the super-libc campaign

Scope: `src/cstdio`, `src/cstdlib`, `src/ctime`, `src/ctype`, `src/string`, `src/wchar`,
`src/math` wrappers, `src/object/object_expr.cpp`, `src/libc`, and the associated wiring,
matrices, alias inventory, and validation scripts.

Snapshots and method:

- **Baseline** (called "HEAD" below): `2cab0347373cfde46f38bd45b0f6f1dfd9812586`, 2027-01-01 ~19:04 +08.
  Probes were built against a clean `git archive` copy at `/tmp/iwant_head` (reproducible, no repo writes).
- **R1** commit: `0689f54e` `Fix math abs overloads and wire math loader` (absorbed `abs` and `Cmath` loader fixes).
- **R2** commit: `d67df3f2` `Add typed libc registry values and resource handles` (the R2 files
  `libc_registry.*`, `libc_handles.*`, `libc_native.cpp`, `libc_auto.cpp`, `libc_suite.cpp`, etc. were
  uncommitted while this audit ran and were committed just before the report was finalized; R2 probes and
  line numbers were checked against the committed content).
- Environment: Linux x86_64, `g++` 15.2.0, Python 3.14; no Windows/zig run was possible here.
  “Verified” means a probe compiled/ran under `/tmp`; “static” means code inspection only.
- No file under `src/` or `doc/` was modified by this audit. Only this report was added.

Line-ref convention: refs without a prefix point at the current worktree (stable files unless marked
R2); `HEAD` refs are from the baseline snapshot. `tmp` probe paths are listed in §7.

## 0. Priority queue

| ID | Pri | Area | Finding | Status |
| --- | --- | --- | --- | --- |
| W1 | **P0** | math | 6 classes / 18 `_c` methods are defined as free functions, not `C<Class>::` members → undefined references when called | open (R2) |
| W2 | **P0** | cstdio | `getdelim` frees caller-owned buffer on empty EOF; `realloc` failure also frees it; `cap*2` overflow; `getline` inherits | open (R2) |
| W3 | **P0** | cstdio | `gets_c` passes hardcoded 65536 to `fgets` regardless of destination size → stack overflow | open (R2) |
| W4 | **P0** | wiring | Global `g_abs` defined by both cstdlib and math; global `g_exit` by both cstdlib and `global/g_code.i` → duplicate symbols in a full link | open (R2) |
| W5 | **P1** | math | `Cnan::nanl_c` returns `double`; `Cfpclassify`/`Csignbit` narrow type-generic macros to `double`; `fpclassify_c` misclassifies long double | open (R2) |
| W6 | **P1** | math | Package does not compile under the validation Object stub: 66 cpp lack `<math.h>/<cmath>`; `sha.h` needs `uint8/uint64/uint32` from real `object.h` | open (R2) |
| W7 | **P1** | math/inventory | 70 math `f`/`l` method names have no alias entry; 22 classes have only double forms; alias inventory is class-level only | open (R2) |
| W8 | **P1** | wiring | `src/libc` is not in `global/g_code.i`, `g_code_func.i`, `all/all_h_include.h`; `Clibc` has no loader; `libc_add_objects` is dead | open (R2) |
| W9 | **P1** | libc R2 | Registry accepts implicit conversions its thunks reject: `abs(true)`, `abs(uint)`, `abs(strlen("x"))`, `memcpy` string dest, `printf` bytes format → `find` succeeds, `invoke` fails | open (R2) |
| W10 | **P1** | expr | Integer literals containing `e/E` are parsed as real: `0x1e`, `0xdead`; causes wrong overload and `printf("%d", 0x1e)` output `0` | open (R2) |
| W11 | **P1** | libc | `printf` sample: 512-byte truncation (600-byte `%s` returns 511), lenient type coercions, writes to stdout, ignores `fwrite` result; `abs` narrows int/long double | open; R4/R5 planned |
| W12 | **P1** | validation | Linux gate uses `-include math.h` and skips 7 math files; no link probe for all wrappers; R2 suite does not cover W1/W2/W3/W5/W9 | open (R2) |
| W13 | **P2** | tests | 44 cstdio test mains have `#include ...int main` on one line (compile error); 4 masters use wrong `"all_h_include.h"` path; 3 cpp have no guarded main | open |
| W14 | **P2** | catalog | `libc_coverage.json` contradicts itself (275 vs 270 callable); README/plan still say math 61 and 10 missing; per-package class/callable semantics differ | open |
| W15 | **P2** | design | `Cmath` vs `Ccmath` duplicate masters; `Cctime` is both master and function; `Cdiv_c`’s `name` is `Cdiv`; `Cmath` invisible to inventory | open |
| W16 | **P2** | build | No Makefile for wchar/libc; Makefiles are stale templates; harnesses are Windows-only and hardcode `E:\github\iwant`; `harness_all` needs Linux fixes | open |
| W17 | **P2** | safety | Raw `gets`, `tmpnam`, `system`, process-exit, callbacks, variadics, static buffers and locale wrappers need generated flags/policy gating | open; R3/R5 |
| W18 | **P2** | cstdio | Custom wrappers have platform/errno edges (`fwide`/`ftrylockfile` Windows approximations; `asprintf`/`vasprintf` second pass unchecked; `vdprintf` short-write/`unsigned` cast) | open; unverified on Windows |
| W19 | — | fixed | `Cabs` float truncation and math loader were fixed in R1 (`0689f54e`); baseline harness was 5/6 in the stub before the fix | fixed |

---

## 1. Wrapper defects with evidence

### W1 (P0) — 18 math methods are free functions, not class members

In six math cpp files every `_c` definition omits `C<Class>::`; the header static members therefore
have **no definitions**. Calling them fails at link time:

| File | Lines | Methods |
| --- | --- | --- |
| `src/math/copysign.cpp` | 19, 24, 29 | `copysign_c`, `copysignf_c`, `copysignl_c` |
| `src/math/llround.cpp` | 19, 24, 29 | `llround_c`, `llroundf_c`, `llroundl_c` |
| `src/math/log2.cpp` | 19, 23, 27 | `log2_c`, `log2f_c`, `log2l_c` |
| `src/math/lrint.cpp` | 19, 23, 27 | `lrint_c`, `lrintf_c`, `lrintl_c` |
| `src/math/nexttoward.cpp` | 19, 24, 29 | `nexttoward_c`, `nexttowardf_c`, `nexttowardl_c` |
| `src/math/rint.cpp` | 19, 23, 27 | `rint_c`, `rintf_c`, `rintl_c` |

Verified on the baseline snapshot (probe `/tmp/probe_math_missing.cpp`, linked with all six cpp):

```text
undefined reference to `n_copysign::Ccopysign::copysign_c(double, double)'
undefined reference to `n_llround::Cllround::llround_c(double)'
undefined reference to `n_log2::Clog2::log2_c(double)'
undefined reference to `n_lrint::Clrint::lrint_c(double)'
undefined reference to `n_nexttoward::Cnexttoward::nexttoward_c(double, long double)'
undefined reference to `n_rint::Crint::rint_c(double)'
```

The same unqualified definitions are still present in R2. Because these files compile standalone as
free functions, a normal compile-only sweep does not catch this; a call/link test does.

Fix: prefix each definition with `C<Class>::`; add a per-package "link every static `_c`" probe (or a
generated thunk table that references every method) to the validation gate.

### W2 (P0) — `getdelim` frees caller memory, overflow, incomplete cleanup

`src/cstdio/getdelim.cpp` (custom POSIX `getdelim` replacement):

- `:55` — `if (len == 0 && ch == EOF) { free(line); *lineptr = nullptr; *n = 0; return -1; }`.
  If the caller supplied a stack/static/already-owned buffer, this is an invalid `free`; if the caller
  supplied a heap buffer it still changes ownership unexpectedly.
- `:48` — on `realloc` failure it calls `free(line)` even when `line` came from the caller.
- `:45-47` — `cap * 2` is unchecked; a caller-supplied `*n > SIZE_MAX/2` can wrap to a small allocation.
- `:29` — invalid arguments return `-1` without setting `errno`.
- `Cgetline::getline_c` (`src/cstdio/getline.cpp:25`) delegates, so it inherits all of this.

Verified on baseline with ASan (`/tmp/probe_getdelim.cpp`, empty `tmpfile()`, stack buffer `char buf[32]`
with `p = buf`, `n = sizeof buf`):

```text
ERROR: AddressSanitizer: attempting free on address which was not malloc()-ed
  #1 n_getdelim::Cgetdelim::getdelim_c(...) /tmp/iwant_head/src/cstdio/getdelim.cpp:55
  ... 'buf' (line 8) <== Memory access at offset 96 is inside this variable
```

The current tree still contains the same code (`getdelim.cpp:48,55`).

Fix: own the buffer only after allocating it in the wrapper; on EOF/error leave a caller-provided
`*lineptr`/`*n` untouched (glibc does not free it on empty EOF); never `free` a caller buffer on
`realloc` failure; guard `cap > SIZE_MAX/2`; set `EINVAL` for null arguments; add empty-stream and
preallocated-buffer ASan cases.

### W3 (P0) — `gets_c` ignores destination size

`src/cstdio/gets.cpp:4` defines `CGETS_BUFSIZE 65536`; `:33` calls `fgets(str, CGETS_BUFSIZE, stdin)`.
No destination capacity is passed, so an 8-byte caller buffer receives up to 65535 bytes.

Verified on baseline with ASan (`/tmp/probe_gets.cpp`, `char buf[8]`, 45-byte input):

```text
ERROR: AddressSanitizer: stack-buffer-overflow
  WRITE of size 45 ... 'buf' (line 4) <== Memory access at offset 40 overflows this variable
```

Fix: `gets` has no safe ABI; keep it out of the interpretable/callable set (flag `unsafe`) or replace with an
explicit `(char* dst, size_t cap)` adapter that returns an error on truncation. Do not claim “bounded”
without a caller capacity.

### W4 (P0) — duplicate global symbols in a full link

`src/cstdlib/cstdlib_g_code.i:6` defines `Cabs g_abs;` and `src/math/math_g_code.i:5` defines another
`Cabs g_abs;` (different namespaces/classes, same unqualified global symbol). `src/cstdlib/cstdlib_g_code.i:17`
defines `Cstdlib_exit g_exit;`, while `src/global/g_code.i:29` defines `Cexit g_exit;`; `global/g_code.i`
is included by `src/object/object.cpp:4`, so both are in a full object build.

Verified by compiling the two master TUs with real `object.h` and inspecting symbols:

```text
$ nm -C /tmp/cstdlib_master_real.o | grep -E ' g_abs$| g_exit$'
0000000000000540 B g_abs
0000000000003f00 B g_exit
$ nm -C /tmp/math_master_real.o | grep -E ' g_abs$| g_cmath$'
0000000000000000 B g_abs
0000000000003480 B g_cmath
```

`g_iwant` is likewise defined in `src/global/g_code.i:39` and `src/iwant/iwant_g_code.i:5` (if `src/iwant` is linked).
The full framework link was not run here; `ai/libc-class/notes/00-study-lessons.md:793-797` reports a
pre-existing full `src/object` build blocker (`src/path/path.h` duplicate `list(char*)` overload; **needs
measurement**). The duplicate-symbol failure is therefore **static + object-symbol verified, full-link not
executed**. `src/cstdlib/Makefile:5` explicitly compiles both cstdlib and math cpp, so even the package
Makefile target would hit `g_abs`.

Fix: give package globals unique names (e.g., `g_stdlib_abs`, `g_stdlib_exit`) or put them in package
namespaces/static storage and expose via an accessor; add a link gate that compiles `object.cpp` + all package
masters (with real or shadow `object.h`) and checks duplicate symbols.

### W5 (P1) — return-type / type-generic narrowing in math

- `Cnan::nanl_c` is declared `static double nanl_c(...)` at `src/math/nan.h:16` and defined
  `double Cnan::nanl_c(...)` at `src/math/nan.cpp:29`; C `nanl` returns `long double`. Verified
  `/tmp/probe_nanl_type.cpp`: `sizeof(Cnan::nanl_c("0"))=8`, `sizeof(nanl("0"))=16`. Fix header/cpp to
  `long double` and add a static type assertion against the C declaration.
- `Cfpclassify::fpclassify_c(double)` (`src/math/fpclassify.h:14`, `src/math/fpclassify.cpp:19-22`) and
  `Csignbit::signbit_c(double)` (`src/math/signbit.h`) narrow C’s type-generic macros. Verified
  `/tmp/probe_fpclassify.cpp`:

  ```text
  fpclassify long double 1e400L: wrapper=1 native=4  (FP_INFINITE vs FP_NORMAL)
  fpclassify long double 1e-400L: wrapper=2 native=4 (FP_ZERO vs FP_NORMAL)
  ```

  Fix: overload float/double/long double (or take `long double` and dispatch by original type), mirroring
  `Cabs`; add tests with `long double` values outside double range.
- `Cabs` was the known example: baseline `src/math/abs.cpp:24-37` called unqualified `abs(x)`.
  Verified on the validation stub: `Cabs::abs_c(-2.5)` printed `2.000` (truncated via `int abs(int)`);
  with real `object.h` (which includes `<math.h>`) the same baseline compiled to `2.500` because C++
  `<math.h>` overloads are visible. The bug is therefore include-order/environment dependent, and the
  validation stub is exactly an environment where it truncates. R1 commit `0689f54e` changed these to
  `std::abs`/`std::fabs` (`src/math/abs.cpp:21-39`); current source is fixed.

### W6 (P1) — math depends on transitive includes and real `object.h`

66 of 67 math cpp files have no `<cmath>`/`<math.h>` (only `abs.cpp` currently does; grep
`src/math/*.cpp`), and none of the math headers include `<math.h>`. They compile only because
`src/object/object.h:18` includes `<math.h>`. Under the minimal stub (`ai/cstdio-class/validation/stub/object/object.h`
does not include math), compiling math gives many errors, e.g. `src/math/nan.cpp:21` “`nan` was not declared”,
`src/math/acos.cpp:21` “`acos` was not declared”. In addition, `src/math/sha.h:19-22` uses `uint64`/`uint8`/`uint32`,
which come from `src/object/object_def.h:29-31`, not from the stub.

This is a direct violation of AGENTS.md §2.9 (headers self-sufficient) and explains why math was never in
`build_all.ps1`; the current Linux gate works around it with `-include math.h` (`libc_check.py:68`) and skips
the crypto/utility files (`libc_check.py:75`). Fix: include the standard header in every math header/cpp that
uses it (or provide a small `math_defs.h` with explicit `uint8`/`uint64` typedefs) and drop the `-include`
workaround; then math can be compiled by both the stub and real builds.

### W7 (P1) — 70 f/l method names are not aliases; uneven f/l coverage

Math has 133 declared `_c` methods across 60 function classes. 70 of those methods are `f`/`l` variants
(e.g., `acoshf_c`, `cbrtl`, `erfcf`, `nanl`, `truncl`), but the alias inventory only records one class-level
alias per class (`acosh`, `cbrt`, …). Consequently:

- names such as `acoshf`, `acoshl`, `cbrtf`, `erfcf`, `nanf`, `nanl`, `truncf`, `truncl` are **not resolvable
  by alias**, even though the methods exist;
- 22 classes have only a double implementation (`acos`, `asin`, `atan`, `atan2`, `cos`, `cosh`, `exp`,
  `fabs`, `floor`, `fmod`, `fpclassify`, `frexp`, `ldexp`, `log`, `log10`, `pow`, `signbit`, `sin`, `sinh`,
  `sqrt`, `tan`, `tanh`; `fpclassify`/`signbit` are type-generic macros and are covered in W5), while other
  classes have `f`/`l` variants; coverage is inconsistent.

`ai/cstdio-class/libc_aliases.json` reports 281 entries / 270 callable entries / 269 distinct callable aliases;
the 339 distinct C names noted in `libc_coverage.json:252-255` include these 70 method-only names. Fix: index
aliases at method level (or generate a `C<name>` class per C symbol), and decide explicitly which f/l variants
are implemented vs described-only.

### W17 (P2) — raw wrappers that must be flagged/gated, not silently exposed

These wrappers are correct C passthroughs but unsafe or stateful as interpreted calls:

- unbounded/unsafe: `gets` (`src/cstdio/gets.cpp`), `tmpnam` (`src/cstdio/tmpnam.cpp`), `system`
  (`src/cstdlib/system.cpp`), `strcpy`/`strcat`/`sprintf`/`vsprintf`/`scanf` families, `printf` `%n`;
- process/lifetime: `exit` (`src/cstdlib/exit.cpp`), `_Exit`, `quick_exit`, `abort`, `atexit`, `at_quick_exit`;
- callbacks: `qsort`/`bsearch` (`src/cstdlib/qsort.cpp`, `bsearch.cpp`), `atexit`, `at_quick_exit` — C++
  exceptions through a C callback are UB/terminate, and `qsort` with a null/invalid comparator is UB;
- stateful/static buffers: `strtok`, `strerror`, `ctime`/`asctime`/`gmtime`/`localtime`, `rand`/`srand`,
  `getenv`, `tmpnam`;
- locale-sensitive: `strcoll`, `strxfrm`, narrow/wide `ctype`, `strftime`, `mktime`;
- UB preconditions: `abs(INT_MIN)`, `div`/`ldiv`/`lldiv` with zero divisor, overlapping `memcpy`,
  `memcpy`/`memmove` with null pointers and `n == 0` (current `thunk_memcpy` passes `dst.data()`/`src.data()`,
  which can be null for empty vectors; `src/libc/libc_native.cpp:41`).

The R2 `LibcSignature` flags (`libc_flag_unsafe`, `_process`, `_stateful`, `_locale`, `_wide`, …) are the right
home for this; generate the flags from wrapper/catalog metadata rather than hand-setting only 5 samples.

### W18 (P2) — custom cstdio wrapper edges (platform/unverified)

- `Cfwide::fwide_c` on Windows returns `mode` instead of the actual orientation/result (`src/cstdio/fwide.cpp:22-31`);
  `fwide(stream, 0)` should report the current orientation and a nonzero mode should orient the stream.
- `Cftrylockfile::ftrylockfile_c` on Windows calls blocking `_lock_file` and always returns 0
  (`src/cstdio/ftrylockfile.cpp:26-34`), so it blocks instead of failing when already locked.
- `Casprintf`/`Cvasprintf` ignore the second `vsnprintf` return and allocate with raw `malloc`
  (`src/cstdio/asprintf.cpp:33-39`, `src/cstdio/vasprintf.cpp:33-37`); output ownership must be documented
  and freed via `Cfree` in the libc layer.
- `Cvdprintf` casts `needed` to `unsigned int` on Windows and returns `-1` on any short write without
  distinguishing `EINTR`/partial write (`src/cstdio/vdprintf.cpp:37-46`).
- `Cswscanf`/`Cvswscanf` emulate missing MSVCRT `vswscanf` via a wide-oriented `tmpfile` and `vfwscanf`
  (`src/cstdio/swscanf.cpp:29-40`, `src/cstdio/vswscanf.cpp:25-33`); behavior/errno is platform-specific
  and **needs Windows measurement**.

Fix: document these as platform approximations, add Windows tests where possible, set/check `fwrite`/`write`
returns in the adapters, and never expose raw `asprintf` pointers to the interpreter.

### W13 (P2) — guarded test mains are broken in 44+ files

Verified with the same pattern (`#include "hdr.h"int main`): GCC errors with
`#include expects "FILENAME" or <FILENAME>`. Counts across wrapper packages:

| Package | same-line `#include ...int main` | wrong `"all_h_include.h"` path | no test guard/main |
| --- | ---: | ---: | ---: |
| cstdio | 44 (`clearerr`…`vsscanf` list) | 1 (`cstdio.cpp:31`) | 0 |
| cstdlib | 0 | 1 (`cstdlib.cpp:30`) | 0 |
| ctime | 0 | 0 | 0 |
| ctype | 0 | 1 (`ctype.cpp:29`) | 0 |
| string | 0 | 0 | 1 (`cstring.cpp`) |
| wchar | 0 | 0 | 1 (`cwchar.cpp`) |
| math | 0 | 1 (`cmath.cpp:28`) | 1 (`_math.cpp`) |

Additional points: 12 files still use old-style `#include INCLUDE_ALL_H` / `WHERE_I;`; the guarded mains are
placeholders that only print, not tests; `ABS_TEST` is defined in both `src/cstdlib/abs.cpp` and
`src/math/abs.cpp` (if built with `-DABS_TEST=1`, two `main`s collide). Fix the newline/paths, add the missing
guards, and keep real checks in the external harnesses (or generate per-wrapper test mains).

### W19 (fixed in R1) — baseline `Cabs` and math loader

At 2cab0347 the baseline libc sample failed `abs real overload` under the validation stub:
`LIBC pass=5 fail=1` (`/tmp/libc_head_test`); after R1 `0689f54e` it is 6/6. The math loader was added in
`src/math/_math.cpp:10-13` and `src/global/g_code_func.i:83`; current R2 `CMATH_LOADER pass=1 fail=0`
(see `ai/libc-class/validation/cmath_loader_test.cpp`). Note the loader is now on **both** `Cmath` and
`Ccmath` (`src/math/cmath.cpp:19-22`); both call `math_add_objects`, which is idempotent via `addMe` but
duplicates the master concept (see W15).

---

## 2. Package wiring, counts, and catalog staleness

### 2.1 Measured wrapper/alias counts (baseline snapshot; verified against current source)

Command used for the table: Python regex over `src/<pkg>/*.h/*.cpp` + `ai/cstdio-class/libc_aliases.json`
(method count is header-declared `static *_c`; "qualified defs" counts definitions with `C<Class>::`):

| Package | Class headers | Function classes | Declared static `_c` | Qualified defs | Alias entries | Callable aliases | Missing static |
| --- | ---: | ---: | ---: | ---: | ---: | ---: | ---: |
| cstdio | 89 (88 + `Ccstdio`) | 88 | 88 | 88 | 89 | 88 | 1 (`Ccstdio`) |
| cstdlib | 39 (38 + `Ccstdlib`) | 38 | 38 | 38 | 39 | 38 | 1 (`Ccstdlib`) |
| ctime | 10 | 10 | 10 | 10 | 10 | 10 | 0 |
| ctype | 33 (32 + `Cctype`) | 32 | 32 | 32 | 33 | 32 | 1 (`Cctype`) |
| string | 23 (22 + `Cstring`) | 22 | 22 | 22 | 23 | 22 | 1 (`Cstring`) |
| wchar | 21 (20 + `Cwchar`) | 20 | 20 | 20 | 21 | 20 | 1 (`Cwchar`) |
| math | 67 (60 functions + 7 non-functions) | 60 | 133 | 115 | 66 | 60 | 6 (`Ccmath`, `Ccrc`, `Cmd5`, `Crsa`, `Csha`, `Csum`) |
| **Total** | **282** | **270** | **343** | **325** | **281** | **270** | **11** |

- **18** declared methods have no class-qualified definition (W1); so 343 declared = 325 linkable + 18 broken.
- **270 callable entries = 269 distinct callable aliases**; the only duplicate alias within the 7 packages is
  `abs` (`cstdlib/Cabs`, `math/Cabs`).
- **12 non-callable classes** if class headers are counted directly: the 11 missing above plus `Cmath`
  (`src/math/_math.h:11-20`, no `my_init`, so the inventory omits it; it has a loader since R1).
- **70 method-only C names** (math f/l variants) are not aliases (W7).
- ctime’s `Cctime` is both the `ctime()` function class and the package loader
  (`src/ctime/ctime.h:7-16`, `src/ctime/ctime.cpp:20-28`), so it is “callable” and “master” at once.
- `math` loader (`math_g_code_func.i`) adds 64 objects (60 callable + `Ccmath`, `Ccrc`, `Cmd5`, `Csha`);
  `Crsa`/`Csum` are in the catalog and headers but not in the loader.

Cross-package alias duplicates outside the inventory: a scan of all `my_init` aliases also finds
`printf` (keywords `CKprintf` vs cstdio `Cprintf`), `exit` (command/`Cexit`, keywords/`CKexit`, cstdlib/
`Cstdlib_exit`), `time` (keywords/`CKtime`, ctime/`Ctime`), `remove` (keywords/`CKremove`, cstdio/`Cremove`),
`string` (keywords/`CKstring`, string/`Cstring`) and many keyword-package aliases. `alias_inventory.py`
covers only the 7 wrapper packages, so these are invisible to the current duplicate check; the resolver
needs header/package pinning for all of them (plan §4.4).

### 2.2 Global/loader/all-header/Makefile/validation status (current R2, `d67df3f2`)

| Package | Master in `src/global/g_code.i` | Loader in `g_code_func.i` | `all/all_h_include.h` | `src/<pkg>/Makefile` | Main validation | Matrix |
| --- | --- | --- | --- | --- | --- | --- |
| cstdio | `extern Ccstdio g_cstdio` (:6) | `g_cstdio` (:77) | all headers | yes | `harness_all`/`harness_main` (Windows `.ps1`), 47/0 Linux-adapted | `cstdio_matrix.json` (88, 82 checked + 6 link-only) |
| cstdlib | `extern Ccstdlib g_cstdlib` (:7) | `g_cstdlib` (:78) | all headers | yes | `harness_all` | `cstdlib_matrix.json` (39 incl. master) |
| ctime | `extern Cctime g_ctime` (:8) | `g_ctime` (:79) | all headers | yes | `harness_all` | `ctime_matrix.json` (10) |
| ctype | `extern Cctype g_ctype` (:9) | `g_ctype` (:80) | all headers | yes | `harness_all` | `ctype_matrix.json` (32) |
| string | `extern Cstring g_string` (:10) | `g_string` (:81) | all headers | yes | `harness_all` | `string_matrix.json` (22) |
| wchar | `extern Cwchar g_wchar` (:11) | `g_wchar` (:82) | **only `cwchar.h`** (`all_h_include.h:2999`) | **missing** | `harness_all` (9 of 20 exercised) | `wchar_matrix.json` (20/108) |
| math | `Cmath g_math` (:44; also `Ccmath g_cmath` in package) | `g_math` (:83, R1; plus `math_add_objects` via `Ccmath`) | all math headers incl. `_math.h` | yes (stale, duplicates math) | R2 `libc_check.py` (all math cpp except 7, `-include math.h`); fake loader probe | **no matrix** (`libc_coverage.json:52` `"matrix": null`, no `ai/math-class/`) |
| libc | **missing** | **missing** | **missing** | **missing** | R2 `libc_check.py` (`LIBC_SUITE 73/0`, loader 1/0) | `libc_signature_matrix.json` (5 entries) |

`src/global/g_code.i` has no `extern Clibc g_libc`; `g_code_func.i` has no `g_libc` and no `libc_add_objects`
call. `src/libc/libc_g_code_func.i:3-6` defines `libc_add_objects(Object*)`, but `Clibc` has no
`add_global_objects` method (`src/libc/libc.h:8-23`), so the loader is dead code. Plan Phase 2 acceptance
(“`Object::add_global_objects()` 后能按 alias 找到所有已装载函数”) is therefore **not met for libc**; it only
works when the caller manually does `root.addMe(&libc)` as in `ai/libc-class/README.md`.

Caution for wiring libc later: `Object::add_global_objects(Object*)` is **non-virtual** and calls global
`add_objects(p)` (`src/object/object.h:263`, `src/object/object.cpp:286-289`). A package master with no
override (e.g., `Clibc`, or `Cmath` before R1) would recurse through `add_objects` when invoked that way.
R1 added `Cmath::add_global_objects` (`src/math/_math.cpp:10-13`); if `Clibc` is added to `g_code_func.i`,
it needs the same method, or `Object::add_global_objects` should be made virtual/dispatched via a loader table.

`src/all/all_h_include.h` also does not include `wchar/wchar_all_h_include.h` or any of the 20 wchar function
headers; only `wchar/cwchar.h` is present. `wchar_g_code.i` includes them for its own translation unit, so
the full build may work, but users of `all_h_include.h` cannot see `Cwcslen`/`Cwcscpy`/… without extra
includes. Add the wchar headers to the generator/manual list, and add `libc/` headers once wired.

Makefiles are similarly off the campaign path: `src/Makefile:5` (driven by `build.sh:10`) compiles
`math/*.cpp + file/*.cpp + code/*.cpp + …` and therefore omits
`cstdio/cstdlib/ctime/ctype/string/wchar/libc`; `src/wchar/Makefile` and `src/libc/Makefile` do not exist;
the per-package Makefiles are template copies with hardcoded source globs (e.g. `src/cstdlib/Makefile:5`
compiles both cstdlib and math cpp → W4; `src/math/Makefile:5` compiles `*.cpp` and `../math/*.cpp` twice);
and no Makefile target was used for the new libc sources. This is W16.

Global symbol collisions are covered in W4. `g_code.i` currently declares/defines 68 global names
(6 `extern` package masters + 62 definitions); the only within-scope duplicate names are `g_abs` and
`g_exit` (plus `g_iwant` outside scope).

### 2.3 Matrix and catalog staleness

| Asset | Issue | Evidence |
| --- | --- | --- |
| `ai/cstdio-class/libc_coverage.json` | Internal contradiction: `:230` says “281 entries (275 callable)”; `:252-255` says 270 callable / 269 distinct; measured **270 callable entries / 269 distinct aliases**. | `alias_inventory.py` output above; note line 230 stale from earlier wording. |
| `doc/cstdio-class/02-libc-classization-plan.md` | `:115` says 61 function classes; `:126-128` says 10 missing and lists `Cmath` but not `Cwchar`/`Ccmath`; `:138` says cstdlib 39/39 callable; `:143` says math 61 callable. Measured: math **60** callable + 7 non-functions; 11 missing per JSON; cstdlib 38 callable + master. | Count table §2.1; `libc_coverage.json:48-53` already corrected math to 60. |
| `ai/cstdio-class/README.md` | `:23` still says “61 函数类 / 67 类”; `:18` cstdlib 39/39; `:21` string is no longer stale (wired). | Count table; README `:23`. |
| `ai/string-class/README.md` | `:22` still says `Cstring` “尚未接入 `src/global/g_code.i` 的全局装载链”; it is wired (`global/g_code_func.i:81`). | README line 22. |
| `libc_coverage.json` classes/callable semantics | cstdio/ctype/string exclude the master; cstdlib/ctime/wchar/math include master/utility classes. cstdlib says 39/39 callable while alias inventory lists `Ccstdlib` as missing; math says 67/60 including `Cmath`/utilities. | JSON lines 5-53; alias inventory. |
| Matrices vs behavior coverage | `cstdlib_matrix` marks all 39 checked, including lifecycle/process functions that an in-process harness cannot execute; `wchar_matrix` marks 20 `checked-core` while `harness_all` exercises 9; `ctime` all 10 are covered; `string` all 22 are covered; `cstdio` 82 checked + 6 link-only (`getwchar`, `putwchar`, `vwprintf`, `vwscanf`, `wprintf`, `wscanf`). | `harness_all.cpp` check list; matrix files. |
| `ai/cstdio-class/tools/alias_inventory.py` | `PACKAGES` (`:19`) excludes `libc`; regexes (`:23-26`) require `my_init` and take one alias per cpp (misses `Cmath` in `_math.cpp`); `:46-51` reads header declarations but never checks cpp definitions/linkability (so W1 is reported `callable`); `:64-66` uses “has any static declaration” as callable; `:73` only checks aliases within these 7 packages. `--check` currently passes. | Script lines; `--check` output `aliases=281 missing=11`; 18 broken defs + 70 method-only names not represented. |
| `ai/libc-class/libc_signature_matrix.json` | Now 5 entries / tests 73 (R2); not generated from/cross-checked against the wrapper catalog. `Cabs` provenance is still wrong in the sample: both `stdlib.h` int and `math.h` real thunks use `math/abs.h` (`src/libc/libc_native.cpp:6,139-156`). | matrix; native includes. |

Recommended canonical definitions to put in a small `ai/cstdio-class` data schema and generator:
`classes` = all class headers (or explicitly “function wrappers” vs “masters/utilities”),
`function_wrappers`, `callable_aliases`, `distinct_callable_aliases`, `method_names`, `method_only_names`,
`unlinkable_methods`, `duplicate_aliases` (or qualified), and `loader_objects`. Then regenerate coverage,
README rows, plan numbers, and the libc catalog from one source.

---

## 3. `src/object/object_expr.cpp` audit

Baseline at 2cab0347; R2 added `cexpr_uint`/`cexpr_bytes`/`cexpr_handle`, `outputs`, and `typeName()`
(`src/object/object_expr.h:10-72`) but did not fix the parser issues below.

- **W10 (P1) hex integer misclassification** — `src/object/object_expr.cpp:167-192` (current; baseline
  `:148-173`): `bool integer = token.find_first_of(".eE") == std::string::npos` (`:176`). Any hex literal
  containing `e`/`E` is treated as real. Verified `/tmp/probe_expr.cpp`:

  ```text
  abs(0x1e)   argtype=real r=30.000000
  abs(0x1E)   argtype=real r=30.000000
  abs(0xdead) argtype=real r=57005.000000
  abs(0x10)   argtype=int  i=16
  abs(1e3)    argtype=real r=1000.000000
  ```

  End-to-end on baseline (`/tmp/probe_libc_expr.cpp`): `printf("%d", 0x1e)` produced `0` (should be `30`);
  `abs(0x1e)` selected the real overload. Current R2 still has the same line; fix by trying `strtoll` first
  with full-token consumption (and explicit 0x/0 prefixes), or tokenizing integer/real separately; then
  test `0x1e`, `0xdead`, `0X1E`, `1e3`, `0x1p4`, `010`, `-0x1e`.
- **W9 (P1) R2 coercion mismatch between `find`/`can_call_expression` and thunks** — `type_accepts`
  (`src/libc/libc_registry.cpp:175-208`) accepts uint/bool/handle for int, bytes for string and vice versa,
  but `thunk_abs` only accepts `libc_int`/`libc_real` (`src/libc/libc_native.cpp:139-156`), `thunk_memcpy`
  requires `args[0].type == libc_bytes` (`:35`) and `thunk_printf` requires `libc_string` (`:128`). Verified
  with `/tmp/probe_r2.cpp` and `/tmp/probe_r2_expr.cpp` on R2:

  ```text
  abs(bool true)              find=1 rc=-1 status=-1 err=0
  abs(uint 7)                 find=1 rc=-1 status=-1 err=0
  memcpy(string dest, ...)    find=1 rc=-1 status=-1 err=0
  printf(bytes format, ...)   find=1 rc=-1 status=-1 err=0
  expr abs(strlen("xyz"))     rc=-1 status=-1 err=0   (strlen returns cexpr_uint)
  expr abs(true)              rc=-1 status=-1 err=0
  ```

  This is also an R2 regression for nested calls: baseline `from_libc` converted uint to `cexpr_int`, so
  `abs(strlen("x"))` worked; R2 preserves `cexpr_uint`, and `thunk_abs` rejects it. Fix: perform canonical
  coercion in one place (registry pre-coercion or all thunks using `asInt()`/`asReal()`/`asStringLike()`),
  and make `can_call_expression`/`find` and `invoke` consistent; add tests for accepted-conversion cases.
  Note `can_call_expression` currently returns true for these rejected cases.
- **R2 `printf` sample status** — `format_printf_sample` (`src/libc/libc_native.cpp:50-120`) keeps the fixed
  512-byte buffer (`:81,113-115`); verified on R2:

  ```text
  printf("%s", 600 'b')  -> outlen=511, value=511 (expected 600)
  printf("%u", -1)       -> "4294967295" (fixed by R2 asUInt; baseline produced "0")
  printf("%d", "abc")    -> outputs "0" (asInt default; no variadic type check)
  printf("%s", 42)       -> outputs "" (asString default; no variadic type check)
  ```

  `thunk_printf` writes to `stdout` and ignores `Cfwrite::fwrite_c`’s return
  (`src/libc/libc_native.cpp:131-136`); `result.status` remains 0 even if the write fails. R4 should replace
  this with `ClibcFormat`, size exactly (query length or `max_output`), reject/handle `%n`, `*`, positional,
  `z/t/j` and unsupported conversions explicitly, and route output through a handle/sink. `thunk_printf` also
  interleaves with test output in R2 (`LIBC_SUITE` output shows `42:ok`, etc.) — capture-by-default is needed
  for deterministic gates.
- **`abs` narrowing in R2** — `thunk_abs` still casts `(int)args[0].i` and `(double)args[0].r`
  (`src/libc/libc_native.cpp:143-154`). Verified on R2:

  ```text
  abs(9999999999)              -> 1410065407 (int truncation)
  abs(-1.0000000000000000001L) -> 1.000 (long double narrowed to double)
  ```

  R3 generated bindings should use typed overloads/range checks (int vs long long vs long double) and bind
  `stdlib.h` int `abs` to `cstdlib/Cabs` and real `abs` to `math/Cabs`/`fabs`; reject out-of-range integer
  conversion rather than silently truncating.
- **Parser boundaries** (current `object_expr.cpp`):
  - `parse_position` uses `std::atoi` on the digit substring (`:203`), so huge `$N` overflows
    implementation-defined `int`; use `strtoll` + range check and cap to a reasonable positional budget.
  - `parse_string` (`:110-165`) handles only a subset of C escapes (no octal, `\u`/`\U`; unknown escapes drop
    the backslash; `\x` consumes at most two digits). If the scanner is meant to parse C text, align or reject
    explicitly.
  - `parse_number` uses `std::strtod` (`:172`), which is locale-sensitive for the decimal point; expression
    parsing should be locale-independent (or documented to require the C locale).
  - No recursion/nesting/argument-count/output budget; `parse_primary` → `parse_call_tail` recurses without a
    limit. Add explicit depth/arg/total-output budgets before passing untrusted text (plan R6/R8).
  - `eval_call_expression` discards the parser error text (only `EINVAL` is stored) and `eval_node` searches
    `self->family` linearly with two passes (`:347-381`); ambiguity between two dispatchers is resolved by
    list order, not by header/package/candidate report. The plan’s alias hash/AC index is still absent.
- **Documented boundaries** (not defects against the current plan): no variables/arithmetic/member access/
  array index; `$1`/`${1}` are expression placeholders, not printf `%n$`; `printf` positional formats are not
  implemented.

---

## 4. `src/libc` and `ai/libc-class` validation vs the plan

### 4.1 Baseline (2cab0347) sample defects (for the record)

The original 5-signature sample (`src/libc/libc.cpp` at HEAD, ~249 lines) had:

- `strlen` matrix/README claimed string|bytes, but the registry signature allowed only `libc_string`
  (`libc.cpp:147`); the bytes branch in `thunk_strlen` (`:15-19`) was unreachable and would pass a
  non-NUL-terminated buffer to `strlen` if reached.
- `memcpy` copied a fixed `dst` then `dst.resize(n)` (`:34-37`), returning a truncated buffer rather than the
  destination; `n == 0` could pass null pointers to `memcpy` (`:35`).
- `printf` sample: fixed 512-byte buffer and clamp (`:73-105`), no variadic type checking (`%u` of `-1` →
  `0` because `LibcValue::makeInt` only sets `i`; `%d` of a string → `0`; `%s` of an int → empty), writes to
  `stdout` (`:120`) and ignores `fwrite` status; only `%d/%i/%u/%ld/%lld/%f/%g/%e/%E/%s/%c/%%`.
- `abs` int/real overloads both called math `Cabs`; int cast `(int)` and real cast `(double)` truncated
  (`:130-141`); baseline `abs(-2.5)` returned `2.0` in the stub (5/6 harness).
- `createerrno` capture; unknown alias returned `-1` with `err=0`; `find` was linear and only matched one
  `arg0_type`; no return types/param types/out-params/flags/handles; no `LibcContext`.
- No `Clibc` loader/global wiring; `libc_g_code_func.i` dead.

### 4.2 R2 state (`d67df3f2`)

Verified by running `python3 ai/libc-class/validation/libc_check.py` (~19:25 +08) in the concurrent worktree:

```text
LIBC_SUITE pass=73 fail=0
CMATH_LOADER pass=1 fail=0
libc validation: PASS
```

R2 has added: typed `LibcValue` (`void/int/uint/real/bool/string/bytes/handle`), `LibcParam`
(type/mode/name), `LibcSignature` (header/package/category/flags/ret_type/params/variadic/thunk),
`LibcContext`, `LibcResult.outputs`, `ClibcHandles` (FILE*/memory/external/owned/closed, destructor cleanup),
scored overload resolution, `find_all`, `describe`/`list` (text/JSON), `Clibc` expression conversion with
uint/bytes/handle, and shared `Cexpr_value` extensions (`src/libc/libc_registry.h`, `libc_handles.h`,
`libc_bindings.h`, `libc_native.cpp`, `libc_auto.cpp`, `object_expr.h`). This matches the plan’s L3 direction
well and should be preserved.

Remaining R2 gaps/defects:

1. **Coercion vs thunk mismatch / nested `abs(strlen)` regression** (W9) — see §3.
2. **`libc_auto.cpp` empty** (`src/libc/libc_auto.cpp:1-14`): no generated coverage yet; only 5 native
   signatures. R3 generator is the critical path for the 270 aliases / 339 names.
3. **`printf` sample still fixed 512 / lenient / stdout / ignored write** (W11); R4 scheduled, but currently
   a “tested” printf path violates its own expected return semantics.
4. **`abs` narrowing** (W11) and provenance (stdlib int bound to math Cabs) — R3 bindings should fix.
5. **Linear registry scan** (`find` loops all sigs, `libc_registry.cpp:258-284`); okay for 5 entries, needs
   alias index/hash once R3 fills the catalog.
6. **No global wiring** (W8): `Clibc` is not in `global/g_code.i`/`all_h_include.h`; `Clibc` has no
   `add_global_objects`; `libc_add_objects` dead. If wired, respect the non-virtual
   `Object::add_global_objects` recursion trap (§2.2).
7. **`build.ps1` is Windows-only/stale in scope** (`ai/libc-class/validation/build.ps1:14-27` was updated in
   `d67df3f2` to include `libc_registry.cpp`, `libc_handles.cpp`, `libc_native.cpp`, `libc_auto.cpp`, but it
   still builds the old 6-check `harness.cpp` rather than `libc_suite.cpp` and hardcodes
   `$root = 'E:\github\iwant'` (`:3`); no Windows run was possible in this audit). The README still lists it
   as the Windows build script.
8. **Linux gate workarounds**: `libc_check.py:68` passes `-include math.h`; `:75` skips `cmath.cpp`, `crc.cpp`,
   `md5.cpp`, `rsa.cpp`, `sha.cpp`, `sum.cpp`, `_math.cpp`; it does not link all 363 wrapper methods and its
   suite does not call the 6 broken math classes, `nanl_c`, `fpclassify_c`, `getdelim`, `gets`, or the
   `find`-accepted/thunk-rejected cases. It also has no `ai/math-class` matrix/loader probe on real math
   objects (`cmath_loader_test.cpp` uses a fake `math_add_objects`, lines 7-13).
9. **Plan acceptance not met**: Phase 0/1 catalog is still hand-maintained; Phase 2/3 require alias index,
   Aho-Corasick scanner, report/execute modes, allowlist, resource handles for FILE*/malloc, and
   format/scan engines. Current state: L1 wrappers (with W1/W5/W6/W7 defects), L2 loaders (6+math; libc absent),
   L3 R2 partial, L4 parser only (no scanner/AC/policy/CLI). No `gen_libc_registry.py` exists yet in
   `ai/libc-class/tools/` (directory absent).

### 4.3 Validation assets inventory

| Asset | State |
| --- | --- |
| `ai/libc-class/validation/libc_check.py` | R2 Linux gate (committed in `d67df3f2`); builds suite + loader probe; `--asan`/`--debug` options exist (not run in this audit); `-include math.h`, `skip_math` workarounds; shadow include root excludes `debug`. |
| `ai/libc-class/validation/libc_suite.cpp` | 73 checks (values, handles, registry, overload, errno, describe/list, expression, shared Cexpr, Cabs). Missing W1/W2/W3/W5/W9 cases. |
| `ai/libc-class/validation/cmath_loader_test.cpp` | 1 check; fake `math_add_objects`, idempotency only. |
| `ai/libc-class/validation/harness.cpp` | Old 6-check sample; passes after R1 abs fix; not run by `libc_check.py`; `build.ps1` still builds it. |
| `ai/libc-class/validation/build.ps1` | Windows build; R2 sources added in `d67df3f2`, but old harness and hardcoded E:\ path remain; not run here. |
| `ai/cstdio-class/validation/harness_all.cpp` | 47/47 pass on Linux after temporary `/tmp` patch (`+<fcntl.h>`, `-DO_BINARY=0`); original fails to compile on Linux (`:412`). No math/libc. |
| `ai/cstdio-class/validation/harness_main.cpp` | cstdio 91 assertions (history: Windows zig); uses `#ifdef WINDOWS_OS` (`:16`) and unguarded `_getpid`/backslash path (`:37`), so not Linux-buildable as is. |
| `ai/cstdio-class/validation/build_all.ps1` | `$root='E:\github\iwant'` (`:3`); package list excludes math (`:14`); only 6 wrapper packages. |
| `ai/math-class/` | **missing** — no math matrix/README/validation; `libc_coverage.json:52` has `matrix: null`. |
| `ai/libc-class/libc_signature_matrix.json` | R2 updated to 5 entries / 73 tests; not generated. |

---

## 5. Opportunities where wrappers and the new libc layer should share infrastructure

1. **One generated catalog for both layers.** Turn `alias_inventory.py` into
   `ai/libc-class/tools/gen_libc_registry.py` (R3): parse `my_init` name/alias, header declarations,
   class-qualified definitions, C return/param types, and `f`/`l` method names; emit
   `ai/cstdio-class/libc_aliases.json`, `ai/libc-class/libc_catalog.json` (or matrix), doc counts, and the
   generated thunk table from one source. Fix the script to scan ctor-initialized classes (`Cmath`), include
   `libc`, index all 339 method names, and verify every declared method has a qualified definition.
2. **Generated thunks + compile/link signature assertions.** Generate a thunk per `(alias, overload)` that
   calls the wrapper’s `static <name>_c`; generate `static_assert`/`static_cast` against the native C
   declaration type (`decltype(&Cfoo::foo_c)`) and a link probe referencing every method. This catches W1, W5
   (`nanl`), W6 (`f`/`l` return/param mismatches), and W9 (accepted conversions vs thunk) at generation time.
   Keep hand-written bindings only for special adapters (handles, varargs, out-params).
3. **Shared typed value/coercion layer.** Use `LibcValue`/`Cexpr_value` conversion (`asInt`/`asReal`/
   `asStringLike`/`asBytes`) in wrappers’ thunks and in the registry resolver. Add one canonical conversion
   step before thunk dispatch so `find`/`can_call_expression` never promise a call the thunk rejects; preserve
   `cexpr_uint`/`cexpr_bytes`/`cexpr_handle` end-to-end and add `abs(strlen(...))`/`printf` regression tests.
4. **Resource handles for wrapper APIs.** Map wrapper-returned/consumed resources into `ClibcHandles`:
   `Cfopen/Cfdopen/Cfreopen/Ctmpfile` → file handles (`stdin/stdout/stderr` borrowed), `Cfclose` consumes;
   `Cmalloc/Ccalloc/Crealloc` → memory handles (size-checked), `Cfree` consumes; `wctype`/`wctrans` and
   `getenv`/`strerror`/`ctime` results → owned or borrowed handle/string policies; `tm`/`timespec`/`div_t`/
   `fpos_t` and `char** endptr` → declared `outputs`/adapted structs. This keeps raw pointers out of
   `LibcValue` while reusing the exact wrapper functions.
5. **Formatting/scanning engine driven by wrapper metadata.** Build `ClibcFormat`/`ClibcScan` in R4 using the
   wrapper catalog for conversion gating and the generated `_c` wrappers for differential oracles
   (`Csnprintf`, `Csscanf`, `Cswprintf`, `Cswscanf`), plus `Cfwrite`/`Cfputs` for sinks. Never call raw
   variadic wrappers with synthesized `va_list`; use them only as native comparison oracles. Replace the
   512-byte sample; size exactly or cap by `max_output`; reject `%n`, `*`, positional, and unsupported
   length/conversion combos explicitly; treat type mismatches as errors, not silent 0/empty.
6. **Policy flags derived from catalog.** Auto-derive `libc_flag_*` (`unsafe`, `process`, `fs_*`, `env`,
   `stateful`, `locale`, `wide`, `io`, `variadic`, `callback`) from headers/categories and a small override
   table. Gate `gets`, `tmpnam`, `system`, `exit*/abort`, `qsort/bsearch`, static-buffer functions, and
   unbounded string functions under R5/R6 policy; make scanner calls non-executing by default.
7. **Loader table and `Object` integration.** Replace ad-hoc `g_<pkg>.add_global_objects` calls with an
   explicit `PackageLoader` table (plan §4.3), make `Object::add_global_objects` virtual or route through the
   table (avoiding the recursion trap), include `libc` and `wchar` headers, and test the full
   `Object::add_global_objects()` path once the full `src/object` build is unblocked (or add a lightweight
   framework-build gate). Ensure package globals (`g_abs`, `g_exit`, `g_iwant`) are unique.
8. **Wrapper library hygiene as part of R3.** Fix W1/W2/W3/W5/W6/W7 and the 44 broken test mains before
   generating thunks; unify `Cmath`/`Ccmath` and document `Cctime`/`Cdiv_c`; make headers self-sufficient
   (`<math.h>`, `<stdio.h>`, SHA typedefs) so both real and stub builds are possible; remove `-include` and
   `skip_math` workarounds from `libc_check.py`.
9. **Portable validation matrix.** Port `harness_all`/`harness_main` (Linux `<fcntl.h>`, `O_BINARY` guard,
   `#if WINDOWS_OS`, dynamic root path), add an `ai/math-class` matrix + wrapper compile/link/ASan gate, and
   include math and libc in the wrapper build gates. Run `libc_check.py --asan`/`--debug` and the full
   `--sanitize` suite over the edge cases in §1 (empty EOF, small buffers, 600-byte formats, long double,
   `uint`/`bool` coercions, malformed formats, deep nesting).

---

## 6. Suggested order before R3 code generation

1. **Fix P0 wrapper/wiring blockers now** (W1, W2, W3, W4): 18 class qualifications; `getdelim` ownership and
   overflow; remove/bound `gets`; rename/namespace `g_abs`/`g_exit`; add a link-all-wrappers probe.
2. **Fix P1 correctness in wrappers** (W5, W6, W7): `nanl` return type; type-generic fpclassify/signbit;
   math includes/SHA typedefs; method-level alias map for 70 f/l names; decide missing f/l variants.
3. **Fix R2/R1 integration risks** (W8, W9, W10, W11): canonical coercion and nested calls; hex integer
   parsing; `abs` range/provenance; R4 printf engine; libc loader only with a recursion-safe `Clibc` loader.
4. **Regenerate data and docs** (W14, W15): one catalog generator, corrected counts (270 callable / 269
   distinct / 60 math callable / 11 missing + `Cmath`), uniform matrix semantics, stale README/plan lines.
5. **R3+**: generated bindings/handles/flags, R4 format/scan, R5 policy/stdio resources, R6/R7 scanner/VM/CLI,
   R8 fuzz/ASan/bench, R9 docs/close.

---

## 7. Repro appendix (all probes under `/tmp`; no repo artifacts)

Baseline snapshot creation:

```bash
git archive HEAD src ai/cstdio-class ai/libc-class doc/cstdio-class | tar -x -C /tmp/iwant_head   # HEAD=2cab0347
```

Key commands and observed results:

| Test | Command / probe | Result |
| --- | --- | --- |
| Baseline libc harness | `g++ ... /tmp/iwant_head/src/libc/libc.cpp ... /tmp/iwant_head/ai/libc-class/validation/harness.cpp`; run `/tmp/libc_head_test` | `LIBC pass=5 fail=1` (abs real FAIL); after R1 6/6 |
| Baseline `abs` | `/tmp/probe_abs` using baseline `src/math/abs.cpp` + stub | `int=7 double=2.000 float=2.000 longdouble=2.000` |
| Abs with real `<math.h>` | same source compiled with `-include math.h` | `double=2.500` (include-order dependent) |
| W1 link probe | `/tmp/probe_math_missing.cpp` + six math cpp + `object_expr.cpp`/stub | six undefined references (see §1) |
| W2 getdelim ASan | `/tmp/probe_getdelim.cpp` + getdelim.cpp, `-fsanitize=address,undefined` | bad-free at `getdelim.cpp:55` (stack `buf`) |
| W3 gets ASan | `/tmp/probe_gets.cpp` + gets.cpp, pipe 45-byte input | stack-buffer-overflow at `gets.cpp:33` |
| W5 nanl type | `/tmp/probe_nanl_type.cpp` | `sizeof(Cnan::nanl_c)=8`, `sizeof(nanl)=16` |
| W5 fpclassify | `/tmp/probe_fpclassify.cpp` | wrapper 1 vs native 4; wrapper 2 vs native 4 |
| W9/W11 R2 probe | `/tmp/probe_r2.cpp` + R2 libc sources (current worktree) | accepted `find` cases return `-1`; abs truncation; printf 511; `%u -1` fixed |
| W9 nested expr | `/tmp/probe_r2_expr.cpp` | `abs(strlen("xyz"))` `rc=-1`; `abs(true)` `rc=-1`; `strlen` returns uint |
| W10 parser | `/tmp/probe_expr.cpp`; baseline `/tmp/probe_libc_expr.cpp` | `0x1e` real; `printf("%d",0x1e)` → `0` |
| Combined wrapper harness | Linux-adapted `/tmp/harness_all_linux.cpp` + wrapper cpp + stub | `CSTD pass=47 fail=0` |
| R2 gate | `python3 ai/libc-class/validation/libc_check.py` (worktree at ~19:25) | `LIBC_SUITE pass=73 fail=0`, `CMATH_LOADER pass=1 fail=0` |
| Inventory | `python3 ai/cstdio-class/tools/alias_inventory.py --check` | `ok: aliases=281 missing=11` |
| W4 symbols | `nm -C` on `/tmp/cstdlib_master_real.o`, `/tmp/math_master_real.o` (compiled with real `object.h`) | both define `g_abs`; cstdlib defines `g_exit` |
| Math stub compile | compile `src/math/*.cpp` with stub | many undeclared math functions; `sha.h:19-22` `uint64`/`uint8` errors |

Not verified / needs measurement:

- Full-framework link (W4 duplicate `g_exit`, plus `g_iwant`; and full `Object::add_global_objects` path) —
  not executed; `ai/libc-class/notes/00-study-lessons.md:793-797` reports a pre-existing `src/path/path.h`
  duplicate `list(char*)` overload blocking the full `src/object` build (needs measurement).
- Windows-only branches (`fwide`, `ftrylockfile`, `swscanf`/`vswscanf` emulation, `fseeko/ftello`, `nanl`
  availability, MSVCRT `strtoll` etc.); no Windows/zig run here.
- `libc_check.py --asan`/`--debug` R2 results (only non-sanitized R2 run was performed here).
- `truncl`/`truncf` wrong-variant behavior: current libstdc++ overload resolution produced correct results
  (`truncl_c(9007199254740991.75L)` matched native); a C-only declaration would differ. Treat as latent
  portability, not a confirmed current failure.
- Locale-dependent parser/wrapper behavior (`strtod`, `strcoll`, `ctype`, `strftime`) and `long` width
  differences (LLP64 vs LP64) beyond the explicit casts cited.
