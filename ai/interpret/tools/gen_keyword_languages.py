#!/usr/bin/env python3
"""Generate missing keyword word classes and per-language knowledge files.

Source of truth: ai/interpret/keyword_languages.json
Outputs:
  - src/keywords/<word>.h / .cpp (or k_<safe>.h / .cpp when the name collides)
  - ai/interpret/knowledge/<lang>.kdb

The generated word classes follow the existing src/keywords style:
class C<word> : public n_keyword::Ckeyword with my_init()/execute(ctx).
Existing files are never overwritten.
"""
import json
import pathlib
import re
import sys

ROOT = pathlib.Path(__file__).resolve().parents[3]
KW = ROOT / "src" / "keywords"
KNOWLEDGE = ROOT / "ai" / "interpret" / "knowledge"
DATA = ROOT / "ai" / "interpret" / "keyword_languages.json"

# Categories double as the execute() helper mapping. They mirror the
# classification arrays/special cases in src/keywords/keyword.cpp.
TYPES = {
    "_Bool", "_Complex", "_Imaginary", "_BitInt", "_Decimal32", "_Decimal64",
    "_Decimal128", "char8_t", "decimal", "sbyte", "uint", "ulong", "ushort",
    "number", "any", "unknown", "never", "bigint", "symbol", "object", "type",
    "dynamic", "string", "let",
    # Objective-C / Swift / Dart type words (added with the 22-language set)
    "id", "Class", "SEL", "IMP", "BOOL", "instancetype",
    "Any", "AnyObject", "Never", "Void", "Type", "Protocol", "Function",
}
LITERALS = {
    "Infinity", "NaN", "arguments", "iota", "nil", "self", "Self", "undefined",
    "True", "False", "None", "null", "true", "false", "none",
    # Objective-C / R / MATLAB literal words
    "YES", "NO", "Nil", "NULL", "TRUE", "FALSE", "Inf",
    "NA", "NA_integer_", "NA_real_", "NA_complex_", "NA_character_",
}
FUNCTIONS = {"die", "echo", "exit", "fn", "func", "nameof", "print", "printf", "say"}
CLASSES = {"class", "record"}
HELPER = {
    "type": "keyword_exec_type",
    "literal": "keyword_exec_literal",
    "function": "keyword_exec_function",
    "class": "keyword_exec_class",
    "modifier": "keyword_exec_modifier",
}

# Explicit collision-safe names used by earlier keyword work.
OVERRIDES = {
    "_": ("k_underscore", "CKunderscore", "C_"),
    "non-sealed": ("k_non_sealed", "CKnon_sealed", "Cnon_sealed"),
    "Self": ("k_Self", "CKSelf", "CSelf"),
    # Case-insensitive filesystems (Windows NTFS): the lowercase legacy
    # keywords k_class/k_False/k_True already exist, so the capitalised
    # variants use a _2 suffix.  Keeps checkout/generation collision-free.
    "Class": ("k_Class_2", "CKClass", "CClass"),
    "FALSE": ("k_FALSE_2", "CKFALSE", "CFALSE"),
    "TRUE": ("k_TRUE_2", "CKTRUE", "CTRUE"),
}

