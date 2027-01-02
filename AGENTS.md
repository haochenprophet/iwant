# AGENTS.md — iwant project rules for coding agents

> Loaded automatically by DSH (`dsh-agent-instructions`) for every session in this workspace.
> If anything here conflicts with `README.md`, `src/` code, or a newer `doc/` document, the code wins —
> report the conflict instead of guessing.

## 1. What this repository is

`iwant` is a C++ "universal object" framework plus a self code generator:
every capability is a package (`src/<pkg>/`) with a namespace (`n_<pkg>`), a command object
(`C<pkg>`), an action table (`<pkg>_action.i`), and optional worker/POD classes.
All classes derive from `Object`; actions are dispatched from the command line through `deal_cmd`.

Baseline for the `file` package (before 2026-11-28): 7 files, 1,370 lines, 3 classes, 43 actions.
Current: **19 files, 9 classes, 73 actions, `file.cpp` 1,313 lines, 6 workers 5,986 lines** (File Tree: `CfileTree`/`fileTree.*` + `ftree`; see `doc/file/file-class/15-file-tree.md`).
Tag `file-class-baseline` marks the pre-change state.

## 2. Hard conventions (do not break)

1. Every class derives from `Object`; constructors set `name` and `alias` (`Ciwant` / `iwant`).
2. File name and main class: `file.cpp` → `class Cfile`. Worker classes get their own file (`fileMeta.cpp` → `CfileMeta`).
3. One command object per package (only it implements `deal_cmd`). Workers implement no actions.
4. Action table lives in `<pkg>_action.i`, single translation unit, ends with an all-zero anchor row,
   and `FILE_ACTION_COUNT` counts rows including the anchor. Help text is a `FILE_<X>_HELP` macro.
5. Namespace: `namespace n_<pkg> { ... }` then `using namespace n_<pkg>;` at the end of the header.
6. Return-code convention: `<0` do nothing/failed, `==0` success, `>0` result/fail — **never** overload a
   result value (byte count, checksum) as a status code in new code. Legacy commands keep old semantics.
7. Indentation: tabs. Braces: Allman for functions/blocks. Member access: always `this->`.
   Platform branches: `#if WINDOWS_OS` / `#if LINUX_OS` (never `#ifdef`).
8. Every `.cpp` ends with `//#define <TAG>_TEST 0//1` and a guarded `main` for standalone testing.
9. Headers must be self-sufficient: include what you use (`<vector>`, `<stdio.h>`, `<stdlib.h>`),
   do not rely on transitively included framework headers.
10. Edit `src/` only for real fixes; put generated/analysis artifacts under `ai/`, final deliverables under `doc/`.

## 3. Where the truth lives

