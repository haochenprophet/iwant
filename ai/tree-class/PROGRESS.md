# Tree 20-round development progress

> Campaign start: 2026-12-27 (baseline commit `6c774e8d`, after generic tree algorithms:
> `Ctree`/`tree_node`, 36 `Ctree_algo` methods, BST/AVL/heap/trie/segment/Fenwick/union-find).
> Goal: 20 rounds to fill in the most general tree data structures and close the backlog listed
> in `doc/tree/01-tree-algorithm-library.md` §6.

## Round plan

| Round | Target | Status |
| ---: | --- | --- |
| 1 | Red-Black tree `Ctree_rb` (insert/erase/order stats/validate/deep copy + tests) | done |
| 2 | B-tree `Ctree_btree` (configurable order, insert/erase/search/validate + tests) | done |
| 3 | B+ tree `Ctree_bplus` (linked leaves, range queries, order stats + tests) | done |
| 4 | Treap `Ctree_treap` (split/merge, random priorities, order stats + tests) | done |
| 5 | Splay tree `Ctree_splay` (splay rotations, insert/erase/queries/validate + tests) | done |
| 6 | Binary-lifting LCA `Ctree_lca` (O(log n) LCA/kth ancestor/path kth + tests) | done |
| 7 | Heavy-Light Decomposition `Ctree_hld` (path sum/min/max, point update + tests) | done |
| 8 | Link-Cut Tree `Ctree_lct` (link/cut/connected/path sum/point set + tests) | done |
| 9 | Tree serialization `Ctree_codec` (generic/binary round-trip, ownership-safe + tests) | done |
| 10 | Real `Ctree_db` generic tree store + persistence (replace old stub + tests) | done |
| 11 | Tree CLI command/action table (`tree_action.i` + `Ctree` dispatch) | done |
| 12 | CLI extended actions + demo + docs | done |
| 13 | Extra generic algorithms: Euler/RMQ LCA, tree hash/isomorphism, centroid decomposition | done |
| 14 | Meldable heaps: leftist heap + skew heap (or equivalent general structures) | done |
| 15 | Randomized differential + fuzz harness + ASan/UBSan across new structures | done |
| 16 | Portability/32-bit/format/warning hardening + performance sanity | done |
| 17 | Docs/KB/AGENTS/README/coverage matrix update + VS sync/survey | done |
| 18 | CLI/DB/docs consistency + runnable examples + demo checks | done |
| 19 | Full audit: all gates, metrics, edge cases, fix regressions | done |
| 20 | Final regression, commit/push, campaign closeout | done |

## Round log

### Round 1 — Red-Black tree (done)
- `src/tree/tree_rb.h` + `src/tree/tree_rb.cpp`: unique key RB tree, parent pointers, subtree size,
  `insert/erase/contains/min/max/floor/ceil/predecessor/successor/kth/rank/inorder/level_order`,
  `height/black_height/validate/clear`, deep copy/assignment; iterative operations; empty root normalized to nullptr.
- Team harness: `TREE_ALGO pass=20411 fail=0`, `real_headers=ok files=13`; ASan+UBSan+LSan pass.
- Agent standalone: 262,342 checks (8000-op random differential vs std::set, 5000 sorted, deletion patterns, corruption validate, ASan).
- Verified: 5000 ascending height=22, black_height=11, validate; random height bound and black-height checks.
- Commit: `Add Ctree_rb red-black tree with validation and tests` (round 1).

### Round 2 — B-tree `Ctree_btree` (done)
- `src/tree/tree_btree.h` + `src/tree/tree_btree.cpp` (924 lines): min degree t (default 3, <2 clamped to 2),
  unique `long long` keys, per-node keys/children/size; top-down split insert; borrow/merge/root-shrink
  delete; `min/max/floor/ceil/pred/succ/kth/rank/range/inorder/level_order/height/validate/clear`; deep copy.
- Team harness: `TREE_ALGO pass=28404 fail=0`, `real_headers=ok files=14`; ASan+UBSan+LSan pass.
- Agent standalone: 850,612 checks (t=2..5 random differential vs std::set, 3,000 sorted inserts, 16/36/64/100-key
  tree drains, deletion path coverage: leaf/pred/succ/internal merge/borrow/merge/root shrink; corruption validate;
  ASan+UBSan+LSan).
- Commit: `Add Ctree_btree with order statistics and range queries` (round 2, local `git log -1`); push attempts 1-3 failed (GitHub TLS/connect); retry at start of round 3.

### Round 3 — B+ tree `Ctree_bplus` (done)
- `src/tree/tree_bplus.h` + `src/tree/tree_bplus.cpp` (1,121 lines): keys only in leaves; internal separators =
  right subtree minimum; leaf `next/prev` doubly linked list; splits/borrows/merges/root shrink; `range/inorder`
  scan leaf links; `kth/rank` via subtree sizes; `first_leaf`; deep copy/assignment; `validate` covers separators,
  occupancy, leaf chain, same depth, sizes, cycles/sharing. `min_degree<2` clamped to 2.
- Team harness: `TREE_ALGO pass=36795 fail=0`, `real_headers=ok files=15`; ASan+UBSan+LSan pass.
- Agent standalone: 8,100,546 checks (t=2..5 random differential vs std::set 16,000 ops; 3,000 ascending +
  3,000 descending inserts/deletes per degree; deletion path classifier covering 15 paths; deep copy;
  corruption validate incl. 20,000-deep chain and cycles; ASan/UBSan/LSan).
- Commit: `Add Ctree_bplus with linked leaves and range scans` (round 3). Push: succeeded; remote `80ab9532` (rounds 2+3 pushed).

### Round 4 — Treap `Ctree_treap` (done)
- `src/tree/tree_treap.h` + `src/tree/tree_treap.cpp` (603 lines): unique keys; deterministic 64-bit PRNG
  priorities (min-heap); iterative BST queries; public static `split`/`merge`; order stats; `validate` checks
  BST/heap/size/cycles; deep copy preserves priority/structure/rng_state; `reseed`.
- Team harness: `TREE_ALGO pass=52018 fail=0`, `real_headers=ok files=16`; ASan+UBSan+LSan pass.
- Agent standalone: 339,736 checks (30,000 random ops vs std::set over 5 seeds; 5,000 sorted/desc/random
  heights 25-31; 133 split points + 300 random split/merge rounds; deep copy; corruption validate incl.
  20,000-deep chain; ASan+UBSan+LSan).
- Commit: `Add Ctree_treap with split merge and order statistics` (round 4); pushed `84f37a8a`.

### Round 5 — Splay tree `Ctree_splay` (done)
- `src/tree/tree_splay.h` + `src/tree/tree_splay.cpp` (680 lines): parent-pointer nodes, iterative
  zig/zig-zig/zig-zag splay; insert splays new/duplicate node; access queries (contains/min/max/floor/ceil/
  pred/succ/kth/rank) splay located node; erase splays then joins left/right; order stats via sizes;
  validate checks BST/parent/size/cycles; deep copy/clear iterative.
- Team harness: `TREE_ALGO pass=66127 fail=0`, `real_headers=ok files=17`; ASan+UBSan+LSan pass.
- Agent standalone: 4,837,979 checks (6 seeds x 5,000 random ops; 30,000-deep chains; sequential access;
  copy; corruption validate incl. 20,000-deep chain; ASan/UBSan/LSan); ascending insert height=3000 chain
  is expected for splay; random heights 25-31.
- Commit: `Add Ctree_splay with splay access and join deletion` (round 5); pushed `e145944e` (push retried at start of round 6).

### Round 6 — Binary-lifting LCA `Ctree_lca` (done)
- `src/tree/tree_lca.h` + `src/tree/tree_lca.cpp` (315 lines): static index over tree_node child links;
  iterative build with cycle/shared/null-child rejection; depth/parent/up table O(n log n); O(log n)
  `lca/distance/kth_ancestor/node_at_depth/path_kth/on_path`, O(path) `path`; caller-owned nodes, no delete;
  default copy/assign; build(nullptr) empty; clear/rebuild; snapshot semantics (rebuild after tree changes).
- Team harness: `TREE_ALGO pass=66165 fail=0`, `real_headers=ok files=18`; ASan+UBSan+LSan pass.
- Agent standalone: 781,893 checks (all-pairs 300-node + 25,000 random differential vs Ctree_algo;
  100,000-deep chain build/query; cross-tree/unknown; cycle/shared/duplicate/null rejection; copy/clear;
  ASan/UBSan/LSan).
- Commit: `Add Ctree_lca with binary lifting and path queries` (round 6); pushed `a277585d`.

### Round 7 — Heavy-Light Decomposition `Ctree_hld` (done)
- `src/tree/tree_hld.h` + `src/tree/tree_hld.cpp` (695 lines): iterative build parent/depth/subsize/heavy/
  head/position (heavy-first, subtrees contiguous); internal `Ctree_segment` lazy segment tree storing
  values by position (node->value untouched); O(log^2 n) path_sum/min/max/add; O(log n) point/subtree
  sum/min/max/add; lca/distance/kth_ancestor/kth_on_path/path_nodes/on_path; cycle/shared/null rejection;
  build(nullptr) empty; default copy safe (segment tree independent); 100,000-deep chain iterative.
- Team harness: `TREE_ALGO pass=66917 fail=0`, `real_headers=ok files=19`; ASan+UBSan+LSan pass.
- Agent standalone: 3,607,921 checks (300-node all pairs 90,000 queries, 1,200 random update steps + 800
  overflow-boundary steps vs brute/shadow segment, 100,000-deep chain, star 10,000, copy/rebuild/corruption,
  ASan/UBSan/LSan).
- Commit: `Add Ctree_hld with path aggregates and lazy updates` (round 7); pushed `4520e1f5`.

### Round 8 — Link-Cut Tree `Ctree_lct` (done)
- `src/tree/tree_lct.h` + `src/tree/tree_lct.cpp` (583 lines): dynamic forest over lazy-registered tree_node
  nodes (index pool; ch/fa/rev/val/sum/mn/mx/lazy/sz/ref); iterative splay/access/rotate with reverse/add
  lazy propagation; link/cut/connected/find_root/make_root/lca; path_sum/min/max/add, path_nodes,
  point_set/add/value_at. Path queries and failed cut restore the represented root; successful cut leaves
  a-side root=a, b-side root=b; link root = root of b's tree; default copy is an independent snapshot.
- Team harness: `TREE_ALGO pass=67327 fail=0`, `real_headers=ok files=20`; ASan+UBSan+LSan pass.
- Agent standalone: 3,144 checks + 800-step random dynamic forest N=60 vs brute adjacency/root/LCA model;
  20,000-deep chain; star 2,000; copy/assignment/clear; ASan/UBSan/LSan.
- Commit: `Add Ctree_lct with dynamic link cut and path aggregates` (round 8); pushed `9dd533c4`.

### Round 9 — Tree serialization `Ctree_codec` (done)
- `src/tree/tree_codec.h` + `src/tree/tree_codec.cpp` (517 lines): `tree-codec/1` text format
  (`roots <n>` + preorder `node value type property child_count label_hex`); iterative encode/decode;
  rejects null/cycle/shared/null child/duplicate root/bad fields/root or child count mismatch; label <=1MiB;
  max nodes 1,000,000 (decode `max_nodes`); failure clears out and sets err; decoded nodes owned by Ctree.
- Team harness: `TREE_ALGO pass=67476 fail=0`, `real_headers=ok files=21`; ASan+UBSan+LSan pass.
- Agent standalone: 8,662 checks (1,000 random trees/39,362 nodes; 93 corrupt + 4,000 fuzz; 50,000 deep chain;
  10k star; 2,000 roots; 1 MiB labels; max_nodes boundaries; ASan/UBSan/LSan).
- Note for Round 16 perf: `Ctree::new_child`/`add_sub_node` cycle scan is O(depth), so building deep chains via
  `new_child` is O(n^2); codec decode uses an internal splice workaround and stays O(n). Consider optimizing
  `tree_node::add_sub_node`/`Ctree::add_root` in the performance round.
- Commit: `Add Ctree_codec text serialization with validation` (round 9); pushed at start of round 10 (after TLS retries).

### Round 10 — Generic persistent tree store `Ctree_db` (done)
- `src/tree/tree_db.h` + `src/tree/tree_db.cpp` (replaces old stub; ~1,530 lines): auto-id node store
  (id/parent/value/type/property/label/sibling order), label+value secondary indexes, get/update/set/
  remove (leaf or recursive subtree)/move (cycle-check)/parent/children/roots/path/depth/subtree/
  is_ancestor/find_label/find_value/validate; strict `tree-db/1` preorder serialization; `deserialize`
  atomic (old state kept on failure, errors); `save_file` temp+fsync+rename (Windows `_commit`/MoveFileExA
  branch syntax-checked only); `load_file` chunked read cap 256 MiB; limits 1,000,000 nodes / 1 MiB label /
  id <= LLONG_MAX-1; iterative deep-chain operations.
- Team harness: `TREE_ALGO pass=67793 fail=0`, `real_headers=ok files=21`; ASan+UBSan+LSan pass.
- Agent standalone: 2,153 public-API checks + 112 internal-invariant checks, 850-step random model
  differential, ~70 corrupt inputs keeping old state, 50,000 deep chain, 10k star, 2,000 roots,
  1 MiB labels, file atomic/save/load/error cases; ASan/UBSan/LSan; Windows branch syntax-only with stub.
- Semantics note: `tree-db/1` has no next_id field, so deserialize sets next_id = max_id + 1 (deleted
  trailing max ids may be reused after a reload; no collision).
- Commit: `Add Ctree_db persistent generic tree store` (round 10); pushed `55d3145c`.

### Round 11 — Tree CLI command object and action table (done)
- `src/tree/tree_action.h` + `src/tree/tree_action.i`: 25 BITn actions / 27 command words + all-zero anchor;
  `TREE_ACTION_COUNT`; `TREE_*_HELP` macros.
- `Ctree` extended as the package command object (`deal_cmd`/`do_action`/`set_action_parameter`) while keeping
  its forest container API; CLI uses a local `Ctree_db`: `--file` loads (missing starts empty), mutating
  actions auto-save; `--recursive` for subtree removal; actions: help, init, add-root, add-child, get, update,
  set-value, set-label, move, remove, roots, children, parent, path, depth, subtree, find-label, find-value,
  count, validate, dump, export, import, to-codec, from-codec. get prints hex label; export/import use
  `tree-db/1`; to-codec/from-codec bridge DB <-> Ctree via `Ctree_codec` preserving order/values/labels/
  type/property (ids reassigned on from-codec); errors print `error: ...` and exit 1.
- Validation: `ai/tree-class/validation/actions_check.py` (`actions_check=ok actions=25 words=27 errors=0`);
  `ai/tree-class/validation/cli_main.cpp` + `cli_smoke.py` (`TREE_CLI pass=160 fail=0`) covering persistence,
  indexing, moves/cycles, recursive remove, export/import, codec bridge, special/empty labels, numeric
  boundaries, corrupt/missing files, bad args/options.
- Team harness unchanged: `TREE_ALGO pass=67793 fail=0`; ASan+UBSan+LSan pass.
- Commit: `Add tree CLI command object and action table` (round 11); pushed at start of round 12 (after retries).

