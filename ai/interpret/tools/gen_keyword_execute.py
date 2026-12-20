"""Give every keyword class its own category-specific execute().

Header:  int execute(n_keyword::Ccontext *ctx);
Source:  int Cxxx::execute(n_keyword::Ccontext *ctx) { return keyword_exec_<kind>(this, ctx); }

NOTE: if/while/do/for/switch/return/break/continue/pass are hand-written in
their own .cpp (they access Ccontext directly). Re-running this generator will
overwrite those bodies; review the nine files after a regeneration.
"""
The shared helper bodies live in src/keywords/keyword.cpp. This keeps one
translation unit per word class, while scope/context/result semantics remain in
the keywords package.
"""
import os
import re
import sys

ROOT = os.path.dirname(os.path.dirname(os.path.dirname(os.path.dirname(os.path.abspath(__file__)))))
KW = os.path.join(ROOT, "src", "keywords")
HEAD_RE = re.compile(
    r"(class\s+(C\w+)\s*:\s*public\s+n_keyword::Ckeyword\s*\{)(.*?)(\n\t\};)",
    re.S,
)
DECL = "\t\tint execute(n_keyword::Ccontext *ctx);\n"
DEF_RE = re.compile(
    r"int\s+(C\w+)::execute\(n_keyword::Ccontext\s*\*ctx\)\s*\{.*?\n\}\n",
    re.S,
)


def arrays(src):
    def arr(name):
        m = re.search(r"const char \*const " + name + r"\[\] =\s*\{(.*?)\};", src, re.S)
        return re.findall(r'"([^"]*)"', m.group(1)) if m else []
    return arr("type_words"), arr("modifier_words"), arr("literal_words")


KIND = {
    "if": "if_", "else": "else_", "elif": "elif_", "elseif": "elif_",
    "while": "while_", "for": "for_", "foreach": "for_", "for_each_in": "for_",
    "do": "do_", "switch": "switch_", "case": "case_", "default": "default_",
    "break": "break_", "continue": "continue_", "return": "return_", "pass": "pass_",
    "def": "function_", "function": "function_",
    "assert": "assert_", "static_assert": "assert_",
    "throw": "raise_", "raise": "raise_",
    "enum": "enum_", "enum_class": "enum_", "enum_struct": "enum_",
    "typedef": "typedef_",
}
CLASS_WORDS = {
    "class", "struct", "union", "interface", "trait", "interface_class",
    "interface_struct", "ref_class", "ref_struct", "value_class", "value_struct",
}
LITERAL_WORDS = {"true", "false", "nullptr", "none", "null", "NULL", "True", "False", "None", "this", "super"}

FUNC = {
    "if_": "keyword_exec_if", "while_": "keyword_exec_while",
    "for_": "keyword_exec_for", "do_": "keyword_exec_do",
    "switch_": "keyword_exec_switch", "return_": "keyword_exec_return",
    "break_": "keyword_exec_break", "continue_": "keyword_exec_continue",
    "pass_": "keyword_exec_pass", "type_": "keyword_exec_type",
    "function_": "keyword_exec_function", "literal_": "keyword_exec_literal",
    "modifier_": "keyword_exec_modifier", "class_": "keyword_exec_class",
    "enum_": "keyword_exec_enum", "typedef_": "keyword_exec_typedef",
    "assert_": "keyword_exec_assert", "raise_": "keyword_exec_raise",
    "else_": "keyword_exec_noop", "elif_": "keyword_exec_noop",
    "case_": "keyword_exec_noop", "default_": "keyword_exec_noop",
    "gap_": "keyword_exec_gap",
}


def classify(alias, types, mods, lits):
    if alias.startswith("__") or alias.startswith("_"):
        return "modifier_"
    if alias in types:
        return "type_"
    if alias == "typedef":
        return "typedef_"
    if alias in mods:
        return "modifier_"
    if alias in lits:
        return "literal_"
    if alias in KIND:
        return KIND[alias]
    if alias in CLASS_WORDS:
        return "class_"
    if alias in LITERAL_WORDS:
        return "literal_"
    if alias in ("namespace", "using", "use", "package", "module", "export"):
        return "modifier_"
    return "gap_"


def main():
    src = open(os.path.join(KW, "keyword.cpp"), encoding="utf-8").read()
    types, mods, lits = arrays(src)
    changed = 0
    for name in sorted(os.listdir(KW)):
        if not name.endswith(".h") or name == "keyword.h":
            continue
        hpath = os.path.join(KW, name)
        htext = open(hpath, encoding="utf-8", errors="strict").read()
        m = HEAD_RE.search(htext)
        if not m:
            continue
        cls = m.group(2)
        if "execute(n_keyword::Ccontext" not in htext:
            body = m.group(3).rstrip("\n") + "\n" + DECL
            htext = htext[:m.start(3)] + body + htext[m.end(3):]
            open(hpath, "w", encoding="utf-8", newline="\n").write(htext)
            changed += 1

        cpath = os.path.join(KW, os.path.splitext(name)[0] + ".cpp")
        ctext = open(cpath, encoding="utf-8", errors="strict").read()
        am = re.search(r'this->alias\s*=\s*"([^"]*)"', ctext)
        alias = am.group(1) if am else os.path.splitext(name)[0]
        kind = classify(alias, types, mods, lits)
        fn = FUNC.get(kind, "keyword_exec_gap")
        definition = (
            f"int {cls}::execute(n_keyword::Ccontext *ctx)\n"
            "{\n"
            f"\treturn {fn}(this, ctx);\n"
            "}\n"
        )
        if DEF_RE.search(ctext):
            cnew = DEF_RE.sub(definition, ctext, count=1)
        else:
            marker = "#ifndef " + cls[1:].upper() + "_TEST"
            idx = ctext.find(marker)
            cnew = (ctext[:idx] + definition + "\n" + ctext[idx:]) if idx >= 0 else ctext + "\n" + definition
        if cnew != ctext:
            open(cpath, "w", encoding="utf-8", newline="\n").write(cnew)
            changed += 1
    print("changed files:", changed)


if __name__ == "__main__":
    main()