KNOWLEDGE_VERSION = {
    "c": "c23", "cpp": "cpp23", "java": "java21", "php": "php8.4",
    "python": "py3.12", "javascript": "es2024", "typescript": "ts5",
    "csharp": "cs12", "go": "go1.22", "rust": "rust2021",
    "objc": "objc2", "swift": "swift5.9", "kotlin": "kotlin1.9",
    "ruby": "ruby3.2", "perl": "perl5.38", "lua": "lua5.4",
    "shell": "posix-sh", "scala": "scala3", "dart": "dart3",
    "r": "r4.4", "matlab": "matlab2023b", "groovy": "groovy4",
}
WINDOWS_RESERVED = {
    "con", "prn", "aux", "nul",
    "com1", "com2", "com3", "com4", "com5", "com6", "com7", "com8", "com9",
    "lpt1", "lpt2", "lpt3", "lpt4", "lpt5", "lpt6", "lpt7", "lpt8", "lpt9",
}
COMMON_OPS = [
    ("=", 2, "right"), ("||", 3, "left"), ("&&", 4, "left"),
    ("==", 8, "left"), ("!=", 8, "left"), ("<", 9, "left"),
    (">", 9, "left"), ("<=", 9, "left"), (">=", 9, "left"),
    ("+", 12, "left"), ("-", 12, "left"), ("*", 13, "left"),
    ("/", 13, "left"), ("%", 13, "left"),
]
JAVA_OPS = [
    ("=", 2, "right"), ("+", 12, "left"), ("-", 12, "left"),
    ("*", 13, "left"), ("/", 13, "left"), ("%", 13, "left"),
    ("<", 9, "left"), (">", 9, "left"), ("<=", 9, "left"),
    (">=", 9, "left"), ("==", 8, "left"), ("!=", 8, "left"),
]
PHP_OPS = JAVA_OPS
PY_OPS = [
    ("**", 17, "right"), ("*", 13, "left"), ("/", 13, "left"),
    ("//", 13, "left"), ("%", 13, "left"), ("+", 12, "left"),
    ("-", 12, "left"), ("<<", 11, "left"), (">>", 11, "left"),
    ("&", 9, "left"), ("^", 8, "left"), ("|", 7, "left"),
    ("==", 6, "left"), ("!=", 6, "left"), ("<", 6, "left"),
    (">", 6, "left"), ("<=", 6, "left"), (">=", 6, "left"),
    ("=", 2, "right"), ("or", 3, "left"), ("and", 4, "left"),
    ("not", 7, "right"), ("in", 6, "left"), ("is", 6, "left"),
]


def category(word):
    if word in TYPES:
        return "type"
    if word in LITERALS:
        return "literal"
    if word in FUNCTIONS:
        return "function"
    if word in CLASSES:
        return "class"
    return "modifier"


def existing_aliases():
    out = {}
    for cpp in sorted(KW.glob("*.cpp")):
        base = cpp.stem
        if base.startswith(("keyword", "keywords")):
            continue
        text = cpp.read_text(encoding="utf-8", errors="replace")
        match = re.search(r'this->alias\s*=\s*"([^"]*)"', text)
        if match:
            out[match.group(1)] = base
    return out


def existing_classes():
    names = set()
    for header in (ROOT / "src").rglob("*.h"):
        text = header.read_text(encoding="utf-8", errors="replace")
        names.update(re.findall(r"class\s+(C\w+)\s*[:{]", text))
    return names


def plan_name(word, classes, used_files):
    if word in OVERRIDES:
        return OVERRIDES[word]
    class_name = "C" + word
    file_base = word
    valid = re.match(r"^[A-Za-z_]\w*$", word) is not None
    reserved = (word.lower() in WINDOWS_RESERVED or word.endswith((".", " ")))
    file_conflict = ((word + ".h").lower() in used_files or
                     (word + ".cpp").lower() in used_files)
    class_conflict = class_name in classes
    if valid and not reserved and not file_conflict and not class_conflict:
        return file_base, class_name, class_name
    safe = re.sub(r"\W", "_", word)
    file_base = "k_" + safe
    suffix = 2
    while ((file_base + ".h").lower() in used_files or
           (file_base + ".cpp").lower() in used_files):
        file_base = "k_" + safe + "_" + str(suffix)
        suffix += 1
    class_name = "CK" + safe
    while class_name in classes:
        class_name = "CK_" + safe
        if class_name in classes:
            class_name = class_name + "_"
            break
    if class_name in classes:
        # Last-resort deterministic unique class name.
        n = 2
        base = "CK" + safe
        while (base + "_" + str(n)) in classes:
            n += 1
        class_name = base + "_" + str(n)
    return file_base, class_name, "C" + safe