### Round 12 — CLI algorithm actions, demo, and CLI doc (done)
- Extended `tree_action.h/.i` + `Ctree::do_action` with 4 actions (total **29 actions / 31 words**):
  `lca <a> <b>`, `distance <a> <b>` (per-root `Ctree_lca`; same-tree only), `path-stats <a> <b>`
  (per-root `Ctree_hld` path sum/min/max over DB node values; read-only), and `demo` (self-contained
  deterministic showcase of BST/AVL/RB/B-tree/B+ tree/Treap/Splay, heap/trie/segment/Fenwick/UF,
  LCA/HLD/LCT, DB/codec; prints 5 lines and `demo=ok checks=21`).
- `tree_cli_db_to_ctree` now optionally returns the id→node map; reverse lookup resolves LCA ids.
- New doc `doc/tree/02-tree-cli.md`: command table, usage, verified transcripts, algorithm actions,
  demo output, formats/interop, validation, limits, extension recipe.
- Validation: `actions_check.py` → `actions_check=ok actions=29 words=31 errors=0`; `cli_smoke.py` →
  `TREE_CLI pass=195 fail=0` (added demo exact output, lca/distance/path-stats incl. negative values,
  cross-tree/unknown/missing args, read-only check); `smoke.py` → `TREE_ALGO pass=67793 fail=0`,
  `real_headers=ok files=21`; ASan+UBSan+LSan pass.
- Commit: `Add tree CLI algorithm actions and demo` (round 12); pushed `4baf8554`.

### Round 13 — Extra generic algorithms (done)
- `src/tree/tree_rmq.h/.cpp` (`Ctree_rmq`, 264 lines): iterative Euler tour (2n-1) + sparse table over Euler
  depths; O(n log n) build, O(log n) map + O(1) RMQ; `lca/distance/depth/euler`; rejects cycle/shared/dup/null
  child; snapshot; 100,000 deep chain / 20,000 star verified.
- `src/tree/tree_iso.h/.cpp` (`Ctree_iso`, 520 lines): exact AHU rooted/unrooted isomorphism (shared intern
  map; 1/2 centers; unordered center pair) + 64-bit structural hashes; flags for value/label/type+property;
  walks only `sub_node`; rejects null/cycle/shared/null child; 50,000 deep chain / 20,000 star verified.
- `src/tree/tree_centroid.h/.cpp` (`Ctree_centroid`, 795 lines): iterative centroid decomposition + centroid
  tree + per-node centroid paths; `mark`/`nearest_marked` O(log n); `reset_marks`; full `validate`
  (O(n log n)); 100,000 deep chain / 10,000 star verified.
- Docs: `doc/tree/03-tree-advanced-algorithms.md` (semantics, APIs, limits, validation, selection guide);
  updated 01, KB 47, AGENTS, READMEs, VS sync (7633 items / 7476 src).
- Team harness: `TREE_ALGO pass=67995 fail=0`, `real_headers=ok files=24`; ASan+UBSan+LSan pass.
- Agent standalone: RMQ 513 checks (92,194 pairs, 100k chain, 20k star); ISO 12,620 checks (400 brute oracle
  pairs, 200 random variants, 50k chain, 20k star; centers 848,239 checks); Centroid 3,257,830 checks
  (random brute nearest, 100k chain, 10k star, full validate); all ASan/UBSan/LSan clean.
- Commit: `Add Ctree_rmq Ctree_iso and Ctree_centroid algorithms` (round 13); pushed `9633d78e`.

### Round 14 — Meldable heaps: leftist heap + skew heap (done)
- `src/tree/tree_leftist.h/.cpp` (`Ctree_leftist`, 320 lines): min-heap (duplicates allowed); every node
  stores key/dist/size; leftist invariant `dist(left)>=dist(right)`, `dist=dist(right)+1`; iterative
  right-spine merge (explicit stack), O(log n) worst push/pop/merge; destructive `merge(other)` transfers
  ownership and empties other; self-merge no-op; iterative clear/copy/validate/to_vector; deep copy.
- `src/tree/tree_skew.h/.cpp` (`Ctree_skew`, 353 lines): skew heap (no dist); merge swaps children at every
  node on the merge path; iterative merge/clear/copy/validate/to_vector; amortized O(log n) (worst O(n));
  destructive merge; deep copy; 200,000-deep adversarial chain verified under 256 KB stack.
- CLI `demo` extended with leftist/skew meld checks (`demo=ok checks=23`); doc 02 updated; 01/KB 47/AGENTS/
  README/VS counts updated (7637 items / 7480 src).
- Team harness: `TREE_ALGO pass=68075 fail=0`, `real_headers=ok files=26`; ASan+UBSan+LSan pass.
- Agent standalone: leftist 164,240 black-box + 45,542 whitebox checks; skew 17,521 checks (20k asc/desc,
  200k deep chain 256 KB stack, random model, ASan). Both random push/pop/merge vs std::multiset.
- Commit: `Add Ctree_leftist and Ctree_skew meldable heaps` (round 14); pushed at start of round 15.

### Round 15 — Deterministic fuzz suite + ASan/UBSan aggregate + real defect fix (done)
- `ai/tree-class/validation/fuzz_main.cpp` (4,933 lines; 9 groups: ordered 7 structures vs std::set,
  heaps 3 vs multiset, lca/rmq, hld, lct, centroid, iso, codec mutations, db model + mutations) and
  `fuzz.py` runner (normal + ASan/UBSan/LSan builds, summary parsing, determinism check, --no-asan).
- Results: `TREE_FUZZ normal pass=21810 fail=0 seeds=10 steps=120`; `TREE_FUZZ asan pass=5876 fail=0
  seeds=4 steps=80`; determinism ok (seeds=2 steps=30 identical output); full fuzz.py ~5m23s (build-heavy).
- **Real defect found and fixed**: `Ctree_db::path(0, out)` returned true with empty path (while
  `contains(0)==false`, `depth(0)==-1`); fixed `tree_db.cpp::path` entry existence check; added harness
  regressions for `path(0)` / `path(-5)` (assertions 68,075 → 68,077).
- New doc `doc/tree/04-validation-and-fuzz.md`: four-layer gate matrix, fuzz groups/args/determinism,
  per-structure standalone stress numbers, rerun commands, limits.
- Team harness: `TREE_ALGO pass=68077 fail=0`, `real_headers=ok files=26`; ASan+UBSan+LSan pass.
- CLI/actions unchanged: `actions_check=ok actions=29 words=31`; `TREE_CLI pass=195 fail=0`.
- Commit: `Add deterministic tree fuzz suite and fix Ctree_db::path` (round 15); pushed at start of round 16.

### Round 16 — Build performance, benchmark, and strict-warning hardening (done)
- Performance fix: `tree_node::add_sub_node` skips the ancestor-chain walk for childless nodes (a leaf cannot be
  an ancestor), detects duplicates through the maintained parent link; `Ctree::new_root` and copy paths append
  roots directly (`add_root` keeps duplicate scan + empty-list fast path). `new_child` deep chain/star are no
  longer O(n²): 200k chain build ≈ 103 ms, star ≈ 83 ms (actual O(n log n) from `owned_nodes` std::set);
  `clone_subtree` likewise; DB-to-Ctree CLI conversion no longer O(n²). External repeated `add_root()` still
  O(roots) duplicate scan.
- Benchmark: `ai/tree-class/validation/bench_main.cpp` (2,185 lines) + `bench.py` (-O2, default n=50000):
  187 correctness checks + timings; n=10k ≈ 0.32 s, n=50k ≈ 1.94–2.43 s (typical ≈ 2.0 s), n=100k ≈ 4.25 s,
  n=200k ≈ 9.5 s; covers Ctree chain/star, LCA, RMQ, HLD, DB, codec, LCT, centroid, iso, 7 ordered trees,
  3 heaps, misc; ASan n=2000 also 187/0. RSS ≈ 39 MB @50k, 73 MB @100k, 141 MB @200k.
- Hardening: `hardening_check.py`: 8 core files (`tree/rmq/iso/centroid/leftist/skew/db/codec`) zero warnings
  under `-Wpedantic -Wconversion -Wsign-conversion -Wshadow -Werror`; source audit (no #ifdef/atoi/atol/system/
  popen, no bare 32-bit `long` except Win32 DWORD); `-m32` skipped (no 32-bit libstdc++ headers), source-level
  32-bit portability relies on `portability64_audit.py` (pass). Renamed `do_action` local `a/b` to `aid/bid`
  to clear the last `-Wshadow` in tree.cpp. Known legacy warning categories (LCT int→size_t, B-tree/B+ iterator
  difference, constructor-parameter shadow in BST-like classes) documented as not in the default gate.
- Docs: `doc/tree/04` benchmark/hardening sections; 01/02/KB 47/AGENTS/READMEs updated; counts: src/tree 16,948
  lines (26 cpp + 27 h + 1 i), harness 68,077, CLI 195, fuzz 21,810/5,876, VS 7637/7480 unchanged.
- Commit: `Optimize Ctree build and add tree benchmarks and hardening` (round 16); pushed `93c02ed3`.

### Round 17 — Coverage matrix, consistency checker, docs/KB/AGENTS/VS audit (done)
- `ai/tree-class/tree_matrix.json`: machine-readable coverage matrix (26 components covering all 26 cpp /
  27 h / 1 i files, 36 `Ctree_algo` methods, 29 CLI actions / 31 words / 29 help macros, validation results,
  standalone stress numbers, VS/codebase counts, 12 known limits).
- `ai/tree-class/tools/tree_matrix.py`: `--check` validates component/file coverage, classes, algo methods,
  CLI table/words/help/`do_action`/demo checks, VS project counts parsed directly (7637 items / 7480 src;
  ClCompile 3668 / ClInclude 3869 / None 95), codebase-map fields (103 packages / 7385 files / 247930 lines /
  2843 class_decls / 451 action_rows / 248 docs), docs/AGENTS/README number patterns, and generated doc
  freshness; `--write-doc` generates `doc/tree/05-coverage-matrix.md`.
- New doc `doc/tree/05-coverage-matrix.md` (generated); 01–04 cross-link it; AGENTS tree row/gates updated;
  KB 47/README, ai README, tree-class README updated; `docs=248`.
- Stale-count audit fixes: `doc/winIwant/01` `None` 94→95 / ClCompile `=3,663`→`3,668` / ClInclude
  `=3,864`→`3,869` / None breakdown 39 `.i`+54 Makefile+1 php+1 README; KB 45 `None` 94→95; KB README
  VS 7,434/7,591 → 7,480/7,637; doc 01 bench total ≈2000 and 2.0–2.2 s range.
- Gate: `tree_matrix=ok files=26 components=26 algo=36 cli=29/31 docs=ok vs=7637/7480 errors=0`.
- Commit: `Add tree coverage matrix and consistency checker` (round 17); pushed `e2814586`.

### Round 18 — Runnable CLI/DB/codec demo, golden transcript, docs/CLI consistency (done)
- `doc/tree/demo/run_demo.sh`: POSIX end-to-end demo (auto-builds `tree_cli` unless `TREE_CLI` set; build noise
  to stderr; temp dir cleaned). 52 commands: init → 3 roots + 4 children (typed/property/empty label) →
  queries → `lca/distance/path-stats` → expected failures (cycle move, non-leaf remove, unknown get) →
  move/update/set-value/set-label/find → recursive remove → `dump` → `export/import` → `to-codec/from-codec`
  → `demo`; final `tree demo: PASS commands=52`.
- `doc/tree/demo/expected_output.txt`: 113-line golden transcript (byte-exact; verified).
- `ai/tree-class/validation/demo_check.py`: builds `tree_cli`, runs demo with `TREE_CLI`, compares stdout
  byte-for-byte with golden, checks no absolute paths/UNEXPECTED, `demo=ok checks=23`, PASS command count =
  `$ tree_cli` lines, doc 02 command-table words == matrix 31 words (29 rows), doc 02 demo references and
  excerpt lines present in golden. Result: `tree_demo=ok commands=52 lines=113 words=31 docs=ok errors=0`.
- `doc/tree/02-tree-cli.md` §4 replaced by the runnable demo section (full golden reference + verified excerpt;
  removed earlier illustrative dump whose count did not match its lines); docs 01/04, KB README, AGENTS,
  tree-class README, `tree_matrix.json`/05 updated with the demo gate and demo files.
- Commit: `Add tree CLI demo golden transcript and demo check` (round 18); pushed `d8ceb87f` (3rd retry).

### Round 19 — Full audit, edge cases, objective checker, audit report (done)
- `ai/tree-class/tools/objective_check.py`: automated audit against the original 20-round objective
  (26 classes/files, CLI 29 actions/31 words/27 required words/demo checks, validation/tool scripts, docs,
  PROGRESS 20 rows + keywords + round log headings, matrix counts, golden transcript, audit report phrases).
- `doc/tree/06-audit-report.md`: objective-by-objective evidence table, deliverable inventory, Round 19 edge
  and consistency audit, gate evidence, known limits, Round 20 closeout plan, rerun commands.
- Edge cases added to `cli_smoke.py` (195 → 228 checks): all id actions reject id 0; huge id / huge parent;
  negative value update + find-value/path-stats; `--file` between positionals; `remove --recursive <id>`;
  `export db --file db` self-overwrite + validate; empty DB codec round-trip + empty dump; init clears DB;
  bad init dir; all pass `TREE_CLI pass=228 fail=0`.
- Stale docs fixed: doc 01/KB 47 `build ok 23→28 sources`; doc 02/KB 47 bench ≈2400→≈2000; doc 03 Round 13
  baseline note current 68,077/files=26; KB README VS counts (already Round 17); PROGRESS plan statuses for
  rounds 10/14/15/16/17/18 set to done; CLI counts 195→228 synced through docs/KB/AGENTS/README/matrix/05.
- `tree_matrix.json` updated (cli_checks=228, codebase_docs=249, validation + objective_check, docs + 06);
  05 regenerated; AGENTS gates add objective_check; 01/02/04/KB/README link 06.
- No `src/` changes this round; Round 20 will rerun all gates (incl. full fuzz/bench) and close out.
- Commit: `Add tree objective audit and CLI edge checks` (round 19); pushed `568ed560`; follow-up `Fix AGENTS.md line endings to CRLF` (`dbc207db`) restored CRLF after an editing slip.

### Round 20 — Final regression, closeout (done)
- Full final regression (2026-12-28, after Round 19): `smoke.py` → `TREE_ALGO pass=68077 fail=0`,
  `real_headers=ok files=26`, `build ok (28 sources)`; `actions_check.py` → `actions_check=ok actions=29 words=31 errors=0`;
  `cli_smoke.py` → `TREE_CLI pass=228 fail=0`; `fuzz.py` → `TREE_FUZZ normal pass=21810 fail=0 seeds=10 steps=120`,
  `TREE_FUZZ asan pass=5876 fail=0 seeds=4 steps=80`, determinism ok; `bench.py` → `TREE_BENCH pass=187 fail=0
  n=50000` (standalone 2218 ms; 3146 ms under concurrent fuzz; 100k≈4.25 s, 200k≈9.5 s); `hardening_check.py` →
  `hardening_check=ok files=8 warnings=0 m32=skipped source_audit=ok`; `demo_check.py` → `tree_demo=ok commands=52
  lines=113 words=31 docs=ok errors=0`; `tree_matrix.py --check` → `tree_matrix=ok files=26 components=26 algo=36
  cli=29/31 docs=ok vs=7637/7480 errors=0`; `objective_check.py` → `tree_objective=ok checks=250 rounds=20
  errors=0`; repo gates: `vs_project_sync=ok` (7637/7480), `codebase-map=ok` (103 packages / 7385 files /
  actions=451; docs=249), `portability64 errors=0 warnings=1 status=pass`, `keyword_matrix=pass`,
  `hygiene errors=0 warnings=0`.