| Need | Read |
| --- | --- |
| Project-wide knowledge (object model, packages, build, pitfalls) | `ai/kb/00-readme.md` … `ai/kb/20-batch-codegen.md` |
| `file` package session playbook (current numbers, defect taxonomy, verification) | `ai/kb/21-file-class-playbook.md` |
| `file` package deep docs: framework, API, CLI, style, defects, literature, 300 optimizations, roadmap, ref impl, command catalog, implementation log, CLI reference, commit style | `doc/file/file-class/01…13-*.md` |
| Loadable skill card | `ai/skills/iwant-file-class/SKILL.md` |
| code database + multi-language code intelligence | `ai/kb/25-code-database-kb.md`; `doc/code-database/DEVELOPER-GUIDE.md`; `doc/code-database/` (`01` audit, `02` schema, `code_v2.sql`, `code_v2_migrate.sql`, `03` package plan, `04` pipeline) |
| self code generation (knowledge → code → verify → learn) | `ai/kb/26-selfgen-knowledge-base.md`; `doc/code-database/05-selfgen-closed-loop.md`, `06-selfgen-landing-plan.md`, `code_v3_selfgen.sql`, `prototype/selfgen.py` |
| language/compiler/DSA/C++ capability base | `ai/kb/27-coding-mastery.md`; `doc/coding-mastery/` (01 compiler, 02 DSA, 03 C++/STL, 04 thinking, 05 assessment, 06 resource map) + `demo/trees_demo.cpp`; skill `ai/skills/iwant-coding-mastery/SKILL.md` |
| Machine-readable data | `doc/file/file-class/data/*.json|csv` (regenerate, never hand-edit) |
| Runnable self-test | `doc/file/file-class/demo/file.exe` + `test_file.bat` |
| Repository maintenance rules (AI autonomous hygiene) | `ai/kb/34-repo-maintenance.md`; gate `python ai/tools/check_hygiene.py` |
| Whole-code comprehension + systemic thinking | `ai/kb/36-code-comprehension-map.md`, `ai/kb/35-accumulation-thinking.md`; skills `ai/skills/iwant-code-comprehension`, `iwant-accumulation-thinking`; machine map `ai/kb/codebase-map.json` |
| Hardware/firmware SPEC knowledge stack (local capture + deep reading) | `ai/kb/37-spec-library.md`, `ai/kb/38-spec-deep-reading.md`; notes `ai/kb/spec-notes/`; skill `ai/skills/iwant-spec-library`; files at `E:\spec`; tools `ai/tools/spec_fetch.py`, `spec_learn.py`, `spec_deepread.py` |
| Object 类库（object-R1） | `doc/object-class/`（01 学习/架构、02 本轮 add/时空定位 API、04 验证）；`ai/kb/49-object-dynamic-extension.md`；`src/object/object.h/.cpp`（138+ 方法的 Object 内核：四层身份/时空、family/exist_family、ex_func、action、dispatch、locate、payload）；门禁 `ai/object-class/validation/check.py`（`OBJECT_CORE 134/0`，`--asan`/`--debug`，`object.cpp` `-Werror`）、`ai/object-class/tools/object_matrix.py --check`、`ai/object-expression/validation/check.py`（EXPR 25/0） |
| Super libc 类库（R1–R11） | `doc/libc-class/`（01 架构、02 API、03 解释层、04 覆盖矩阵、05 CLI/工具链、06 审计台账、07 最终报告、08 函数名运行时 API）；`ai/kb/48-super-libc.md`、`ai/kb/50-function-name-runtime-api.md`、`ai/libc-class/thinking/00-five-round-thinking.md`；`src/libc`（值/句柄/注册表/生成绑定/native 75 签名/格式/扫描/策略/扫描器/解释器/CLI/action 表/`libc_function` hub/`libc_runtime` 6 builtins）；catalog 392 方法（407 签名/287 可调用）+ 运行时 6 builtins；CLI `functions`/直接函数名/`libc_call`/`bind_object`；alias 索引 + 句柄二分；suite 382/0、CLI 61/0、CLI fuzz 287/0、format/scan 54、fuzz 3700；bench find 13.50M/invoke 3.25M/handle 44.09M ops/s；门禁 `ai/libc-class/validation/libc_check.py`（suite + format/scan + fuzz + CLI + cli_smoke + fuzz_check + bench；`--asan`/`--debug`）、`ai/object-expression/validation/check.py`；生成器 `ai/libc-class/tools/gen_libc_registry.py` / `gen_libc_report.py` |
| C stdio wrapper package (cstdio) | `doc/cstdio-class/01-cstdio-wrapper.md`; matrix `ai/cstdio-class/cstdio_matrix.json`; validation `ai/cstdio-class/validation` (81 wrappers, 91 assertions) |
| iwant class library + self-generation pipeline | `doc/iwant-class/01-iwant-class-library.md`, `ai/kb/40-iwant-selfgen.md`; generator `ai/tools/iwant_selfgen.py`; batch `batch/iwant.bat`, `batch/iwant_loop.bat`; validation `ai/iwant-class/validation`; generated package `src/iwant` |
| batch × code class × GLOBAL_* macro generation | `ai/kb/41-codegen-macros.md`, `ai/kb/40-iwant-selfgen.md`; engine `src/class/Cclass` + `src/main/Cmain` + `src/code/Ccode`; formulas `src/template/temp_def.h`, `src/code/code.h`, `src/code/code_generate.h`; catalog `ai/code-package/batch_catalog.json`; generator `ai/tools/code_macro_gen.py` |
| Whole-src deep study (all 103 packages) | `ai/kb/42-src-deep-study.md`; details `ai/kb/src-study/01-core-object-model.md` … `05-package-map-and-verification.md` |
| General algorithm library (algorithm) | `doc/algorithm-class/01-general-algorithm-library.md`, `ai/kb/43-algorithm-library.md`; matrix `ai/algorithm-class/algorithm_matrix.json`; validation `ai/algorithm-class/validation` (9 domains / 87 methods / 84 assertions) |
| Class template engine + spec-driven generation | `doc/class-class/01-class-template-engine.md`; engine `src/class/class.cpp` (`Cclass::create_spec`) + `src/template/temp_def.h`; formulas `ai/template-library/template_formulas.json`; validation `ai/class-class/validation`; self-iteration `ai/tools/selfgen_engine_loop.py` |
| Multilingual keyword package (keywords) | `doc/interpret/03-keyword-language-package.md`, `ai/kb/44-keyword-language-package.md`; data `ai/interpret/keyword_languages.json`; matrix `ai/interpret/keyword_matrix.json`; generators `ai/interpret/tools/gen_keyword_languages.py`, `keyword_matrix.py`; validation `ai/interpret/validation` (22 languages / 662 word classes / 190 smoke assertions) |
| Visual Studio projects (winIwant) | `doc/winIwant/01-vs-project-sync.md`, `ai/kb/45-vs-project-sync.md`; sync/gate `ai/tools/vs_project_sync.py`; projects `winIwant/winIwant/winIwant.vcxproj` + `.filters` and `winIwant-vs2022` copies (7670 items / 7513 `src/` files, folder-mirrored 112 filters; Win32 + x64 configs) |
| 64-bit / 32-bit portability | `doc/portability/01-64bit-audit.md`, `ai/kb/46-portability64.md`; audit/gate `ai/tools/portability64_audit.py` (Windows x64 LLP64 / Linux x64 LP64 / Win32 / Linux i686; LFS/time64; 56 Makefiles) |
| Tree data-structure algorithm library | `doc/tree/01-tree-algorithm-library.md`, `ai/kb/47-tree-algorithm-library.md`; `src/tree` (`Ctree`/`tree_node`, 36 `Ctree_algo` methods, BST/AVL/RB/B-tree/B+ tree/Treap/Splay/LCA/HLD/LCT/codec/db/rmq/iso/centroid/heap/leftist/skew/trie/segment/Fenwick/union-find; generic `tree_payload payload` for Udata/void*/Object*/custom data; `Ctree_generic` payload-aware traversal/traits/visitor/transform/filter/equality/predicates/exact-isomorphism/hash/path-DP/transforms/prune/zip/compare/canonical-hash; HLD/LCT payload weight providers; tree-codec/2 payload serialization/tree-db/2 payload persistence/CLI payload commands; Ctree_map/Ctree_payload_map ordered maps; shared-owned Object* payloads + walk_objects visitor; G16 runnable example `ai/tree-class/examples/generic_payload_demo.cpp`; G17 payload demo 88 commands/189-line golden; O1 error audit / robust temp files + `TREE_ROBUSTNESS pass=692`); `Ctree` CLI command surface (`tree_action.h/.i`, 33 actions/35 words, `lca/distance/path-stats/demo`; `doc/tree/02-tree-cli.md`, `doc/tree/03-tree-advanced-algorithms.md`, `doc/tree/05-coverage-matrix.md`, `doc/tree/06-audit-report.md`, `doc/tree/07-generic-payload.md`); validation `ai/tree-class/validation` (68,077 assertions + 393 CLI checks + deterministic fuzz 28,260/7,644 + bench 219 checks at n=50k (payload_family/payload_map/template_map/generic_payload_ops/payload_codec_db) + strict-hardening 29 files + payload 710 + generic 925 + payload fuzz 95,520/15,234 + example 28 + robustness 692); gates `python3 ai/tree-class/validation/smoke.py`, `actions_check.py`, `cli_smoke.py`, `fuzz.py`, `bench.py`, `hardening_check.py`, `demo_check.py`, `payload_check.py`, `generic_check.py`, `payload_fuzz_check.py`, `examples_check.py`, `robustness_check.py` (+ `--debug` libstdc++ debug), `python3 ai/tree-class/tools/tree_matrix.py --check`, `python3 ai/tree-class/tools/objective_check.py`; docs `doc/tree/01..08`, runnable demo `doc/tree/demo/` |

