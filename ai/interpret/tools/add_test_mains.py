"""Append the AGENTS-required guarded standalone main to keywords-package cpp files."""
import os

ROOT = r"E:\github\iwant\src"
FILES = {
    r"keywords\keyword_value.cpp": ("VALUE_TEST",
        '#include <stdio.h>\nint main()\n{\n\tCvalue v = Cvalue::make_int(42);\n'
        '\tprintf("value=%s\\n", v.to_string().c_str());\n\treturn v.as_int() == 42 ? 0 : 1;\n}\n'),
    r"keywords\keyword_scope.cpp": ("SCOPE_TEST",
        'int main()\n{\n\tCscope s;\n\tCvalue v;\n\ts.declare("x", Cvalue::make_int(3));\n'
        '\treturn s.get("x", v) == 0 && v.as_int() == 3 ? 0 : 1;\n}\n'),
    r"keywords\keyword_context.cpp": ("CONTEXT_TEST",
        'int main()\n{\n\t//Ccontext is abstract; concrete execution is tested in keywords/keyword_exec\n\treturn 0;\n}\n'),
    r"keywords\keyword.cpp": ("KEYWORD_TEST",
        'int main()\n{\n\tCkeyword k;\n\tk.set_word("if");\n'
        '\treturn k.resolve_kind() == KeywordKind::if_ ? 0 : 1;\n}\n'),
    r"keywords\keyword_node.cpp": ("KEYWORD_NODE_TEST",
        'int main()\n{\n\tCkeyword_node root;\n\troot.add(new Ckeyword_node());\n'
        '\treturn root.child_count() == 1 ? 0 : 1;\n}\n'),
    r"keywords\keyword_tree.cpp": ("KEYWORD_TREE_TEST",
        'int main()\n{\n\t//Ckeyword_tree requires CcodeParser input; see ai/interpret/validation\n\treturn 0;\n}\n'),
    r"keywords\keyword_exec.cpp": ("KEYWORD_EXEC_TEST",
        'int main()\n{\n\t//Ckeyword_exec requires a Ckeyword_tree; see ai/interpret/validation\n\treturn 0;\n}\n'),
}

for rel, (tag, body) in FILES.items():
    path = os.path.join(ROOT, rel)
    text = open(path, encoding="utf-8").read()
    marker = "//#define " + tag
    if marker in text:
        print("skip", rel)
        continue
    if not text.endswith("\n"):
        text += "\n"
    text += "\n//#define " + tag + " 0//1\n#if " + tag + "\n" + body + "#endif\n"
    open(path, "w", encoding="utf-8", newline="\n").write(text)
    print("added", rel)