- Docs finalized: `doc/tree/06-audit-report.md` §5 updated with Round 20 evidence and §7 marked closed; bench timing
  range documented (load-dependent 1.94–3.15 s; typical 2.2 s); matrix/05 regenerated.
- Final commit: `Complete tree 20-round campaign final regression` (local; amended with this final status);
  working tree clean, local `ahead 1` over origin `dbc207db`.
- Push status: closeout round + retry round each attempted 3 times (6 total) and all failed due to GitHub
  unreachable from this host (timeout / `GnuTLS recv error (-110)` / connect timeout); per repo rules stopped
  after 3 attempts per round and did not rewrite history. All code/tests/docs through Round 19 are on
  `origin/master` (`dbc207db`); this final commit only updates PROGRESS/coverage/audit/bench wording and awaits
  network recovery: `git push origin master`.
- Campaign work complete: all 20 rounds shipped code/tests/docs/gates and passed final regression; goal closed
  with the final metadata-only push pending network recovery.

## Generic payload & algorithm generalization campaign (2026-12-29, 20 rounds)

> Goal: generalize `src/tree` so tree nodes carry **any data type** — `Udata`/`u_data`,
> borrowed/owned `void*`/`Object*`, custom C++ structs with ops — and generic algorithms,
> codec/DB/CLI, ordered maps and validation work over arbitrary payloads while keeping
> the legacy `value`/`label`/`type`/`property` API and formats byte-compatible.
> Design: `doc/tree/07-generic-payload.md`; new modules `tree_payload`, `tree_generic`, `tree_map`.

| Round | Target | Status |
| ---: | --- | --- |
| G1 | `tree_payload` core: typed value/ops/Udata+void*+Object+custom, ownership, compare/equal/hash/format, registry; tests | done |
| G2 | `tree_node`/`Ctree` payload integration: set/get/clear, Udata/void*, deep clone, lifetime, new_* helpers; tests | done |
| G3 | `tree_generic` traits + visitor/traversal/fold/transform/filter over arbitrary payloads; tests | done |
| G4 | Generic predicates/search/equality/hash/isomorphism (`find_if`, `equal`, `is_bst`, `is_symmetric`, iso/hash); tests | done |
| G5 | Generic weighted DP/path aggregates + HLD/LCT weight projection; arbitrary accumulator folds; tests | done |
| G6 | `tree-codec/2` payload serialization + registry resolver; v1 byte-compatible; tests | done |
| G7 | `Ctree_db` payload column + `tree-db/2`; Ctree↔DB payload round-trip; v1 compatible; tests | done |
| G8 | CLI payload actions (`get-payload`/`set-payload`/`clear-payload`/`find-payload`), auto v2 codec, demo; tests | done |
| G9 | Generic ordered map `Ctree_map<K,V,Cmp>` + runtime `Ctree_payload_map`; differential tests | done |
| G10 | Generic map iterators/range/order stats + payload map advanced (Udata/void*/Object/custom keys); tests | done |
| G11 | Generic value transforms/pruning/zip/compare + canonical structural hashing; tests | done |
| G12 | `Udata` 32-type conformance + `Object*` payload ownership/visitor integration; tests | done |
| G13 | Payload randomized differential/fuzz + ASan/UBSan/LSan gate; lifetime/copy stress | done |
| G14 | Generic payload/map/algorithm benchmarks + optimizations; update bench gate | done |
| G15 | Strict-warning/portability hardening for new files; audit fixes; edge cases | done |
| G16 | Docs/KB/AGENTS/README/matrix update: `07-generic-payload.md`, counts, examples | done |
| G17 | Run CLI/DB/docs consistency, demo with payload round-trip, golden refresh | done |
| G18 | Full audit: objective checker update, matrix/coverage, edge/limits review | done |
| G19 | Full regression: smoke/payload/cli/fuzz/bench/hardening/demo/repo gates; fixes | done |
| G20 | Final docs/PROGRESS closeout, commit/push, remote verify, goal close | done |