## 4. Work protocol

1. Read `AGENTS.md`, then the relevant `ai/kb` / `doc/file/file-class` document before touching code.
2. Every claim about the code needs a `path/file.cpp:line` reference. If you cannot verify runtime
   behavior, say "needs measurement" (需实测确认).
3. Before editing `src/file`, state the impact (which actions/overloads/output/exit codes change),
   the minimal diff, and the regression cases.
4. Prefer the existing package style over new frameworks: extend the action table and `do_action`
   branch, reuse `s_offset/s_size/s_data/s_time/recursive` parameter slots, keep defaults on the
   declaration only.
5. After editing, run the verification gates in section 5 and paste the results.
6. Update the matching document (`doc/file/file-class/*`, `ai/kb/21-*`) in the same change.
7. Commit in the required one-line format and push per section 7.

## 5. Verification gates (must pass before claiming done)

```powershell
# compile real src/file with minimal stubs (Zig clang; no MSVC SDK needed)
powershell -File ai/file-class/validation/build.ps1        # 0 error / 0 warning

# behavior
powershell -File ai/file-class/validation/smoke.ps1        # 60/60
powershell -File ai/file-class/validation/security.ps1     # 12/12
cmd /c "doc/file/file-class/demo/test_file.bat nopause"    # 39/39

# static consistency
python ai/file-class/tools/file_action_check.py            # enum/table/dispatch: errors=0
python ai/file-class/tools/kb_check.py check               # 300 items: errors=0
python ai/file-class/tools/command_catalog.py check        # 124 commands: errors=0
python ai/tools/check_hygiene.py                           # repo hygiene: errors=0
python ai/tools/codebase_survey.py --check                # codebase-map=ok (packages/files/actions)
python ai/interpret/tools/keyword_matrix.py --check       # keyword_matrix=pass (22 languages, missing=0)
python ai/tools/portability64_audit.py --check            # portability64=pass (errors=0, warnings<=1)
python ai/tools/vs_project_sync.py --check                 # vs_project_sync=ok (src/filters/guards/object names)
python ai/tree-class/validation/smoke.py                  # TREE_ALGO pass=68077 fail=0; real_headers=ok files=29
python ai/tree-class/validation/actions_check.py          # actions_check=ok actions=33 words=35 errors=0
python ai/tree-class/validation/cli_smoke.py              # TREE_CLI pass=393 fail=0
python ai/tree-class/validation/fuzz.py                   # TREE_FUZZ normal pass=28260 fail=0; asan pass=7644 fail=0 (about 5 min)
python ai/tree-class/validation/bench.py                  # TREE_BENCH pass=219 fail=0 n=50000 total_ms~2490
python ai/tree-class/validation/hardening_check.py        # hardening_check=ok files=29 warnings=0 m32=skipped win_branch=ok source_audit=ok
python ai/tree-class/tools/tree_matrix.py --check          # tree_matrix=ok files=29 components=29 algo=36 cli=33/35 docs=ok
python ai/tree-class/validation/demo_check.py             # tree_demo=ok commands=88 lines=189 words=35 docs=ok errors=0
python ai/tree-class/validation/payload_check.py          # TREE_PAYLOAD pass=710 fail=0 (+ --asan)
python ai/tree-class/validation/generic_check.py          # TREE_GENERIC pass=925 fail=0 (+ --asan)
python ai/tree-class/validation/payload_fuzz_check.py     # TREE_PAYLOAD_FUZZ pass=95520 fail=0; asan 15234/0
python ai/tree-class/validation/examples_check.py        # TREE_EXAMPLE pass=28 fail=0 (examples/generic_payload_demo.cpp)
python ai/tree-class/validation/robustness_check.py      # TREE_ROBUSTNESS pass=692 fail=0 (O1; + --asan/--debug)
python ai/file-class/validation/file_tree_check.py       # TREE_FILE_CHECK pass=225 + TREE_FILE_API pass=333 (Linux; + --asan/--debug)
python ai/file-class/validation/file_win_syntax_check.py # FILE_WIN_SYNTAX pass=2 fail=0 (WINDOWS_OS=1 stub syntax)
python ai/file-class/validation/file_tree_bench.py         # TREE_FILE_BENCH 20k files: build~0.7s check~50ms; --quick 2k A/B
python ai/file-class/validation/file_tree_fuzz.py          # TREE_FILE_FUZZ pass=170 fail=0 (quick 76; + --asan/--debug)
python ai/file-class/validation/file_legacy_check.py       # FILE_LEGACY pass=63 fail=0 (legacy smoke/security port)
python ai/tree-class/tools/objective_check.py              # tree_objective=ok checks=704 rounds=20 errors=0
# SPEC knowledge stack: E:\spec (outside git); refresh: python ai/tools/spec_fetch.py && python ai/tools/spec_learn.py

# POSIX branch compiles (not run)
python -m ziglang c++ -target x86_64-linux-musl -std=c++11 -c -DWINDOWS_OS=0 -DLINUX_OS=1 \
  -I ai/file-class/validation/stub -I src -I src/file -o %TEMP%\f.o src/file/file.cpp

# language/DSA capability self-test: C++17, 18 assertions
python -m ziglang c++ -std=c++17 -O1 -o %TEMP%\trees_demo.exe doc\coding-mastery\demo\trees_demo.cpp
%TEMP%\trees_demo.exe    # ALL PASS checks=18

# code package full gates (P0-P177)
powershell -File ai/code-package/validation/build.ps1   # 0 warning
powershell -File ai/code-package/validation/build_vcs.ps1  # standalone code_vcs.exe
powershell -File ai/code-package/validation/code_test.ps1  # code-test: pass=30 fail=0
powershell -File ai/code-package/validation/build_gen.ps1  # generated action-table variant
powershell -File ai/code-package/validation/smoke.ps1   # code-cli: pass=641 fail=0
python ai/code-package/tools/test_kdb_sql_sync.py       # 7/7 OK
python ai/code-package/tools/tools_check.py             # tools_check=ok checkers=18
python ai/code-package/tools/help_consistency_check.py  # help_consistency=ok commands=36
python ai/code-package/validation/transport_smoke.py    # transport=ok http(s)/ftp clone+fetch e2e
python ai/code-package/validation/gitfmt_smoke.py       # gitfmt=ok commands=N pending=M matrix=33
powershell -File ai/code-package/validation/diff.ps1 -Old <previous code_cli.exe>  # diff=ok steps=224
# round flow: powershell -File ai/code-package/validation/gate.ps1 -ArchiveBaseline   # after a green round
#             powershell -File ai/code-package/validation/gate.ps1 -SkipBuild -WithDiff   # next round uses archived baseline

# path class package (10-round loop, matrix 87/87)
powershell -File ai/path-class/validation/build.ps1      # path_test.exe + path_cli.exe, 0 warning
# cstdio package (C stdio wrappers)
powershell -File ai/cstdio-class/validation/build.ps1    # cstdio_test.exe, 0 warning
& ai/cstdio-class/validation/cstdio_test.exe             # CSTDIO pass=91 fail=0

# object class library (src/object; see doc/object-class/ and ai/kb/49-object-dynamic-extension.md)
python3 ai/object-class/validation/check.py            # OBJECT_CORE pass=134 fail=0 (normal)
python3 ai/object-class/validation/check.py --asan     # ASan/UBSan
python3 ai/object-class/validation/check.py --debug    # _GLIBCXX_DEBUG
python3 ai/object-class/tools/object_matrix.py --check
python3 ai/object-expression/validation/check.py       # shared expression layer (EXPR 25/0)

# super-libc (src/libc; see doc/libc-class/ and ai/kb/48-super-libc.md)
python3 ai/libc-class/validation/libc_check.py            # suite + format/scan + fuzz + CLI (cli_smoke/fuzz_check/bench)
python3 ai/libc-class/validation/libc_check.py --asan     # suite + format + fuzz under ASan/UBSan
python3 ai/libc-class/validation/libc_check.py --debug    # suite + format + fuzz under _GLIBCXX_DEBUG
python3 ai/object-expression/validation/check.py          # shared expression layer (EXPR 25/0)
python3 ai/libc-class/tools/gen_libc_registry.py && python3 ai/libc-class/tools/gen_libc_report.py

# iwant class library + self-generation (space-time integral model)
cmd /c batch\iwant.bat                                  # generate src/iwant + compile + 33 assertions
cmd /c batch\iwant_loop.bat                             # 3-stage self-iteration 16/32/33
powershell -File ai/iwant-class/validation/build.ps1 -Stage 3
& ai/iwant-class/validation/iwant_test.exe               # IWANT pass=33 fail=0
python ai/tools/code_macro_gen.py --out %TEMP%\macro_demo --build  # MACROGEN pass=8 fail=0
# class template engine + spec self-generation
powershell -File ai/class-class/validation/build.ps1     # class_test.exe + class_gen.exe, 0 warning
& ai/class-class/validation/class_test.exe                # CLASSGEN pass=13 fail=0
python ai/tools/selfgen_engine_loop.py                    # 4 stages: pass 2/2/3/3
python ai/tools/template_formula_catalog.py               # formulas=47
# algorithm library (general algorithms)
powershell -File ai/algorithm-class/validation/build.ps1   # 0 warning
& ai/algorithm-class/validation/algorithm_test.exe         # ALGORITHM pass=84 fail=0
python ai/tools/algorithm_matrix.py                        # domains=9 methods=87
python ai/path-class/validation/smoke.py                 # SMOKE pass=492 fail=0 (stage1+2)
python ai/path-class/validation/actions_check.py         # actions_check=ok actions=64 words=81

# net class packages (uri / socket / http / ftp / smtp)
powershell -File ai/net-class/validation/build.ps1   # net_class_test.exe, 0 warning
python ai/net-class/validation/smoke.py              # SMOKE pass=36 fail=0
python ai/net-class/validation/actions_check.py      # actions_check=ok packages=4
powershell -File ai/net-class/validation/linux.ps1   # compile-only, 19 objects
```