HEADER = """#ifndef {guard}
#define {guard}

#include "keyword.h"

namespace n_{file} {{
\tclass {cls} :public n_keyword::Ckeyword
\t{{
\tpublic:
\t\t{cls}();
\t\tint my_init(void *p=nullptr);
\t\tint execute(n_keyword::Ccontext *ctx);
\t}};
}}

using namespace n_{file};

#endif
"""

SOURCE = """#include "{file}.h"
int {cls}::my_init(void *p)
{{
\tthis->name = "{name}";
\tthis->alias = "{alias}";
\treturn 0;
}}

{cls}::{cls}()
{{
\tthis->my_init();
}}

int {cls}::execute(n_keyword::Ccontext *ctx)
{{
\treturn {helper}(this, ctx);
}}
"""


def existing_guards():
    guards = set()
    for header in (ROOT / "src").rglob("*.h"):
        match = re.search(r"#\s*ifndef\s+(\w+)", header.read_text(encoding="utf-8", errors="replace"))
        if match:
            guards.add(match.group(1))
    return guards


def write_classes(data):
    aliases = existing_aliases()
    classes = existing_classes()
    used_guards = existing_guards()
    # Reserve every source basename in the repo so a new keyword class can never
    # collide (case-insensitively) with an existing object file on Windows.
    used_files = {p.name.lower() for p in (ROOT / "src").rglob("*") if p.is_file()}
    created = 0
    for lang in data["languages"]:
        for word in lang["keywords"]:
            if word in aliases:
                continue
            file_base, cls, name = plan_name(word, classes, used_files)
            if file_base.lower() in used_files:
                print(f"SKIP conflict {word}: {file_base}.h already planned")
                continue
            used_files.add(file_base.lower() + ".h")
            used_files.add(file_base.lower() + ".cpp")
            classes.add(cls)
            guard = file_base.upper() + "_H"
            suffix = 2
            while guard in used_guards:
                guard = file_base.upper() + "_H_" + str(suffix)
                suffix += 1
            used_guards.add(guard)
            header = KW / (file_base + ".h")
            source = KW / (file_base + ".cpp")
            helper = HELPER[category(word)]
            if not header.exists():
                header.write_text(
                    HEADER.format(guard=guard, file=file_base, cls=cls),
                    encoding="utf-8", newline="\n")
                created += 1
            if not source.exists():
                source.write_text(
                    SOURCE.format(file=file_base, cls=cls, name=name,
                                  alias=word, helper=helper),
                    encoding="utf-8", newline="\n")
            aliases[word] = file_base
    return created


def write_knowledge(data):
    KNOWLEDGE.mkdir(parents=True, exist_ok=True)
    written = 0
    for lang in data["languages"]:
        code = lang["code"]
        kfile = KNOWLEDGE / lang["knowledge_file"]
        ops = COMMON_OPS
        if code == "java":
            ops = JAVA_OPS
        elif code == "php":
            ops = PHP_OPS
        elif code == "python":
            ops = PY_OPS
        word_ops = set(lang.get("word_operators", []))
        lines = [
            "# generated by ai/interpret/tools/gen_keyword_languages.py",
            "# source: ai/interpret/keyword_languages.json",
            "language " + lang["knowledge_language"],
            "version " + KNOWLEDGE_VERSION.get(code, code),
        ]
        for word in lang["keywords"]:
            if code == "python" and word in word_ops:
                continue
            lines.append("keyword " + word)
        for op, prec, assoc in ops:
            lines.append(f"operator {op} {prec} {assoc}")
        text = "\n".join(lines) + "\n"
        if not kfile.exists() or kfile.read_text(encoding="utf-8", errors="replace") != text:
            kfile.write_text(text, encoding="utf-8", newline="\n")
            written += 1
    return written


def main():
    data = json.loads(DATA.read_text(encoding="utf-8"))
    created = write_classes(data)
    written = write_knowledge(data)
    total = sum(len(l["keywords"]) for l in data["languages"])
    print(f"languages={len(data['languages'])} keywords={total} "
          f"classes_created={created} knowledge_written={written}")
    return 0


if __name__ == "__main__":
    sys.exit(main())