### Round G1 — Generic payload core (`tree_payload`) (done)
- New `src/tree/tree_payload.h/.cpp` (header 246 lines, implementation 1880 lines): value-semantic
  `tree_payload` with kinds none/bool/i64/u64/f64/string/wstring/bytes/pointer/Object/custom/Udata;
  factories; deep-copy/move/swap/clear; `tree_payload_ops` (tag, compare/equal/hash/to_text/from_text/
  clone/destroy) for arbitrary C++ types; `tree_payload_registry` tag resolver; Udata bridge
  (`make_udata`/`get_udata`/`udata_view`) preserving all 32 UdataType tags + len, deep-copying
  string/wstring/buffer content, decoded union members safely (avoids Udata's broken cmp_t/cmp_by_type).
- Canonical total order (none<numeric<string<wstring<bytes<pointer<object<typed-pointer-arrays<custom)
  with exact cross-type numeric compare (LLONG/ULLONG/2^63/2^64 boundaries, NaN total order, -0.0==+0.0),
  null-string/wide/buffer distinction, element-wise Udata pointer-array compare, custom tag/ops compare;
  equality == compare==0 and hash consistent with equality across numeric/Udata/string/wstring/bytes.
- Stub fidelity: `ai/iwant-class/validation/stub/object/object.h` Udata mirror extended to real
  `data/data.h` fields/enum (no Udata methods used by tree); stub_impl `range_*.data.ull` fixed.
- Tests: `ai/tree-class/validation/payload_main.cpp` (620+ lines, 190 checks) + `payload_check.py`
  (normal + `--asan`): all scalar/string/bytes/wstring/pointer/Object/custom/Udata kinds, boundaries,
  clone/destroy counters, clone-failure, registry, copy/move/swap, order antisymmetry/transitivity/
  hash consistency. Result: `TREE_PAYLOAD pass=190 fail=0` normal and ASan/UBSan/LSan.
- Verification: `smoke.py` build ok (29 sources), `TREE_ALGO pass=68077 fail=0`, `real_headers=ok
  files=27`; `hardening_check` now 9 files (tree_payload strict-clean); payload_check 190/0.
- Docs/KB/matrix/VS: new `doc/tree/07-generic-payload.md`; docs 01–04/KB47/README/AGENTS updated to
  27 cpp/28 h/19,077 lines/components=27/real_headers=27/sources=29/hardening=9/VS 7639/7482/ClCompile
  3669/ClInclude 3870/docs=250; `tree_matrix` + 05 regenerated; VS projects synced (+2 items each);
  survey docs=250/files=7387/lines=250059.
- Commit: `Add generic tree payload core with Udata bridge and tests` (round G1).

### Round G2 — Node and Ctree payload integration (done)
- `tree_node` (tree_node.h/.cpp) now carries `tree_payload payload` alongside legacy `value/label/type/property/data`:
  `set_payload(const&/&&)`, `clear_payload`, `has_payload`, `get_payload`, `set_udata/get_udata` (UdataType/len
  preserved; invalid type clears+false), `set_user_data(data, ops=nullptr, size=0, owned=false)` (borrowed raw
  pointer; owned requires ops clone+destroy; default raw pointer owned rejected), `user_data()` (address view),
  `set_object_data/object_data`; payload constructors (lvalue copy / rvalue move, optional type/property).
- `Ctree` (tree.h/.cpp): `new_node/new_root/new_child` payload overloads for `const tree_payload&` and
  `tree_payload&&` (owned_nodes managed; rvalue moves avoid extra clone); `clone_subtree` copies payload
  deeply alongside legacy fields/data; copy ctor/assignment/clear/remove preserve lifetime invariants.
- `tree_payload::address()` added (borrowed address view for pointer/object/custom/string/bytes/wstring/Udata
  string/buffer/pointer kinds; numeric/none → nullptr).
- Ownership: owned custom nodes clone via ops->clone on Ctree copy; clone failure yields an empty payload on
  the copied node (legacy fields kept) while the original stays intact; node destructor/remove/clear destroy
  owned payloads; external nodes (add_root/+=) and their payloads are never deleted by Ctree.
- Tests (`payload_main.cpp`, 190 → 261 checks): node defaults/legacy constructors, lvalue/rvalue payload ctors,
  set/get/clear, Udata int/string/buffer deep copy + roundtrip, void*/Object*/custom views, borrowed/owned
  custom, rejected owned raw pointer / missing-clone ops, node copy deep clone + destruction counts, Ctree
  new_* payload helpers (incl. rvalue moves), clone independence, Udata buffer clone, legacy fields+data copy,
  external node survival, remove/clear destroy counts, clone-failure fallback. `TREE_PAYLOAD pass=261 fail=0`
  normal + ASan/UBSan/LSan.
- Verification: `smoke.py` TREE_ALGO 68077 fail=0, real_headers files=27, build 29 sources; payload_check
  261/0 (+ --asan); docs 01/04/07/KB/AGENTS/README + matrix updated (19,355 lines; codebase lines 250,337).
- Commit: `Add tree_node and Ctree generic payload integration` (round G2); pushed at start of G3 (`158df732`).

### Round G3 — Generic algorithms: traversal, visitor, traits, transform, filter (done)
- New `src/tree/tree_generic.h/.cpp` (196 + 1088 lines): `Ctree_generic` + `tree_traits` + `Ctree_visitor`
  + `tree_walk_stats`/`TreeOrder`/`TreeVisitResult`; added to umbrella `tree.h`.
- Value semantics: `value_of(node)` = payload when present else legacy `value` i64; `weight_of` (traits →
  payload numeric → legacy value), `compare_nodes/equal_nodes/hash_node` (traits override; default payload
  canonical order/hash; null ordering). Traits: `compare_node/equal_node/hash_node/weight_node` + ctx.
- Traversal (`walk`, `walk_forest`, `walk(Ctree&)`, `walk_enter_leave`): iterative pre/in/post/level with
  `tree_visit_continue/skip/stop` and invalid result detection; cycle/shared-node safe (`stats.repeated`);
  null-child index preservation; binary-only inorder (degree>2 → invalid); enter/leave DFS (enter skip still
  leaves, enter stop no leave, leave stop stops); OO `Ctree_visitor` adapters; `stats` visited/entered/left/
  skipped/repeated/max_depth/stopped/invalid. 20k deep chain iterative-safe.
- Predicates/aggregates: `find_if/count_if/any/all` (preorder, cycle-safe, null semantics); `sum_weights`
  (64-bit unsigned wrap, no signed UB), `min_weight/max_weight` (empty leaves out unchanged).
- Transform/filter: `transform_payloads(root/Ctree)` moves payload in/out (owned custom not cloned; on false
  callback must leave value unmodified, node restored, walk stops; legacy-only nodes stay payload-free);
  `filter_clone(root/Ctree)` deep-clones kept nodes/subtrees into cleared owned Ctree (dropped node drops
  subtree; legacy value/label/type/property/data copied; payload cloned; cycle/shared-safe; forest).
- Tests: `ai/tree-class/validation/generic_main.cpp` (~1170 lines) + `generic_check.py` (normal + `--asan`):
  152 checks covering orders vs `Ctree_algo`, depths/parents/indexes, skip/stop/invalid/bad-order, inorder
  >2 children, cycles/shared/20k deep chain, enter/leave events, OO visitor, predicates/Udata/legacy,
  traits weight/compare/equal/hash, overflow wrap, transform success/failure/owned-custom, filter_clone
  structure/legacy/custom clone/cycle/shared/forest. `TREE_GENERIC pass=152 fail=0` normal + ASan/UBSan/LSan.
- Verification: smoke 30 sources / 68,077 / real_headers=28; payload 261/0; generic 152/0 (+ASan); CLI 228/0;
  demo 52; hardening 10 files strict-clean; matrix files=28 components=28 vs=7641/7484; VS synced; survey
  files=7389 lines=251636 class_decls=2844 docs=250; docs 01/04/07/KB/AGENTS/README updated (20,654 lines).
- Commit: `Add Ctree_generic traversal visitor traits transform filter` (round G3).

### Round G4 — Generic equality, predicates, exact isomorphism and hashing (done)
- `tree_generic.h/.cpp` extended (196→265 h; 1088→~1690 cpp): `TreeMatchFlags` (`values` default,
  `labels`, `type_property`, `all`, `0`=pure shape; `data`/`node_id` excluded); `is_binary_tree`;
  `find_value`; `equal`; `is_bst`; `is_symmetric`; `content_hash(root/Ctree)`; `rooted_isomorphic`;
  `isomorphic`; `rooted_iso_hash`; `iso_hash`.
- Semantics: well-formedness enforcement (null child/cycle/shared → false; `equal(null,null)=true`; hash/iso
  require non-null roots like `Ctree_iso`); traits `compare_node/equal_node/hash_node` overrides; iso exact
  AHU-style canonical subtree ids over a shared intern map (value classes by `compare_nodes`, `IsoKey =
  value_class/label?/type?/property?/sorted child ids`); unrooted via O(n) leaf-peeling centers (1/2 center
  pairing); ordered `content_hash` matches `equal`; unordered `rooted_iso_hash`/`iso_hash` sort child/center
  hashes; all iterative.
- Tests (`generic_main.cpp` 152→251 checks): equal cross int/uint/real/Udata, labels/type/property flags,
  pure shape, sibling-order sensitivity, null/malformed/cycle; traits equal/hash; find_value Udata/string/
  numeric/legacy/cycle; is_binary_tree/is_bst (payload/legacy/duplicate/unordered/traits by label)/
  is_symmetric; content_hash flags/ordering/forest/empty/malformed; rooted/unrooted iso with reordered
  children, rerooted paths, star, Udata/custom payloads, flags, traits-by-label, malformed/null; random
  80 legacy tree pairs vs `Ctree_algo` (is_bst/is_symmetric/equal(all)) and 70 pairs × 5 flag combos vs
  `Ctree_iso` (rooted/unrooted); iso↔hash consistency; normal + ASan/UBSan/LSan: `TREE_GENERIC pass=251 fail=0`.
- Regression: smoke 30 sources / 68,077 / real_headers=28; payload 261/0; generic 251/0 (+ASan); CLI 228/0;
  hardening 10 files strict-clean; matrix files=28 components=28 generic_methods=27 vs=7641/7484; docs
  01/04/07/KB/AGENTS/README/05 updated (21,379 lines; codebase lines 252,361 docs 250).
- Commit: `Add Ctree_generic equality predicates isomorphism and hashing` (round G4).

### Round G5 — Generic weighted DP, path folds/aggregates, HLD/LCT weight projection (done)
- `tree_generic.h/.cpp` extended: `tree_path_fn`; `path_nodes`; `fold_path`; `path_sum/path_min/path_max`;
  `max_path_sum`; `tree_max_independent_set` (unique method names 27 → **34**).
  - `path_nodes`: root orientation (parent ignored), validates well-formed, parent-map LCA, a..b inclusive
    order; null/unknown/cycle → false; clears out.
  - `fold_path`: arbitrary accumulator over path; stop early returns true; invalid callback/missing path false;
    `*count` processed nodes.
  - path aggregates use `weight_of`; sum wraps 64-bit unsigned (no signed UB); min/max signed; failures leave out.
  - `max_path_sum` (may be negative single node; empty→0) and MIS (≥0; empty→0) iterative reverse-graph DP via
    `GenericGraph`; malformed → false/out unchanged; matches `Ctree_algo` legacy formulas (random differential).
- `Ctree_hld`: new `build(tree_node*, tree_hld_weight_fn weight, void *ctx)` payload weight projection overload
  (initial position values from provider; default `build(root)` still reads `node->value`); structure/query API
  unchanged; provider ctx forwarded.
- `Ctree_lct`: `tree_lct_weight_fn` provider + `set_weight_provider(fn,ctx)`, `weight_provider()`,
  `weight_provider_ctx()`; `ensure()` uses provider for newly registered nodes only; `clear()` keeps provider;
  copy ctor/assignment copy provider/ctx; default `node->value` unchanged.
- Tests (`generic_main.cpp` 251 → **332** checks): path_nodes/fold_path/path_sum/min/max (negatives, traits,
  Udata, overflow wrap, failure leaves out), max_path_sum/MIS (known/null/single-negative/custom+label traits/
  Udata/malformed/20k deep chain), random 80 legacy trees DP + 3200 path queries vs Ctree_algo/brute; HLD
  provider build (initial values, 5×5 path aggregates vs brute, subtree sums, path_add/point_set, rebuild,
  default build legacy, provider ctx); LCT provider (links, 5×5 aggregates vs brute, value_at, copy
  independence/provider retention, late provider only affects new registrations, clear keeps provider,
  re-registration uses provider). Normal + ASan/UBSan/LSan: `TREE_GENERIC pass=332 fail=0`.
- Regression: smoke 30 sources / 68,077 / real_headers=28; payload 261/0; CLI 228/0; hardening 10 files
  strict-clean; matrix generic_methods=34 files=28 components=28; docs 01/04/07/KB/AGENTS/README/05
  updated (21,715 lines; codebase lines 252,697; docs 250).
- Commit: `Add Ctree_generic weighted DP path and HLD LCT weight providers` (round G5).

### Round G6 — `tree-codec/2` payload serialization + registry resolver (done)
- `tree_payload_codec` (tree_payload.h/.cpp): tag+text codec for one payload.
  - Built-ins: none/bool/i64/u64/f64 (16-hex IEEE-754 bits)/string/bytes (hex, `-` empty).
  - Udata bridge: `udata.<type>` = `<len>:<data>`; signed/unsigned decimals for integer/bool/wchar,
    float/double bits, string/buffer `-`(null)/`.`(empty)/hex; len exact; rejects wstring/void*/arrays.
  - custom.<tag>: hex of ops->to_text; decode requires registry + from_text/clone/destroy; clear errors.
  - Runtime-only wstring/pointer/object rejected; tag ≤128 (custom base ≤64, chars `[A-Za-z0-9_.-]`),
    text ≤1 MiB, Udata len ≤1,000,000; strict range/hex/decimal validation.
- `Ctree_codec`: `format_v2()` (`tree-codec/2`); `encode_v2(root/Ctree)`; `decode_v2(text,out,err,max_nodes,
  registry)`; `decode_auto` header dispatch; v1 format/encode/decode byte-identical and v1-only; v2 line =
  8 fields (`... <label> <payload_tag> <payload_text>`); same structural limits/rules; legacy `data`/`node_id`
  still not serialized; failure clears out + short reason; O(1) root/child construction kept.
- Tests: payload suite 261→365 (all native/Udata scalar/string/buffer/len/null/empty tokens, custom
  registry/errors, malformed tokens/ranges/hex, limits, runtime-only rejects); generic suite 332→395
  (v1/v2 mutual exclusion + decode_auto, rich payload forest with owned custom/Udata/legacy nodes,
  re-encode canonical, equal(match_all), missing registry clears out, encode failures clear out, malformed
  v2 documents/fields/whitespace/CRLF/blank lines/max_nodes, 2000-deep chain). Normal + ASan/UBSan:
  `TREE_PAYLOAD pass=365 fail=0`, `TREE_GENERIC pass=395 fail=0`.
- Regression: smoke 30 sources / 68,077 / real_headers=28; payload 365/0; generic 395/0 (+ASan); CLI 228/0;
  hardening 10 files strict-clean; matrix files=28 components=28 generic_methods=34; docs 01/04/07/KB/AGENTS/
  README/05 updated (22,876 lines; codebase lines 253,858; docs 250).
- Commit: `Add tree payload codec and tree-codec v2 serialization` (round G6).

### Round G7 — `tree-db/2` payload persistence + registry resolver (done)
- `Ctree_db` (`tree_db.h/.cpp`): `Ctree_db_node.payload`, `Node.payload`; payload overloads
  `add_node/add_root/add_child` (const&/&&, legacy value=0), `set_payload` (&/&&), `get_payload`, `payload_of`,
  `clear_payload`; `get_node` copies payload; DB copy/assignment deep-copies payloads (owned custom cloned);
  legacy `update_node/set_value/set_label` preserve payloads; records/legacy fields unchanged.
- Persistence: `format_v2()` = `tree-db/2`; `serialize_v2` (9 columns: `node id parent value type property label
  payload_tag payload_text`, preorder, tree_payload_codec, fail clears out); `deserialize_v2(text,err,max_nodes,
  registry)` strict 9-field + registry; `deserialize_auto` header dispatch; atomic tmp-store assign for both.
  `serialize` stays v1 byte-identical and refuses stores containing payloads (no silent data loss);
  `deserialize` v1-only. `save_file` auto-selects v2 when payloads exist, else v1; `load_file(path,err,registry)`
  auto-detects; temp+fsync+rename unchanged. Runtime-only payloads stay usable in memory but fail v2/save.
- Tests (`generic_main.cpp` 395→**480**): empty v1/v2/auto, mutual rejection + `bad header`; payload
  add/get/set/clear/payload_of/unknown ids/record copy/get_node copy; legacy updates preserve payload; DB copy/
  assignment independence; 9-node rich tree v2 roundtrip (legacy + int/bool/uint/real/string/bytes/Udata null/
  owned custom; fields/parents/indexes/next_id; canonical re-encode; v1 serialize refusal; auto v1/v2); missing
  registry atomic failure; pointer payload in-memory OK but v2/save fail; malformed v2 (columns/tags/text/limits/
  whitespace/CRLF/blank); save/load auto v1/v2 headers + registry + overwrite + empty paths. Normal and
  ASan/UBSan/LSan: `TREE_GENERIC pass=480 fail=0`.
- Regression: smoke 30 sources / 68,077 / real_headers=28; payload 365/0; CLI 228/0; hardening 10 files
  strict-clean; matrix generic_methods=34 files=28 components=28; docs 01/04/07/KB/AGENTS/README/05 updated
  (23,335 lines; codebase lines 254,317; docs 250).
- Commit: `Add tree-db v2 payload persistence and accessors` (round G7).

### Round G8 — Payload-aware `Ctree` CLI + automatic v1/v2 switching (done)
- `tree_action.h/.i`: 29 → **33 BITn actions / 35 words / 33 HELP macros**; new `get-payload` (query),
  `set-payload`/`clear-payload` (modify), `find-payload` (query); dump/export/import/to-codec/from-codec
  help updated for automatic v1/v2.
- `tree.cpp`: built-in CLI custom payload registry (`point`: compare/equal/hash/to_text/from_text/clone/
  destroy; `custom.point`, text `x,y`), used by set/find payload, `--file` load, import, codec v2 decode.
  - `get-payload <id>` prints `id=<id> tag=<tag> text=<token>` (none `none -`; runtime-only payloads error).
  - `set-payload <id> <tag> <text>` / `clear-payload <id>` modify only payload (preserve legacy
    value/label/type/property; legacy update/set-value/set-label preserve payload and save via auto-v2).
  - `find-payload <tag> <text>` decodes token and matches payload canonical equality (int/uint/Udata
    numeric equivalence; `none -` matches payload-less nodes), ascending ids.
  - `dump` selects v2 when any payload exists, else v1; `export`/`import` automated via `save_file`/
    `load_file(registry)`; `to-codec` selects `tree-codec/2` when payloads exist, else v1; DB↔Ctree
    conversion preserves payloads AND legacy value/type/property/label (restores value via set_value);
    `from-codec` uses `decode_auto` + registry; unknown custom files fail cleanly/atomically.
- Tests: `cli_smoke.py` 228 → **303 checks** (+75 payload/auto-v2 cases: i64/u64/string/custom.point/
  udata.int, numeric equivalence, none, clear, unknown ids/bad tokens/unknown custom, legacy-field
  independence, auto v2 dump/export/import/to-codec/from-codec with codec id remap, unknown-custom
  file atomic failure, clear-all back to v1). `actions_check=ok actions=33 words=35`; `cli_smoke
  TREE_CLI pass=303 fail=0`; `demo_check` 52 commands/113 lines/35 words golden unchanged.
- Regression: smoke 30 sources / 68,077 / real_headers=28; payload 365/0; generic 480/0; hardening 10
  files strict-clean; demo ok; objective 254 checks; matrix cli=33/35 files=28 components=28
  generic_methods=34; docs 01/02/03/04/05/06/07, KB47/KB README/ai README/tree-class README/AGENTS
  synchronized (23,641 lines; codebase 254,619 lines / 455 action rows).
- Commit: `Add tree CLI payload commands and auto v2 switching` (round G8).

### Round G9 — Generic ordered map `Ctree_map<K,V,Cmp>` + `Ctree_payload_map` (done)
- New `src/tree/tree_map.h` (header-only AVL template + runtime payload map) and `tree_map.cpp`;
  `tree.h` umbrella includes it. New module → 61 files (29 cpp + 30 h + 1 i), 24,809 lines; components 29;
  VS 7643 items / 7486 src (ClCompile 3671 / ClInclude 3872 / None 95); real_headers 29; build sources 31.
- `Ctree_map<Key,Value,Compare = std::less<Key>>`: Node key/value/height/size/left/right/parent;
  insert (const&/&&), insert_or_assign (const&/&&; returns true when new key), erase, contains, find
  (const/nonconst pointer), get, operator[] (inserts Value()), count, size/height/empty, min/max,
  floor/ceil (<=/>= under Compare), predecessor/successor (strict </>), kth (0-based), rank (strictly
  smaller count), inorder/inorder_keys/inorder_values, validate, clear, swap, copy/move/assign.
  AVL rotations maintain parent/height/size; O(log n) worst case; validate is iterative and detects
  bad bounds/balance/height/size/parent/cycles/shared nodes/duplicates; failed queries keep out params.
- `Ctree_payload_map` (Object): tree_payload keys and values; default canonical payload order or custom
  `tree_payload_key_cmp`+ctx; insert/erase/contains/get_value/find_value/operator[]/count/min/max/floor/
  ceil/predecessor/successor/kth/rank/inorder(_keys/_values)/validate/clear/copy/move; key/value payload
  copies (owned custom cloned, borrowed raw pointers stay borrowed); find_value returns mutable pointer
  (value change does not affect key order); `get_value` avoids hiding Object::get(void*).
- Tests (`generic_main.cpp` 480 → **668**, normal + ASan/UBSan/LSan: `TREE_GENERIC pass=668 fail=0`):
  Ctree_map basic/duplicate/operator[]/all queries/inorder/copy-move-self-assign/erase shapes; sorted
  1..31 AVL bound + erase all; descending comparator semantics; string keys; Point keys/values custom
  compare; corruption validate (height/size/parent/order/cycle/shared then repair); 5000 random ops vs
  std::map with periodic validate/inorder/height/copy independence; payload map int/uint/Udata key
  equivalence, string/Udata-string/bytes distinct, owned/borrowed custom, mixed canonical order,
  pointer/Object/custom comparators, find_value mutation, copy/move/clear/out-preserve; 3000 random ops
  (three numeric key forms) vs std::map<long long,string> with validate/inorder/height/copy checks.
- Regression: smoke 31 sources / 68,077 / real_headers=29; payload 365/0 (31 sources); CLI 303/0;
  actions_check 33/35; hardening 10 files strict-clean; matrix files=29 components=29 generic_methods=34
  cli=33/35 vs=7643/7486; docs 01/03/04/05/06/07, KB47/KB README/READMEs/AGENTS/VS docs synced
  (codebase files 7391, lines 255,787, class_decls 2845, action_rows 455).
- Commit: `Add generic AVL map and payload-key map` (round G9).

### Round G10 — Map bidirectional iterators/ranges + advanced payload keys (done)
- `tree_map.h`: `Ctree_map::iterator`/`const_iterator` (`basic_iterator<IsConst>`): deref proxy with
  read-only `.first/.key` (const Key&) and mutable `.second/.value` (Value&; const for const_iterator),
  chained `operator->`; `++/--` prefix/postfix, `--end()` to maximum, iterator→const_iterator conversion,
  const comparison, `std::distance`/iterator_traits. `begin/end/cbegin/cend` (begin = leftmost node;
  fixed from initial root bug), `lower_bound/upper_bound/equal_range/find_it`, inclusive `range(lo,hi)`
  (empty if hi<lo), `range_count`, `erase(iterator)` (returns successor), `erase(const_iterator)`,
  `erase(first,last)` (returns last), safe erase(end), iterator stability across other insert/erase
  (AVL rotations keep nodes), map copy/move invalidates.
- `Ctree_payload_map`: `Node`/`iterator`/`const_iterator` typedefs + same begin/end/cbegin/cend/bounds/
  equal_range/find_it/range/range_count/erase(iterator|const_iterator|range) wrappers.
- Tests (`generic_main.cpp` 668 → **786**, normal + ASan/UBSan/LSan: `TREE_GENERIC pass=786 fail=0`):
  - Ctree_map: forward/reverse/const/conversion/postfix/value mutation/`find_it`/lb/ub/equal_range/range/
    range_count/inverted/outside/iterator stability/erase iterator/range/const/end/empty/all; descending
    comparator iterator semantics; string ranges; 2000-op random iterator differential vs std::map
    (erase-by-iterator successor, find_it/lb/ub, range/range_count, forward/reverse walk, validate).
  - Ctree_payload_map: 5-key iterator suite with cross int/uint/Udata bounds/ranges, stability, erase
    iterator/range/const; 1500-op random iterator differential; Udata numeric equivalence (real/double/
    llong), Udata string null/empty/native, Udata buffer null/empty/native bytes, wstring keys, typed
    pointer-array key, mixed none/bool/int/string/bytes/wstring/pointer/object/custom strict order,
    Object-name + ctx reverse/same-name distinct/copy ctx, pointer-target + ctx reverse/move ctx,
    owned/borrowed custom key lookup/erase/copy lifetime.
- Metrics: tree lines 24,809 → 25,308; files/components/VS/real_headers/build_sources unchanged;
  codebase 256,286 lines.
- Regression: smoke 31 sources / 68,077 / real_headers=29; payload 365/0; CLI 303/0; actions 33/35;
  hardening 10 files strict-clean; demo 52; objective 254; matrix files=29 components=29 cli=33/35
  vs=7643/7486; docs 01/03/04/05/06/07, KB/README/AGENTS synced.
- Commit: `Add map iterators ranges and advanced payload keys` (round G10).

### Round G11 — Value transforms/pruning/zip/compare + canonical structural hash (done)
- `tree_generic.h/.cpp`: new `tree_value_fn`/`tree_zip_fn`; `Ctree_generic` unique methods 34 → **39**:
  - `map_values(root/Ctree, fn, ctx, out)`: deep clone preserving order/labels/type/property/legacy value;
    per-node payload from `fn(ctx,src,out)`; null root/empty forest true; malformed or callback false clears
    out; shared forest roots cloned once; iterative.
  - `prune_clone(root/Ctree, keep, ctx, out)`: kept nodes deep-copied; dropped nodes' kept descendants
    promoted to nearest kept ancestor or become roots; order preserved; returns kept count (null args → 0,
    out cleared); cycle/shared visited once; null children skipped; iterative.
  - `zip_values(a,b,fn,ctx,out)`: requires identical ordered shape; per-node value from
    `fn(value_of(a), value_of(b))`; labels/type/property/legacy value from a; both-null true; one-null/
    shape mismatch/malformed/abort → out cleared false.
  - `compare(root/Ctree,out,traits,flags)`: lexicographic ordered-tree comparison: values→label→type→
    property→child_count→children; null==null 0, null<nonnull (other validated); malformed false/out
    unchanged; forest by roots then root count; out==0 iff equal() with same flags.
  - `canonical_hash(root/Ctree,out,traits,flags)`: rooted unordered structural hash (same as
    rooted_iso_hash); forest hashes sorted non-null root hashes (root-order independent, stable empty
    forest, malformed root false); iterative.
- Tests (`generic_main.cpp` 786 → **872**, normal + ASan/UBSan/LSan: `TREE_GENERIC pass=872 fail=0`):
  map_values describe/inc/abort/null/forest/malformed/20k chain; prune promotion/root promotion/child
  promotion/forest/payload copy/cycle/shared/null child/50 random vs recursive brute/20k chain;
  zip join/sum/abort/shape/null/malformed/order/5000 chain; compare flags/order/count/null/malformed/
  traits/forest/60 random equal+antisymmetry/transitivity/20k chain; canonical_hash root/forest/flags/
  null/cycle/empty. ASan found and fixed two leaked test Points.
- Metrics: tree lines 25,308 → 25,802; generic_methods 34 → 39; other file/VS/component counts unchanged;
  codebase 256,780 lines.
- Regression: smoke 31 sources / 68,077 / real_headers=29; payload 365/0; CLI 303/0; actions 33/35;
  hardening 10 files strict-clean; demo 52; objective 254; matrix files=29 components=29 cli=33/35
  vs=7643/7486; docs 01/03/04/05/06/07, KB/README/AGENTS synced.
- Commit: `Add generic value transforms prune zip compare and canonical hash` (round G11).

### Round G12 — Udata 32-type conformance + Object* shared ownership and visitor (done)
- `tree_payload.h/.cpp`:
  - Public Udata conformance helpers: `udata_type_count()` (32), `udata_type_at`, `udata_type_is_numeric`
    (14), `udata_type_is_typed_pointer` (13), `udata_type_is_codec_serializable` (16 = 14 numeric + string +
    buffer); `udata_type_name/from_name/valid` verified across all 32 names; out-of-range invalid.
  - Object* ownership: new `make_owned_object(Object*)` / `make_object(Object*, bool)` using a
    `std::shared_ptr<Object>` control block with virtual-deleting custom deleter. Copies/assignments/containers
    share the same Object identity; the last payload copy deletes it; borrowed objects are never deleted;
    null objects never become owned. Move transfers; `format()` shows `object(owned,0x...)` for owned;
    `is_owned()/object()/get_udata` work; object payloads remain runtime-only (codec/DB v2 reject).
    `tree_payload` copy/swap/reset updated; `make_uda...` untouched.
- `tree_generic.h/.cpp`:
  - `tree_object_visit_fn`; `Ctree_visitor::visit_object(node,Object*,owned,depth,parent,index)` default
    continue; `Ctree_generic::walk_objects(root/Ctree, order, visitor|fn, ctx?, stats?)` dispatches only
    object-kind nodes (non-object nodes continue), follows walk skip/stop/invalid/stats semantics, iterative,
    cycle/shared safe, forest root index = root position; also fixed walk forest root index (previously 0).
  - `Ctree_generic` unique methods 39 → 40.
- Tests:
  - `payload_main.cpp` 365 → **710**: 32-type loop (make/type/len/tag/format/get_udata/copy/move/equal/hash/
    order/codec serializable vs rejected), null string/wstring/buffer/void_p/pointer-array semantics,
    malformed buffer ranges, invalid enums, 13 pointer-array content compare/hash; Object ownership
    borrowed/owned/shared copies/last-delete/move/destructor/null/format/get_udata/codec rejection; normal
    + ASan/UBSan/LSan: `TREE_PAYLOAD pass=710 fail=0`.
  - `generic_main.cpp` 872 → **925**: walk_objects preorder/postorder tags/fields/owned/borrowed/null object,
    visitor visit not called, callback overload, forest order/root index/depth, skip/stop/invalid/bad order/
    null callback/stats; object payload through find_if/equal/compare/hash_node/canonical_hash/map_values/
    filter_clone/prune_clone/zip_values/walk_objects; node set/replace/clear, Ctree copy/clear, DB memory copy
    + v2 reject, payload map key/value, Ctree_map value lifetimes; ASan/LSan: `TREE_GENERIC pass=925 fail=0`.
- Metrics: tree lines 25,802 → 25,995; generic_methods 39 → 40; payload 710; generic 925; codebase 256,973
  lines; other counts unchanged.
- Regression: smoke 31 sources / 68,077 / real_headers=29; CLI 303/0; actions 33/35; hardening 10 files
  strict-clean; demo 52; objective 254; matrix files=29 components=29 cli=33/35 vs=7643/7486; docs
  01/03/04/05/06/07, KB/README/AGENTS synced.
- Commit: `Add Udata conformance and shared object payload visitor` (round G12).

### Round G13 — Payload randomized fuzz + ASan/UBSan/LSan gate + lifetime stress (done)
- New `ai/tree-class/validation/payload_fuzz_main.cpp` (~1,080 lines) and `payload_fuzz_check.py`;
  standalone deterministic fuzz with `--seeds/--steps` (normal default 6×250), `--asan` (3×80),
  `--compiler`, and determinism verification (seeds=2 steps=30 identical stdout).
- Six per-step groups: payload invariants across all kinds/32 Udata/custom text ops/object/pointer
  (copy/move/assign, hash/format, codec roundtrip+canonical re-encode/runtime reject, pairwise
  compare antisymmetry/equal⇔compare0/hash, int↔Udata equivalence); tree-codec/2 random tree
  roundtrip/equal(all)/decode_auto/re-encode + 1–3 byte mutation atomicity/garbage; tree-db/2 random
  DB roundtrip/re-encode/payload equality + mutation atomicity/validate/garbage; generic random tree
  copy/map_values identity/filter_clone/prune_clone keep-all/zip pick-a/compare/canonical_hash/sibling
  swap structure iso + Ctree_map 20-op and Ctree_payload_map 16-op std::map differentials; lifetime
  stress with owned FuzzPoint alloc/free counters and owned FuzzObj alive counters through Ctree/DB/
  payload map/Ctree_map copies/clears/map_values (per-step balance); mutation/edge Udata + garbage
  decoders.
- Results: `TREE_PAYLOAD_FUZZ pass=95520 fail=0 seeds=6 steps=250` (normal, determinism ok);
  ASan/UBSan/LSan `pass=15234 fail=0 seeds=3 steps=80`; no leaks/UB. Counts in matrix validation
  `payload_fuzz_check.py` + `payload_fuzz_checks`/`payload_fuzz_asan_checks`.
- No src/tree changes → files 61 / 25,995 lines / VS / real_headers 29 unchanged; codebase counts unchanged.
- Docs: 04 §1/§2.1/§5, 07 §4.12 + plan row, 01/KB47/KB README/READMEs/AGENTS gate lines, 05 regenerated.
- Regression: payload 710/0; generic 925/0; smoke 31 sources / 68,077 / real_headers=29; CLI 303/0; actions
  33/35; hardening 10 files; demo 52; objective 254; matrix files=29 components=29 generic_methods=40
  cli=33/35 vs=7643/7486.
- Commit: `Add deterministic payload fuzz suite with ASan gate` (round G13).

### Round G14 — Benchmark suite for payload/map/generic/codec v2 + optimization (done)
- `bench_main.cpp` 187 → **219 checks**: added `payload_family` (6 checks; m=5000 mixed
  int/string/Udata/real/bytes/owned custom: build, copy+hash, sort, codec roundtrip + canonical
  re-encode), `payload_map` (6; m=10000 int/Udata keys vs std::map insert/find/erase/inorder/
  missing/value spot), `template_map` (3; m=10000 Ctree_map<long long,long long> and
  Ctree_map<long long,tree_payload>), `generic_payload_ops` (9; m=5000 tree map_values/filter/
  prune/zip/compare/walk/canonical_hash), `payload_codec_db` (8; m=5000 custom/Udata/string/int
  tree v2 codec + DB v2 build/serialize/deserialize/validate/re-encode). New 32 checks.
- Measured n=50000: total 2653ms (2350–2950 load-dependent; five new benches ~280ms);
  --quick n=10000 ~427ms; counts stable deterministic.
- Optimization in `src/tree/tree_generic.cpp`: `validate_shape` uses `std::unordered_set` for
  membership; `GenericGraph` dropped unused `std::map<const tree_node*,size_t> index`; graph
  build uses local `unordered_set` for duplicate/cycle detection. Shared by equal/compare/
  map_values/filter/prune/hash/iso/canonical_hash; O(n log n) membership → amortized O(1).
  Measured 5000-node payload tree canonical_hash 9.0 → 5.5ms (~-39%); outputs/hashes unchanged
  (generic 925/0, payload fuzz 95,520/0, smoke 68,077/0).
- Benchmark cleanup: `payload_map` find uses single find_value (was double lookup + per-key
  expected string), find 21.6 → 10.8ms.
- Metrics: bench_checks 187→219; tree lines still 25,995 (net 0), files 61, generic_methods 40,
  VS/codebase/real_headers unchanged. Docs 01/04/05/06/07, KB/READMEs/AGENTS/PROGRESS updated.
- Regression: smoke 31 sources / 68,077 / real_headers=29; generic 925/0 (+ ASan 925/0);
  payload fuzz normal 95,520/0 + determinism; hardening 10 files zero warnings; matrix
  files=29 components=29 algo=36 generic_methods=40 cli=33/35 vs=7643/7486.
- Commit: `Add payload map generic and codec benchmarks with set optimization` (round G14).

### Round G15 — Strict-warning/portability hardening for tree_map and G12+ code (done)
- `hardening_check.py`: added `tree_map.cpp` (instantiates `tree_map.h` with `tree_payload` key/value)
  to `HARDEN_FILES` → 10 → **11**; strict `-Wpedantic -Wconversion -Wsign-conversion -Wshadow -Werror`
  zero warnings; source audit over all `src/tree` clean; `hardening_check=ok files=11 warnings=0
  m32=skipped source_audit=ok`.
- `tree_map.h` cleanup (from G9 TODO): removed unused `parent` parameters from `insert_rec`,
  `insert_move_rec`, `insert_or_assign_rec`, `insert_or_assign_move_rec`; simplified public
  `insert`/`insert`/`insert_or_assign`/`insert_or_assign` (single root call + root parent fixup).
  `tree_map.cpp` compiles clean even **without** `-Wno-unused-parameter`; behavior unchanged
  (generic 925/0, payload fuzz 95,520/0 + determinism).
- Portability: no bare `long`/platform width assumptions in `tree_map`; `portability64_audit.py --check`
  errors=0 warnings=1 (pre-existing unrelated uri warning).
- Metrics: tree lines 25,995 → **25,963** (−32; 61 files, 29 cpp + 30 h + 1 i); codebase-map 256,941
  lines; hardening_files 10 → 11; generic_methods 40; VS 7643/7486; class_decls 2845.
- Docs: 01/02/04/05/06/07, KB47/KB README/ai README/tree README, AGENTS, objective_check
  (`hardening_files: 11`), matrix + tool needles.
- Regression: hardening 11/0; generic 925/0; payload fuzz 95,520/0; smoke 68,077/0; payload 710/0;
  CLI 303/0; actions 33/35; demo 52; bench 219/0; objective 254; vs/survey/portability/hygiene green.
- Commit: `Harden tree_map strict warnings and remove unused insert params` (round G15).

### Round G16 — Docs/KB/AGENTS/README/matrix sync + runnable example (done)
- New runnable example `ai/tree-class/examples/generic_payload_demo.cpp` (~510 lines) + gate
  `ai/tree-class/validation/examples_check.py`: builds 31 sources (stub + all src/tree cpp), runs
  twice for byte-identical output, checks 27 required `example: ok` steps; result
  **`TREE_EXAMPLE pass=28 fail=0`**, 27 required steps, determinism ok.
  Covers native payload/int↔Udata; Udata 32 helpers + typed array + runtime reject + Udata string
  codec; owned custom Point + text codec/registry; owned/borrowed/null Object* + walk_objects +
  Ctree copy sharing + clear counts; generic equal/compare/canonical_hash/rooted_iso_hash/
  isomorphic/map_values/filter_clone/prune_clone/zip_values/walk/find_value/sum_weights;
  Ctree_map + Ctree_payload_map iterators/lower_bound/range/inorder; codec v2 + DB v2 roundtrips;
  final alloc/free + alive balance. Fixed during bring-up: buffer format check (`string[...]`),
  dangling Udata string in sample, `sum_weights` out-param signature, `insert_or_assign` returns
  false on replace (G9 contract).
- Docs sweep: rewrote `doc/tree/06-audit-report.md` for current legacy+G1–G16 state (current counts,
  gates, round summary, known limits); fixed stale 02 bench (187→219/≈2650ms), 01/04/KB/READMEs;
  added G16/§6.1 runnable example + §6.2 CLI payload walkthrough to 07; doc04 §2.0 example gate;
  doc03 G13–G16 summary; KB47 added tree_payload/tree_generic rows + current validation/hardening;
  KB README/ai README/tree README removed duplicate/stale bench/hardening/220/190/26-cpp lines.
- Matrix: snapshot 2026-12-30, generic_round 16, `example_checks=28`, validation entry
  `examples_check.py`, gates payload_fuzz/examples, docs includes example, Ctree 33/35 actions,
  summaries for tree_payload/Ctree_generic/Ctree_map; doc05 regenerated; tool needles for
  `TREE_EXAMPLE pass=28`, `examples_check.py`, `generic_payload_demo.cpp`.
- No src/tree changes: 61 files / 25,963 lines; VS 7643/7486; codebase 256,941 lines unchanged.
- Regression: examples 28/0; matrix docs=ok; objective 254; example determinism; all prior gates
  unchanged (smoke 68,077/0, payload 710/0, generic 925/0, payload fuzz 95,520/0, bench 219/0,
  hardening 11/0, CLI 303/0, demo 52/0).
- Commit: `Add runnable generic payload example and sync docs` (round G16).

### Round G17 — CLI/DB/demo payload round-trip and golden refresh (done)
- `doc/tree/demo/run_demo.sh`: added 36 payload commands to the 52-command demo (total **88 commands**,
  **189 lines** golden): `pay.db` 3-node tree; `set-payload` i64 42 / custom.point 312c32 / udata.int 2:9;
  `get-payload`/`find-payload` all three; u64↔i64 numeric equivalence; clear→`none -` and find none;
  restore; error paths (`custom.unknown` → `error: unknown custom payload tag`, `get-payload 99` →
  `error: unknown id`); count/validate; `dump` → `tree-db/2` 9 columns; export/import + get-payload;
  to-codec/from-codec + get-payload/find-payload/validate.
- Golden `doc/tree/demo/expected_output.txt` regenerated (88 `$ tree_cli` lines, final
  `tree demo: PASS commands=88`); `demo_check.py` reads `demo_commands` from matrix, verifies 88/189,
  checks 11 required excerpts including payload round-trip (set/get/find/dump v2/export/to-codec).
- `doc/tree/02-tree-cli.md`: 189 行/88 命令, payload coverage, new excerpts, G17 notes; `demo_check`
  command output; `tree_matrix.json` demo_commands 88 / demo_lines 189 / validation result; objective
  golden `commands=88`; tool needles `commands=88`/`tree-db/2`/`custom.point`/`udata.int`; doc05 regenerated.
- Docs 01/04/06/07, KB47/tree README/AGENTS updated; PROGRESS G17 done.
- Verification: `tree_demo=ok commands=88 lines=189 words=35 docs=ok errors=0`; `actions_check=ok
  actions=33 words=35 errors=0`; `TREE_CLI pass=303 fail=0`; matrix/objective green; no src changes.
- Commit: `Add payload round-trip to tree CLI demo and refresh golden` (round G17).

### Round G18 — Full audit: objective checker, matrix/coverage, edge/limits review (done)
- `objective_check.py` upgraded from legacy 254 checks to **G1–G18 + legacy** coverage:
  - G classes/headers (`tree_payload`, `tree_payload_registry`, `tree_payload_codec`,
    `Ctree_generic`, `Ctree_visitor`, `Ctree_map`, `Ctree_payload_map`) and API symbols
    (`udata_type_count`, `udata_type_is_codec_serializable`, `make_owned_object`, `is_owned`,
    `make_udata/get_udata`, `make_custom`, `walk_objects`, `visit_object`, `tree_object_visit_fn`,
    `map_values`, `prune_clone`, `zip_values`, `canonical_hash`, `rooted_isomorphic`, `max_path_sum`,
    `lower_bound`, `range_count`);
  - G13/G14/G16/G17 gates/scripts/assets `payload_fuzz_main/check`, `examples_check`,
    `generic_payload_demo.cpp`, `doc/tree/07`;
  - PROGRESS G1–G18 rows done + G1–G18 logs (G19/G20 pending);
  - matrix counts (payload 710, generic 925, payload fuzz 95,520/15,234, example 28/27 steps,
    bench 219, hardening 11, demo 88/189, lines 25,963, components 29, algo 36, generic methods 40),
    components/files exist, 13 validation entries (12 automated gates + ASan), 8 gate groups, limits≥16;
  - docs/KB/README/AGENTS consistency for all G gates, `commands=88`, example, API phrases;
  - audit report G1–G18 phrases and boundary review markers.
  Result: **`tree_objective=ok checks=539 rounds=20 errors=0`**.
- Edge/limits review: added 4 G18 boundary entries + refreshed matrix `limits` (17 items) and
  `07-generic-payload.md` §5: payload/Object ownership not thread-safe; `Ctree_map` key/value/Compare
  requirements + comparator lifetime; codec limits (tag 128/base 64/text 1 MiB/udata len 1e6,
  v2 1e6 nodes/label 1 MiB); `walk_objects`/`walk_enter_leave` callback/index rules; runtime-only
  payload rejection and owned-custom clone-failure degradation; deterministic fuzz/example Linux-only.
- Matrix/coverage review: snapshot 2026-12-30, generic_round 18; counts unchanged (61 files/25,963
  lines/29 cpp/30 h/1 i; 29 components; 36 algos; 40 generic methods; 33/35 CLI); 12 validation
  entries; 17 limits; 9 gates; all component files exist.
- `06-audit-report.md` refreshed to G18 final audit (current counts, objective 539, G18 section,
  review checklist); `07` §4.17/§5 G18; docs/README/KB/AGENTS objective count synced; doc05 regenerated.
- Commit: `Update objective audit for G18 payload gates and limits` (round G18).

### Round G19 — Full regression: all gates green, no fixes required (done)
- Re-ran the complete matrix (2026-12-30):
  - smoke: `build ok (31 sources)`; `TREE_ALGO pass=68077 fail=0`; `real_headers=ok files=29`; PASS
  - payload: `TREE_PAYLOAD pass=710 fail=0`; `--asan` 710/0; PASS
  - generic: `TREE_GENERIC pass=925 fail=0`; `--asan` 925/0; PASS
  - payload fuzz: normal `TREE_PAYLOAD_FUZZ pass=95520 fail=0 seeds=6 steps=250` + determinism ok;
    `--asan` `pass=15234 fail=0 seeds=3 steps=80`
  - full fuzz: normal `TREE_FUZZ pass=21810 fail=0 seeds=10 steps=120` + determinism ok;
    ASan `pass=5876 fail=0 seeds=4 steps=80`; PASS
  - bench: `TREE_BENCH pass=219 fail=0 n=50000 total_ms=2489.878` (standalone; new 5 groups ~289ms)
  - hardening: `hardening_check=ok files=11 warnings=0 m32=skipped source_audit=ok`
  - demo: `tree_demo=ok commands=88 lines=189 words=35 docs=ok errors=0`
  - example: `TREE_EXAMPLE pass=28 fail=0` (27 steps, determinism ok)
  - CLI/actions: `TREE_CLI pass=303 fail=0`; `actions_check=ok actions=33 words=35 errors=0`
  - matrix/objective/VS/survey/portability/hygiene: `files=29 components=29 algo=36 cli=33/35 docs=ok
    vs=7643/7486`; `tree_objective=ok checks=539 rounds=20 errors=0`; `vs_project_sync=ok projects=3`;
    `codebase-map=ok packages=103 files=7391 actions=455`; `portability64 errors=0 warnings=1`;
    `hygiene: scanned=9097 errors=0 warnings=0`.
- No defects found; no source/test changes required. Matrix bench timing refreshed to G19 2490ms;
  audit report §5.2 and docs 04/07 updated; G20 remains for closeout/remote verification.
- Commit: `Record G19 full regression results and refreshed bench timing` (round G19).

### Round G20 — Final closeout: docs, PROGRESS, objective 545, push/remote verification, goal close (done)
- Final state: G1–G20 all `done`; legacy 20 rounds + generic payload campaign complete.
- Objective checker upgraded for closeout: G1–G20 rows done + G1–G20 log headings, audit G19/G20 and
  final-closeout wording; result **`tree_objective=ok checks=545 rounds=20 errors=0`** (was 539 at G18).
- Source: `src/tree` **61 files / 25,963 lines** (29 `.cpp` + 30 `.h` + 1 `.i`), unchanged since G15;
  `Ctree_algo` 36 methods; `Ctree_generic` 40 unique methods; CLI 33 actions/35 words; 29 components.
- Final validation evidence (G19 full regression, recorded in 06 §5.2): smoke 68,077/0 (31 sources,
  real_headers 29); payload 710/0 (+ASan 710/0); generic 925/0 (+ASan 925/0); payload fuzz
  95,520/0 + ASan 15,234/0; full fuzz 21,810/0 + ASan 5,876/0; bench 219/0 (n=50k, 2490ms);
  hardening 11/0; demo 88/189; example 28/0; CLI 303/0; actions 33/35; matrix/objective/VS/survey/
  portability/hygiene green.
- Docs: 06-audit-report final G1–G20 closeout (§5.2/§5.3); 07 §4.19; 01/04/KB/README/AGENTS final
  status; matrix snapshot 2026-12-30, generic_round 20, objective result 545; doc05 regenerated.
- Commit/push: `Finalize generic payload campaign docs and closeout`; push retried per network rule
  (max 3) with remote `origin/master` / clean-tree verification reported in the final summary.
- Goal: mark complete after remote verification and final evidence collection.

## Campaign O — Error Audit & Optimization (O1–O20)

| 轮次 | 重点 | 状态 |
| --- | --- | --- |
| O1 | Static analysis, DB atomic temp security (O_EXCL/symlink), codec/B-tree/payload cleanup, robustness suite | done |
| O2 | `tree_payload` numeric/Udata/codec boundary audit + fixes | done |
| O3 | `Ctree_map`/`Ctree_payload_map` iterators/erase/ranges/comparator/copy-move audit | done |
| O4 | `Ctree_generic` walk/visitor/walk_objects/enter-leave/skip-stop/cycles audit | done |
| O5 | `tree_generic` compare/equal/iso/hash/predicates + traits differential audit | done |
| O6 | `tree_generic` transforms/prune/zip/path/DP overflow/negative/shared forest audit | done |
| O7 | `tree_codec` parser/encoder boundaries/mutations/CRLF/binary/limits/registry | done |
| O8 | `Ctree_db` in-memory API/index/validate/deserialize v1-v2-auto/mutation atomicity | done |
| O9 | CLI arg parsing/file/aliases/payload/errors/exit codes/help | done |
| O10 | `Ctree`/`tree_node` ownership/copy/self-assign/cycles/external nodes/exception safety | done |
| O11 | HLD/LCT/LCA/RMQ/iso/centroid/heaps/trie/segment/Fenwick/UF boundary/deep-stack audit | done |
| O12 | BST/AVL/RB/B/B+/Treap/Splay delete/order-stat/validate/deep differential audit | done |
| O13 | Hot-path profiling and optimization (payload compare/hash/copy, generic, map, DB, codec) | done |
| O14 | Deep memory/UB sanitizer pass (ASan/UBSan/LSan + `_GLIBCXX_DEBUG` + analyzers) | done |
| O15 | Fuzz expansion: new adversarial/differential groups and regression seeds | done |
| O16 | API/contract/examples/KB/matrix documentation sync and limits update | done |
| O17 | Portability/64-bit/warnings/Windows-branch inspection and hardening | done |
| O18 | Full audit: O-campaign objective checker, matrix/coverage/limits review | done |
| O19 | Full regression all gates (smoke/payload/generic/robustness/fuzz/bench/CLI/demo/repo) | done |
| O20 | Final closeout: docs/PROGRESS/audit, commit/push, remote verify, goal close | done |

### Round O1 — Static analysis + DB atomic temp-file security + robustness suite (done)
- Static analysis: `cppcheck --enable=warning,performance,portability` on all `src/tree` found:
  `tree_codec.cpp` duplicated nested state check; `tree_btree.cpp` uninitialized local `Frame` members;
  `tree.cpp` C-style cast; `tree_payload.cpp` float-token decode false positive. `g++ -fanalyzer` on core
  files clean; `-D_GLIBCXX_DEBUG -D_GLIBCXX_ASSERTIONS` payload 710/0 + generic 925/0.
- Fixed `Ctree_db::save_file` temp-file security/TOCTOU: predictable `<path>.tmp` + `fopen` replaced by
  `<path>.tmp.<pid>.<attempt>` created with `O_WRONLY|O_CREAT|O_EXCL` (Windows `_O_CREAT|_O_EXCL|_O_BINARY`),
  up to 128 EEXIST retries; new `db_write_all` handles short writes/EINTR; keeps fflush/fsync/close/rename
  atomic replace and cleanup. Legacy `<path>.tmp` files/symlinks are never followed or overwritten.
  Added `<fcntl.h>/<sys/stat.h>/<process.h>` includes and `db_temp_path`/`db_open_exclusive_temp` helpers.
- Cleaned codec duplicate `if`, `static_cast` in `tree.cpp`, B-tree `Frame` constructors, float decode refactor.
  After fixes `cppcheck` reports 0 findings on `src/tree`.
- New gate `robustness_main.cpp` + `robustness_check.py`: 35 checks (DB legacy/candidate symlink attacks,
  legacy regular temp preserved, missing directory error/no residue, normal save no temp leftovers; float
  Udata codec 1.0/-0.0/+inf/NaN roundtrip + known tokens; codec duplicated header atomic reject, CRLF empty
  forest). Result `TREE_ROBUSTNESS pass=35 fail=0` (normal + ASan/UBSan/LSan 35/0).
- Metrics: tree 25,963→26,056 lines (+93), codebase 257,034; files 61; robustness_checks=35; matrix
  validation 14 entries, gates 9 groups; docs 08 added; 01/04/06/07/KB/README/AGENTS/tool/objective synced.
- Regression: smoke 68,077/0; payload 710/0; generic 925/0; CLI 303/0; hardening 11/0; robustness 35/0
  (ASan 35/0); matrix docs=ok; objective updated for O1.
- Commit: `Harden Ctree_db temp files and fix static analysis findings` (O1).

### Round O2 — tree_payload numeric/Udata/codec boundary audit + custom compare fix (done)
- Found and fixed a real asymmetry in `tree_payload.cpp::compare_custom`: when A has no compare/equal and B has
  only equal (same tag, distinct ops tables) and B.equal(a,b) is true, it returned +1 instead of 0, so
  compare(A,B)>0 while compare(B,A)==0. Fixed to return 0; added duplicate-tag ops regression (both directions
  equal, operators consistent).
- Added 33 adversarial checks to `robustness_main.cpp` (35 → **68**): 67-value cross-type numeric total
  order/equality/hash property matrix (bool/int/uint/real/Udata scalars incl. LLONG_MIN/MAX, ULLONG_MAX, 2^63,
  -0.0, ±inf, NaN, 1e19, 2^64), known canonical equivalences (1 across kinds, LLONG_MIN == -2^63, 2^63 uint ==
  2^63 real, NaN real/float, -0.0), conversion boundaries (to_int/to_uint/to_real incl. 2^63, fractional, Udata
  bool/ll/ull/NaN), codec boundaries (i64/u64 overflow/limits, malformed udata tokens, uppercase float bits,
  Udata len preservation, binary string roundtrip, null/empty tokens, bytes).
- Results: `TREE_ROBUSTNESS pass=68 fail=0`; ASan/UBSan/LSan 68/0; payload 710/0; generic 925/0; cppcheck
  0 findings. No other payload numeric/Udata/codec defects found.
- Metrics: tree lines 26,056 unchanged; robustness_checks=68; optimization_round=2; docs 08 §4 + current docs
  (01/04/06/07/KB/README/AGENTS/matrix/tool/objective) synced; doc05 regenerated.
- Commit: `Fix payload custom compare symmetry and audit numeric boundaries` (O2).

### Round O3 — Ctree_map/Ctree_payload_map iterators, exception safety, range_count optimization (done)
- Fixed real exception-safety defects in `tree_map.h`: copy assignment was clear-then-clone (destination lost and
  partial clone leaked if Key/Value copy threw); clone_subtree now cleans partial nodes via destroy_subtree
  (try/catch rethrow); copy assignment is copy-and-swap (strong guarantee). Move assignment now moves into a
  temporary then swaps (a throwing comparator copy can no longer leave two maps owning the same nodes).
- Optimized `Ctree_map::range_count` from O(k+log n) walk to O(log n) using `rank(hi)-rank(lo)+contains(hi)`;
  verified against 225 boundary pair differential.
- Added 253 checks to `robustness_main.cpp` (68 → **321**): ThrowingKey copy-ctor/copy-assign/move-assign
  exception safety (ASan no leaks), iterator --end/forward/reverse/postfix/const conversion, full query
  differential vs std::map, erase(iterator/range/end/all) and iterator stability, stateful ReverseLess
  copy/move/assign/swap/self, payload-map custom comparator+ctx copy/move/assign/self.
- Results: `TREE_ROBUSTNESS pass=321 fail=0` (+ASan/UBSan/LSan 321/0); payload 710/0; generic 925/0; smoke
  68,077/0; hardening 11/0; matrix/objective synced.
- Metrics: tree 26,056→26,073 lines (+17); codebase 257,051; robustness_checks=321; optimization_round=3.
- Commit: `Fix map copy/move exception safety and optimize range_count` (O3).

### Round O4 — Ctree_generic traversal/visitor/enter-leave boundary audit (done)
- Fixed three real traversal defects in `tree_generic.cpp`:
  1. `walk_inorder` root frame hardcoded index 0 (`Frame(root,0,nullptr,0)`) so forest inorder roots after the first
     reported root index 0 instead of their root position; now uses `root_index` (pre/post/level were correct).
  2. `walk`/`walk_forest` with `visit==nullptr` and `walk_enter_leave` with null enter/leave dereferenced null
     callbacks; now validated up front and return `tree_walk_invalid` with `stats.invalid=true` even for empty/null roots.
  3. Unsupported `TreeOrder` with null root/empty forest returned continue because walk_one was never called; order/
     callback validation now happens before traversal in `walk_forest_impl` (also covers `walk_objects` empty inputs).
- Added 34 checks to `robustness_main.cpp` (321 → **355**): forest inorder order/root indices/parent/depth, all orders'
  root index, null callbacks/order/empty/null inputs for walk/walk_forest/walk_objects, enter/leave valid forest
  event order/counts/indices, enter skip still leaves, enter stop no leave, leave stop, invalid return, null callbacks.
- Audit confirmed cycles/shared nodes, skip/stop/invalid semantics and stats consistent; no other traversal defects.
- Results: `TREE_ROBUSTNESS pass=355 fail=0` (+ASan/UBSan/LSan 355/0); generic 925/0; payload fuzz 95,520/0 +
  determinism; smoke 68,077/0; hardening 11/0.
- Metrics: tree 26,073→26,095 lines (+22); codebase 257,073; robustness_checks=355; optimization_round=4.
- Commit: `Fix forest inorder index and traversal callback validation` (O4).

### Round O5 — compare/equal/iso/hash/predicates/traits differential audit (done)
- Fixed a real contract defect in `tree_generic.cpp`: forest `compare(Ctree,Ctree)` decided early on root-count
  mismatch/prefix difference and never validated trailing roots, so a forest with a malformed root (cycle/shared/
  null child) could return true instead of false. It now pre-validates every non-null root in both forests and
  returns false with `out` unchanged on malformed input.
- Clarified traits contract in `tree_generic.h` and `doc/tree/07`: equal/is_symmetric use equal_node; compare/iso
  order/group by compare_node (payload default); provide consistent compare_node+equal_node+hash_node for custom
  equivalence. Forest compare validates all roots before ordering.
- Added 63 checks to `robustness_main.cpp` (355 → **418**): 8-flag equal/compare/content_hash matrix and selective
  mutation, forest malformed-root atomicity (extra root/trailing root/identical malformed/null combos), is_bst/
  is_symmetric/is_binary_tree cases incl. reverse trait, find_value/find_if/count_if/any/all incl. shared child
  and short-circuit call counts, rooted/unrooted iso (child permutation, path/star re-rooting, overlapping,
  structural-only, metadata flags, cycles/null, type-based traits across equal/compare/hash/iso), forest
  content_hash root-order sensitive vs canonical_hash root-order independent, empty/malformed hashes,
  canonical_hash == rooted_iso_hash.
- Results: `TREE_ROBUSTNESS pass=418 fail=0` (+ASan/UBSan/LSan 418/0); generic 925/0; smoke 68,077/0;
  hardening 11/0; payload fuzz 95,520/0 + determinism.
- Metrics: tree 26,095→26,110 lines (+15); codebase 257,088; robustness_checks=418; optimization_round=5.
- Commit: `Fix forest compare malformed-root validation and add G4 audit` (O5).

### Round O6 — transform/prune/zip/path-DP audit (done)
- Fixed 3 real defects in `tree_generic.cpp`:
  1. G5 weight aggregates (`sum_weights`/`min_weight`/`max_weight`) did not validate the tree despite the G5
     well-formed contract; cycles/shared nodes/null children were silently accepted (sum returned true on a cycle).
     They now call validate_shape and return false with out unchanged on malformed input (empty/null rules kept).
  2. `map_values`/`prune_clone`/`zip_values` dropped the legacy `node->data` field (filter_clone copied it);
     now copy data (zip from a), matching the documented deep-clone/legacy-field contract.
  3. `zip_values` could invoke fn on nodes before discovering a deep shape mismatch; added iterative ordered-shape
     precheck after validate_shape, so mismatch calls fn zero times and clears out.
- Added 34 checks to `robustness_main.cpp` (418 → **452**): malformed aggregate rejection (null child/cycle/shared),
  sum overflow wrap/min/max extremes/null rules, path_sum wrap/failure-preserve, negative path min/max, max_path_sum
  negative/single/11, MIS empty-set, fold stop/invalid/skip/null/missing count+calls, legacy data copy across
  map_values/prune_clone/zip_values/filter_clone, zip callback-zero-on-shape-mismatch, zip legacy-from-a + payload
  from fn, transform failure restoring only current node.
- Results: `TREE_ROBUSTNESS pass=452 fail=0` (+ASan/UBSan/LSan 452/0); generic 925/0; smoke 68,077/0;
  hardening 11/0.
- Metrics: tree 26,116→26,158 lines (+42); codebase 257,136; robustness_checks=452; optimization_round=6.
- Commit: `Fix weight aggregate validation and legacy data copying` (O6).

### Round O7 — tree_codec boundary/limits/registry audit (done)
- Fixed a real hard-limit bypass in `tree_codec.cpp`: decode/decode_v2 used the caller's max_nodes directly for
  roots/child_count/created checks, so max_nodes=2,000,000 accepted claims above the documented 1,000,000 hard
  limit (which the encoder can never produce). Both now clamp max_nodes to codec_max_nodes (callers can lower,
  not raise); decode_auto inherits it; oversized roots/child_count claims fail at parse time with bad roots/
  invalid child count. Header docs updated.
- Added 31 checks to `robustness_main.cpp` (452 → **483**): clamp of roots/child_count for v1/v2/auto with
  max_nodes=2M, max_nodes=0/1 exact, empty forest; v1 LLONG/INT extremes, binary labels (NUL/CR/LF/tab/high
  bytes), dash/empty labels, multi-root, CRLF/blank lines/uppercase hex/tabs/no final newline, canonical
  re-encode, 28 malformed-document cases; encode failures (null root/child, cycle, shared, >1MiB label, empty
  forest); v2 payload boundaries (legacy+none LLONG_MIN, i64 min/max, u64 max, -0/inf/NaN, binary string, empty
  bytes, Udata len) roundtrip/re-encode/auto/CRLF + 10 malformed v2 docs.
- Results: `TREE_ROBUSTNESS pass=483 fail=0` (+ASan/UBSan/LSan 483/0); generic 925/0; smoke 68,077/0;
  hardening 11/0.
- Metrics: tree 26,158→26,163 lines (+5); codebase 257,141; robustness_checks=483; optimization_round=7.
- Commit: `Enforce codec hard node limit and add boundary audit` (O7).

### Round O8 — Ctree_db API/index/deserialize/mutation audit (done)
- Fixed/hardened:
  1. `db_open_exclusive_temp`: if fdopen/_fdopen fails after O_EXCL create, the empty temp file is now removed (all
     save_file failure paths clean up).
  2. `Ctree_db` copy assignment: direct copy ctor + copy-and-swap (`swap_state`) so a throwing deep copy leaves the
     destination unchanged; previously member-by-member assignment could leave nodes/indexes inconsistent.
  3. Payload copy avoidance: add_node/deserialize/deserialize_v2 emplace the built Node by move; successful
     deserialization swaps the validated temporary store instead of copying it again (no second payload clone).
  4. Docs: decoder accepts any parent-before-child order (canonical preorder on serialize); next_id reconstructs
     max+1; max_nodes clamps to 1,000,000.
- Audit confirmed API/index/move/remove/validate/serialize/save-load semantics; no other functional defects found.
- Added 58 checks to `robustness_main.cpp` (483 → **541**): max_nodes clamp v1/v2/auto; parent-before-child
  non-contiguous order + canonical reserialize; non-ascending IDs; LLONG_MAX-1 id/next_id limit; next_id
  reconstruction; 28 malformed v1 + 10 malformed v2 atomic matrices; CRLF/tabs/binary labels/extremes; v2 payload
  boundary roundtrip/custom-registry atomic; 91-node subtree index rebuild; duplicate label/value indexes; move
  no-op order; payload preservation through copy/move/update/remove; file save/load v1/v2/CRLF/corrupt/empty/missing.
- Results: `TREE_ROBUSTNESS pass=541 fail=0` (+ASan/UBSan/LSan 541/0); smoke 68,077/0; generic 925/0;
  hardening 11/0; bench 219/0 (total_ms=2438.806; payload_codec_db m=5000 83.2ms, db_deserialize=19.7ms).
- Metrics: tree 26,163→26,190 lines (+27); codebase 257,168; robustness_checks=541; optimization_round=8.
- Commit: `Harden Ctree_db copy/deserialize and audit store boundaries` (O8).

### Round O9 — CLI args/files/aliases/payload/errors/exit codes/help audit (done)
- Fixed 5 real CLI defects in `tree.cpp`:
  1. `custom.point` `from_text` used loose `sscanf("%d,%d")`, accepting trailing junk/extra fields/whitespace/plus/NUL
     and relying on undefined `%d` overflow; now strict optional '-' digits, 32-bit range, exact comma, whole-text
     match (embedded NUL rejected). Canonical `x,y` output preserved; valid negatives/leading zeros/extrema accepted.
  2. `tree_cli_parse_ll` accepted leading whitespace and '+'; now strict optional '-' + digits only.
  3. No-arg actions (`init/roots/count/validate/dump/demo`) silently ignored extra positional args (e.g. `init extra`
     cleared the DB); now reject with usage errors.
  4. `--recursive/-r` was accepted/ignored by every action; now only `remove`.
  5. `to-codec` wrote the target directly (followed symlinks, truncated before write, removed target on failure);
     now atomic exclusive same-dir temp + full write + fflush/fsync/fclose + rename/MoveFileEx, cleanup all failures,
     symlink replaced not followed, existing target intact on failure. Help updated to "atomically".
- Audit confirmed all action arg counts, aliases (`-f`, `-r`, `-h`), flag ordering, exit codes (2/1/0), payload/codec/DB
  files, lca/distance/path-stats/demo; no other CLI defects.
- Added 90 checks to `cli_smoke.py` (303 → **393**): no-arg extra args, recursive scope, strict numeric cases,
  23 malformed + valid point texts through set/find/get, atomic to-codec overwrite/no-temp/symlink-victim/directory.
- Results: `TREE_CLI pass=393 fail=0`; actions 33/35; demo 88/189 golden; smoke 68,077/0; robustness 541/0 ASan;
  generic 925/0.
- Metrics: tree 26,190→26,411 lines (+221); codebase 257,389; cli_checks=393; optimization_round=9.
- Commit: `Harden CLI numeric/point parsing and atomic to-codec write` (O9).

### Round O10 — Ctree/tree_node ownership, copy/self-assignment, cycles, external nodes, exception safety (done)
- Fixed 5 real defects in `tree.cpp`/`tree.h`:
  1. Ctree copy/assignment `clone_subtree` had no seen set: 2-cycles cloned forever (memory exhaustion), shared DAGs
     expanded exponentially, duplicate list roots cloned twice. Now a forest-wide seen set clones each source node on
     first preorder occurrence (children pushed in reverse for true preorder); cycles/shared/DAG/duplicate roots are
     safe, matching traversal/size semantics; new nodes registered in owned_nodes immediately.
  2. Copy assignment was clear-then-clone (exception-unsafe, old forest lost on throw). Copy ctor now cleans partial
     clones and rethrows; assignment is copy-and-swap (`swap_state` on list/owned_nodes); CLI fields unchanged.
  3. `remove_node` mutated any node with a parent, even nodes belonging to another Ctree (cross-tree corruption).
     Now it only accepts nodes owned by this Ctree (including mixed-ownership under an external parent) or external
     nodes reachable from this forest; otherwise returns false untouched.
  4. `level_order` emitted duplicate list roots twice (seed didn't check seen); now dedupes on enqueue.
  5. `new_node`/`new_child` now clean up allocated nodes if owned_nodes.insert or add_sub_node throws.
- Audit confirmed deep-copy fields/payload/data/order/parent links, mixed ownership clear in both destruction orders,
  remove_root/remove_node rules, add_root/add_sub_node guards, cycle-safe root/depth/is_ancestor_of.
- Added 43 checks to `robustness_main.cpp` (541 → **584**): normal copy/assignment/self/empty, cyclic copy/assignment,
  shared DAG first-occurrence, duplicate roots/level_order, cross-Ctree remove rejection, external/owned/mixed removal,
  cross-Ctree mixed clear both orders, add_root reparent/dedupe, add_sub_node cycle/duplicate/reparent, parent-cycle
  root/depth/is_ancestor.
- Results: `TREE_ROBUSTNESS pass=584 fail=0` (+ASan/UBSan/LSan 584/0); smoke 68,077/0; cli 393/0; generic 925/0.
- Metrics: tree 26,411→26,543 lines (+132); codebase 257,521; robustness_checks=584; optimization_round=10.
- Commit: `Harden Ctree copy cycles and ownership boundaries` (O10).

### Round O11 — specialized structures boundary/overflow/deep-stack audit (done)
- Fixed 5 real defects:
  1. Ctree_lct signed-overflow UB in apply_add/pull/point_add (val, sum += delta*sz, mn/mx/lazy); added unsigned
     wrap helpers and documented wrap semantics.
  2. Ctree_lct min/max wrong after wrapping lazy path_add (batch stress: min -16 vs true -17); added Node.stale,
     safe-translation check, stale propagation in pull, and iterative refresh_minmax used by path_min/path_max only
     when stale (normal path queries stay O(log n)); batch 40 extreme path_add + all-pairs model test passes.
  3. Ctree_segment (and HLD) min/max wrong when lazy range add wraps some values (e.g. {LLONG_MAX,0}+1 min was 1,
     true LLONG_MIN); added stale flags, safe translation, exact leaf descent for min/max, separate sum query so
     sum/point remain O(log n); random 300-step segment and 200-step HLD overflow differentials pass.
  4. Legacy Ctree_algo sum_depths/max_path_sum/tree_max_independent_set signed-overflow UB; now wrap consistently
     with Ctree_generic G5 (tested with LLONG extremes).
  5. Legacy Ctree_algo::equal infinite on cyclic graphs; now dedupes (node pair) and terminates; valid trees unchanged.
- Audit confirmed LCA/HLD/RMQ/centroid/iso cycle/shared/null rejection and query boundaries, heap/leftist/skew,
  trie empty/NUL words, Fenwick wrap/lower_bound, union-find boundaries, RMQ Euler length, segment empty.
- Added 46 checks to `robustness_main.cpp` (584 → **630**): LCT wrap + batch stale refresh, HLD wrap + randomized
  overflow differential, segment wrap + randomized overflow differential, legacy algo wrap/equal cycles, malformed
  builds, boundary queries for LCA/HLD/RMQ/centroid, union-find/heap/leftist/skew/trie/segment empty edges.
- Results: `TREE_ROBUSTNESS pass=630 fail=0` (+ASan/UBSan/LSan 630/0); smoke 68,077/0; cli 393/0; generic 925/0.
- Metrics: tree 26,554→26,784 lines (+230); codebase 257,762; robustness_checks=630; optimization_round=11.
- Commit: `Fix LCT/segment wrapping aggregates and legacy overflow UB` (O11).

### Round O12 — BST/AVL/RB/B/B+/Treap/Splay delete/order-stat/validate/corrupt-copy audit (done)
- Fixed 5 real defect groups:
  1. B-tree/B+ constructor accepted min_degree=INT_MAX; `2*degree-1` / `2*degree` signed-overflow UB
     (`max_keys()` returned -3 under UBSan). Clamp degree to [2, INT_MAX/2]; test INT_MAX/INT_MIN construct +
     insert/kth/rank/erase/validate; UBSan clean.
  2. Ctree_bst copy ctor and clear lacked seen: cyclic source looped, shared nodes duplicated, clear double-freed.
     Copy now dedupes with seen and recomputes sizes bottom-up; clear collects unique nodes first.
  3. Ctree_avl copy/clear same; recompute height/size for cloned shape.
  4. Ctree_rb copy lacked seen: cyclic/shared sources looped/duplicated; now seen + size recompute, root==nil is
     empty; clear/validate already seen.
  5. Ctree_btree clone lacked seen: cyclic/shared child pointers looped; now seen + child pointers deduped and
     sizes rebuilt; B+ already seen (added leaf-next cycle regression); Treap/Splay already seen (added corrupt-root
     termination checks).
  6. Ctree_leftist/Ctree_skew private `count` shadowed inherited `Object::count` (cppcheck duplInheritedMember);
     renamed internal field to `element_count` (API/behavior unchanged, cppcheck src/tree back to 0 findings).
- Audit confirmed B/B+ delete borrow/merge/root-collapse/separators/size/leaf links/order stats; 7 containers
  (9 tree configs) 2600-step std::set model differential for validate/inorder/min/max/kth/rank/contains/floor/
  ceil/predecessor/successor (incl. out untouched on failure); LLONG_MIN/MAX key extremes; valid deep-copy and
  self-assignment independence; deep/sorted paths remain iterative/balanced.
- Added 42 checks (630 → **672**): huge-degree B/B+ 5, model differential 9, LLONG_KEY extremes 9, copy/self 7,
  corrupt copy/clear 12.
- Results: `TREE_ROBUSTNESS pass=672 fail=0` (+ASan/UBSan/LSan 672/0); smoke 68,077/0; generic 925/0;
  hardening 11/0; cppcheck 0 findings.
- Metrics: tree 26,784→26,885 lines (+101); codebase 257,863; robustness_checks=672; optimization_round=12.
- Commit: `Harden ordered-tree copying and clamp B-tree degree` (O12).

### Round O13 — hot-path profiling and optimization (Ctree/DB/codec; A/B benchmark) (done)
- Method: separate git worktree at O12 commit 2ebd906f as baseline; same machine/time; bench.py n=50000 and
  --quick n=10000; phase-level A/B used because full total is noisy.
- Landed optimizations:
  1. Ctree traversals/copy/contains/height/size: local visited sets std::set -> std::unordered_set (membership
     only; traversal order unchanged); owned_nodes hint insertion. ctree_chain_build 248.0 -> 204.2ms (-17.7%),
     size_height 42.9 -> 23.8ms (-44.5%), copy 64.7 -> 45.5ms (-29.7%); star 236.9 -> 207.4ms (-12.5%).
  2. Ctree_db manual decimal format/parse (no snprintf/strtoll/errno; exact LLONG_MIN/MAX and size_t overflow),
     output reserve, validate binary search on sorted ids + node pointers. tree_db 412.4 -> 342.3ms (-17.0%),
     serialize 80.3 -> 52.0ms (-35.2%), deserialize 103.5 -> 89.7ms (-13.3%), validate 39.2 -> 34.3ms (-12.5%),
     reserialize 79.7 -> 51.8ms (-35.0%).
  3. Ctree_codec manual decimal format/parse; encode seen unordered_set. codec 171.7 -> 143.2ms (-16.6%),
     encode 38.0 -> 19.6ms (-48.4%), reencode 37.2 -> 19.4ms (-47.8%); payload_codec_db 76.8 -> 65.9ms.
  4. Quick n=10000 A/B: ctree_chain 38.1 -> 34.3ms, tree_db 76.5 -> 62.2ms (-18.7%), codec 33.7 -> 22.2ms
     (-34.1%), iso 49.3 -> 46.0ms; total 438.4 -> 397.9ms (-9.2%). n=50000 total 2509.9 -> 2368.0ms (-5.7%);
     iso source unchanged showed full-run hash variance (62.8 vs 101.0ms), so phase data is the evidence.
- Reverted negative experiments: iso unordered graph/intern maps (iso_ms 44.5->59.3, hash 62.1->96.1) and Ctree
  clear sorted-vector lookup (clear_ms 22.3->27.9) both reverted after A/B.
- Added 14 DB/codec numeric text edge checks (672 -> **686**): LLONG/INT extremes roundtrip + exact text,
  malformed/overflow signed fields, leading zeros/uppercase hex/CRLF, invalid labels, type overflow.
- Results: TREE_ROBUSTNESS 686/0 (+ASan 686/0); smoke 68,077/0; cli 393/0; payload 710/0; generic 925/0;
  demo golden 88/189; hardening 11/0; cppcheck 0; bench 219/0; matrix/objective/hygiene/codebase green.
- Metrics: tree 26,885 -> 26,994 lines (+109); codebase 257,972; robustness_checks=686; optimization_round=13.
- Commit: `Optimize Ctree/DB/codec hot paths and decimal parsing` (O13).

### Round O14 — deep memory/UB/sanitizer pass (ASan/UBSan/LSan + _GLIBCXX_DEBUG + analyzer) (done)
- Full re-run under stricter builds found no new src/tree memory/UB/container-overflow defects; no source behavior
  changes. Added repeatable `--debug` option (`-D_GLIBCXX_DEBUG -D_GLIBCXX_DEBUG_PEDANTIC`, combinable with
  `--asan`) to robustness_check.py, generic_check.py and payload_check.py; binary suffix _debug/_asan_debug.
- Evidence: TREE_ALGO 68,077/0 under _GLIBCXX_DEBUG + ASan/UBSan; TREE_ROBUSTNESS 686/0 normal/ASan/debug;
  TREE_GENERIC 925/0 normal/ASan/debug; TREE_PAYLOAD 710/0 normal/ASan/debug; TREE_FUZZ 21,810/0 normal +
  5,876/0 ASan (determinism ok); TREE_PAYLOAD_FUZZ 95,520/0 normal + 15,234/0 ASan (determinism ok);
  smoke 68,077/0; cli 393/0; demo 88/189; examples 28/0; bench 219/0; hardening 11/0; cppcheck 0.
- GCC -fanalyzer over all 31 src/tree/*.cpp: 13 warnings, all in libstdc++ headers (5 hash-bucket malloc-leak
  + 8 deque/vector/string allocator uninitialized false positives); 0 project-code warnings; triaged, no
  suppressions/source changes.
- Metrics: tree 26,994 lines unchanged; codebase 257,972; robustness_checks=686; optimization_round=14;
  docs/KB/README/AGENTS/matrix/objective synced, doc05 regenerated.
- Commit: `Add libstdc++ debug gates and deep sanitizer evidence` (O14).

### Round O15 — fuzz expansion: map/overflow/core groups + --seed-base + long run (done)
- Added 3 differential groups to fuzz_main.cpp (9 -> 12): map (Ctree_map asc/desc vs std::map with
  iterators/erase/range/copy/self/swap, Ctree_payload_map default + custom abs comparator with ctx preservation),
  overflow (segment/Fenwick/HLD/LCT/legacy-vs-generic wrapping aggregates at LLONG extremes, batch LCT adds for
  stale refresh), core (Ctree forest build/traversals/copy/assign/self/remove_node/external root/clear).
- Added --seed-base N to fuzz_main.cpp and fuzz.py for pinned regression seed ranges; determinism compares same
  base; quick pinned run `--seeds 1 --steps 20 --seed-base 3` passed 542/0.
- Defaults: normal 28,260/0 (10x120), ASan 7,644/0 (4x80), determinism ok; long run normal 58,730/0 (14x180),
  ASan 14,208/0 (6x100), determinism ok. No new src/tree defects; two fuzz-model bugs fixed during bring-up.
- Metrics: tree 26,994 unchanged; codebase 257,972; robustness_checks=686; fuzz_normal=28260; fuzz_asan=7644;
  optimization_round=15; docs/KB/README/AGENTS/matrix/objective synced, doc05 regenerated.
- Commit: `Expand tree fuzz with map/overflow/core groups` (O15).

### Round O16 — API/contract/examples/KB/matrix docs sync and limits update (done)
- API/contract audit found and fixed:
  1. Ctree_map clone_subtree/clear had no seen set: corrupt cyclic public root caused infinite recursion / shared
     duplication / double delete. Copy now dedupes with unordered_set and recomputes height/size via fix();
     clear collects unique nodes first. Ctree_payload_map inherits; valid trees unchanged. Added 6 robustness checks
     (686 -> 692): self-cycle copy/assign, shared-child dedupe, visible nodes preserved, corrupt clears safe.
  2. Ctree_hld header claimed weight must be non-null while build(root) and weight=nullptr fall back to
     node->value; header contract corrected.
  3. tree_db.h / tree_codec.h now state the O13 numeric text contract (optional '-', leading zeros/CRLF/upper hex
     labels accepted; '+', embedded whitespace, trailing junk, LLONG/INT overflow rejected; canonical output).
  4. tree_matrix limits 17 -> 22: corrected stale limits 11 (wrapping semantics) and 12 (CLI to-codec is now atomic
     via O9; file missing/unreadable semantics), added O11/O12/O13/O14/O15/O16 entries.
  5. Synced docs 01/02/03/04/05/06/07/08, KB/README, AGENTS, matrix/tool/objective to current metrics; doc03 got an
     O-campaign revision section; doc07 §5 points to matrix limits; fuzz 12 groups/--seed-base and --debug modes
     documented.
- Verification: TREE_ROBUSTNESS 692/0 (+ASan 692/0); generic 925/0; payload 710/0; examples 28/0; fuzz default
  28,260/7,644 and long 58,730/14,208 retained; cppcheck 0; matrix/objective/hygiene/codebase green.
- Metrics: tree 26,994 -> 27,017 lines (+23); codebase 257,995; robustness_checks=692; optimization_round=16.
- Commit: `Harden map copying and sync API limits documentation` (O16).

### Round O17 — portability/64-bit/strict-warning/Windows-branch hardening (done)
- Strict warnings cleared across all 29 src/tree/*.cpp (was 11-file subset; 116 warnings in 9 files):
  LCT pool indices cast to size_t (82) + provider param rename; B-tree/B+ Node(bool is_leaf) and
  btree_off/bplus_off ptrdiff_t iterator offsets; tree_node constructor/set_user_data param renames;
  BST/AVL/RB/Splay/Treap Node ctor param renames. No behavior changes.
- hardening_check.py now compiles every src/tree/*.cpp (29 files) with -Wpedantic -Wconversion
  -Wsign-conversion -Wshadow, and adds a repeatable Windows-branch syntax/type check (WINDOWS_OS=1
  tree.cpp/tree_db.cpp against minimal Win32 stubs): hardening_check=ok files=29 warnings=0
  m32=skipped win_branch=ok source_audit=ok.
- Windows temp/replace branches reviewed: _open/_fdopen/_commit/MoveFileExA/_getpid/GetLastError and
  failure cleanup symmetric with POSIX; ANSI MoveFileExA path and real MSVC runtime remain unverified
  (limits 22 -> 24). portability64_audit errors=0 (only unrelated src/uri warning); vs_project_sync ok.
- Regression after warning changes: smoke 68,077/0; robustness 692/0; generic 925/0; payload 710/0;
  fuzz quick 542/0; cppcheck 0; matrix/objective/hygiene/codebase green.
- Metrics: tree 27,017 -> 27,030 lines (+13); codebase 258,008; hardening_files=29; optimization_round=17.
- Commit: `Fix strict warnings and add Windows branch check` (O17).

### Round O18 — full audit: O-campaign objective checker, matrix/coverage/limits review (done)
- Extended objective_check.py (checks 555 -> 690, +135): PROGRESS O1-O18 done rows + log headings +
  O19/O20 tracking; doc08 O plan O1-O18 done + section headings + A/B/debug/analyzer/limits/robustness/fuzz
  evidence phrases; matrix limits >=24 with O11-O17 markers, optimization_round, hardening 29/win_branch,
  robustness 692; matrix component file union equals actual 61 src/tree files; --debug/--seed-base/fuzz
  groups/hardening all-cpp+win checks; doc01/03/07 limits 24 + O-campaign revision; doc06 O17/O18 closeout.
- tree_matrix.py check_source additionally asserts matrix limits >=24.
- Coverage/limits review: 61 src/tree files covered exactly once; 29 components; limits 24 mapped to
  evidence; no unregistered limitation found. Docs 03/07/08/06 and all current metrics synced.
- Results: tree_objective=ok checks=690 rounds=20 errors=0; tree_matrix=ok; hygiene/codebase green;
  source unchanged (27,030 lines; robustness 692; fuzz 28,260/7,644; hardening 29/win_branch).
- Commit: `Extend objective audit and review campaign coverage` (O18).

### Round O19 — full gate regression (smoke/payload/generic/robustness/fuzz/bench/CLI/demo/repo) (done)
- All gates re-run on final tree (O17 source + O18/O19 docs/matrix):
  smoke 68,077/0 (real_headers=ok files=29; 31 sources); actions 33/35; CLI 393/0; robustness 692/0
  normal + ASan 692/0 + _GLIBCXX_DEBUG 692/0; payload 710/0 normal + ASan; generic 925/0 normal + ASan;
  payload fuzz 95,520/0 normal + ASan 15,234/0 + determinism; fuzz 28,260/0 normal + ASan 7,644/0 +
  determinism; bench 219/0 n=50k total=2314.739ms; demo 88/189; examples 28/0; hardening 29/0 +
  win_branch=ok; cppcheck 0; vs_project_sync ok; portability64 errors=0 (unrelated src/uri warning);
  matrix/objective(690)/codebase/hygiene green.
- No new defects found; no src/tree behavior change. Fixed stale matrix smoke result (files=26/28 sources ->
  files=29/31 sources) and annotated validation entries with O19 full-gate run.
- Metrics unchanged: tree 27,030; codebase 258,008; robustness 692; fuzz 28,260/7,644; hardening 29;
  optimization_round=19.
- Commit: `Verify all tree gates for campaign round O19` (O19).

### Round O20 — final closeout: docs/PROGRESS/audit, commit/push, remote verify, goal close (done)
- Campaign O complete: O1-O20 all done and logged; objective checker extended to require O1-O20 done rows/logs
  and doc08 O1-O20 plan/sections; final checks = 704 (was 690).
- O19 full gate results retained (smoke 68,077; actions 33/35; CLI 393; robustness 692 normal/ASan/debug;
  payload 710 normal/ASan; generic 925 normal/ASan; payload fuzz 95,520/15,234; fuzz 28,260/7,644 + long
  58,730/14,208; bench 219 total 2314.739ms; demo 88/189; examples 28; hardening 29/0 + win_branch=ok;
  cppcheck 0; vs/portability/matrix/objective/codebase/hygiene green).
- Final tree/codebase: src/tree 27,030 lines; codebase 258,008; limits 24; components 61 files covered.
- O20 commit pushed; origin/master verified == HEAD, worktree clean; persistent goal closed complete.
- Commit: `Close campaign O with final audit and remote verification` (O20).