Stub boundary: in the demo build, `list/find/fr/replace/insert/crc/md5/different` only validate
dispatch. Never present them as fully working.

## 6. Robustness and security rules learned the hard way

- Offsets/lengths: `size_t` end-to-end (Windows `long` is 32-bit); use `_fseeki64` / `fseeko`.
- 64-bit portability: Windows x64 is LLP64 (`long`=32, pointer/`size_t`=64), Linux x64 is LP64. Never use
  `long` for offsets/sizes/pointers or `atoi/atol` for CLI numbers; use `size_t`/`int64_t`/`unsigned long long`,
  `strtoll/strtoull` + `endptr`/`ERANGE`, `%zu`/`%lld`/`%llu`; high bit macros use `1ULL<<n`.
  32-bit Linux needs `-D_FILE_OFFSET_BITS=64 -D_TIME_BITS=64`; all `src/**/Makefile` carry both. Gate:
  `python ai/tools/portability64_audit.py --check`.
- JSON/DB 64-bit integers: `ACTION_T` payload uses the exact `is_uint`/`strtoull` JSON path (never `double`);
  SQL `LIMIT` and MySQL `BIGINT` ids use `long long`/`strtoll`/`%lld`.
- CLI numbers: `strtoll/strtoull` + `endptr` + explicit range; reject negatives and `>2^63-1`.
- Temporary files for atomic writes: same-directory exclusive create (`O_CREAT|O_EXCL` / `CREATE_NEW`),
  retry with counter, `fflush` → `fsync`/`_commit` → `rename`, cleanup on every failure path.
