"""Move the interpreter engine into src/keywords: rename files/symbols/namespaces.

This is a one-time structural refactor. It keeps class semantics unchanged:
  src/runtime/*        -> src/keywords/keyword_value|scope|context.*
  src/interpret/*      -> src/keywords/keywords.* + keyword_node/tree/exec.*
  n_runtime/n_interpret -> n_keyword
  Cnode/Ctree/Cexec_context/Cinterpret -> Ckeyword_node/Ckeyword_tree/Ckeyword_exec/Ckeywords
"""
import os
import re
import sys

ROOT = r"E:\github\iwant"
KW = os.path.join(ROOT, "src", "keywords")
TARGETS = [
    "keyword_value.h", "keyword_value.cpp",
    "keyword_scope.h", "keyword_scope.cpp",
    "keyword_context.h", "keyword_context.cpp",
    "keyword_node.h", "keyword_node.cpp",
    "keyword_tree.h", "keyword_tree.cpp",
    "keyword_exec.h", "keyword_exec.cpp",
    "keywords.h", "keywords.cpp",
    "keywords_action.h", "keywords_action.i", "keywords_action.cpp",
    "keywords_factory.inc",
    "keyword.h", "keyword.cpp",
]

# ordered: longer/specific first
REPLACEMENTS = [
    ('#include "runtime/value.h"', '#include "keyword_value.h"'),
    ('#include "runtime/scope.h"', '#include "keyword_scope.h"'),
    ('#include "runtime/context.h"', '#include "keyword_context.h"'),
    ('#include "interpret/interpret_node.h"', '#include "keyword_node.h"'),
    ('#include "interpret/interpret_tree.h"', '#include "keyword_tree.h"'),
    ('#include "interpret/interpret_context.h"', '#include "keyword_exec.h"'),
    ('#include "interpret/interpret_action.h"', '#include "keywords_action.h"'),
    ('#include "interpret/interpret_action.i"', '#include "keywords_action.i"'),
    ('#include "interpret/interpret_keywords.inc"', '#include "keywords_factory.inc"'),
    ('#include "interpret/interpret.h"', '#include "keywords.h"'),
    ("Cinterpret_action", "Ckeywords_action"),
    ("Cinterpret", "Ckeywords"),
    ("Cexec_context", "Ckeyword_exec"),
    ("Ckeyword_node", "Ckeyword_node"),  # idempotent anchor
    ("Cnode", "Ckeyword_node"),
    ("Ctree", "Ckeyword_tree"),
    ("InterpretAtcionClass", "KeywordsAtcionClass"),
    ("InterpretAtcion", "KeywordsAtcion"),
    ("INTERPRET_", "KEYWORDS_"),
    ("interpret_action", "keywords_action"),
    ("n_runtime", "n_keyword"),
    ("n_interpret", "n_keyword"),
    ("interpret_error", "keywords_error"),
    ("interpret_source", "keywords_source"),
    ("interpret version", "keywords version"),
    ("interpret actions", "keywords actions"),
    ("interpret node_results", "keywords node_results"),
    ("interpret keyword_categories", "keywords keyword_categories"),
    ("interpret gap_words", "keywords gap_words"),
    ("interpret keywords", "keywords count"),
]

changed = 0
for name in TARGETS:
    path = os.path.join(KW, name)
    if not os.path.exists(path):
        print("MISSING", name)
        continue
    with open(path, encoding="utf-8", newline="") as f:
        text = f.read()
    new = text
    for old, rep in REPLACEMENTS:
        new = new.replace(old, rep)
    if new != text:
        with open(path, "w", encoding="utf-8", newline="\n") as f:
            f.write(new)
        changed += 1
print("changed files:", changed)