- Check `fwrite`/`fclose`/`fflush` results; a short write is an error, not success.
- Missing or unreadable files are errors: never let `compare`/`different` treat two missing files as equal.
- No `system()`/`popen()`; build files by streaming copies.
- Directory recursion: cap depth (128); do not follow junctions/reparse points or symlinked dirs.
- Bound memory: grep line buffer 1 MiB; fixed-size path buffers 1,024/4,096 with `snprintf` checks.
- Validate `mode` (0..07777), time (0..253402300799), and path components (≤255, ≤4,096 bytes).
- Default arguments apply only when omitted; an explicit `0` must remain `0` (e.g. `head 0`).

## 7. Git rules

- Baseline tag for pre-2026-11-28 file work: `file-class-baseline` → `03f4828c`.
- Commit message: **one line, English**, `Add|Update|Fix|Remove|Refactor` + concrete class/file/function,
  ≤72 chars (hard 80), no body, no Chinese, no emoji, no conventional prefixes.
  Convention: `doc/file/file-class/13-commit-convention.md`.
  Examples: `Add class CfileMeta CfileText CfileDir CfileHash CfilePath, update Cfile`,
  `Fix Cfile::compare for missing file`, `Update src/file/file.cpp`.
- Never force-push or rewrite pushed history without explicit user confirmation.
- GitHub pushes from China are unstable: **retry at most 3 times**, then stop and report;
  leave the commit/tag local and push later when the network recovers.
- Never commit: `ai/file-class/tools/deps/` (≈363 MB), `ai/file-class/artifacts/`, `*.exe/*.pdb/*.o`
  (already in `.gitignore`). Never `git add -A` without checking staged paths.

## 8. Known limitations to preserve (do not "fix" silently)

- Output paths of `cut/copy/merge/swap` follow symlinks (POSIX-tool behavior); `write` replaces atomically.
- `normalize` flattens UNC `\\server\share` to a single leading separator.
- New commands use ANSI Win32 APIs: long paths (`\\?\`) and non-ACP characters may fail (they error out).
- `is_exist`/`stat` → later operation still has a TOCTOU window.
- Cross-volume `rename` fails (no copy+delete fallback).
- Demo build stubs the legacy modules listed in section 5.

## 9. Definition of done

Code compiles with zero warnings; all five suites/checkers pass; docs and data are regenerated and
consistent; commit message follows section 7; nothing untracked that belongs in git, nothing
generated/binary is staged.

## 10. Author's thought system (read before proposing new designs)

The repository is not a toolbox: it is the author's theory of thinking mapped onto C++ objects.
Before designing a new capability, read:

| Read | Why |
| --- | --- |
| `ai/kb/22-iwant-thought-system.md` | handwritten 30-theory system + formula→code mapping + known theory/code gaps |
| `ai/kb/23-thinking-code-blueprint.md` | concrete `src/think/` design (intent/goal/memory/feedback/halt) built on `Object` + `file` |
| `ai/kb/24-package-worldview-map.md` | 101 packages as 造物/语词/语法/器官/名册 worlds; how to add a domain package |
| `ai/kb/25-code-database-kb.md` | code DB + `src/code`: 31-table schema, 16-language pipeline, package refactor; DDL in `doc/code-database/` |
| `ai/kb/26-selfgen-knowledge-base.md` | self-generation G0–G4, 9-step loop, v3 28 tables, bootstrap B0–B4, 10-hour plan |

Rules distilled from it:

- Name first, implement later is the author's style — but every new "word class" must declare in its
  comment which behavior is still missing, rather than silently pretending to work.
- One root (`Object`), flat composition (parts derive `Object`, not their parent), groups via
  `family`/`exist_family`, types via `name/alias`, time via `Otime`, space via `Orange`.
- The only fully implemented closed loop is `deal_cmd` six steps; treat it as the canonical
  "decision" skeleton for new work and extend it with explicit feedback/halt steps.
- Preserve the three-state return contract; never encode "success with a result value" in new code.
- When a design cannot be backed by code yet (relation engine, Ctimetree, feedback), write the gap
  into `ai/kb/22` rather than inventing an implementation.
- Database-backed features follow "data first, adapter second": schema/migration under
  `doc/code-database/`, language keywords/templates in tables, C++ workers only execute. Never
  hardcode a language's keywords or grammar in C++ when the `code` database can hold them.
