// ai/object-factory/keywords_table_test.cpp
// Round 054: keyword table binding (word -> keyword object).
#include "keywords/keyword_tree.h"
#include "keywords/keyword_exec.h"
#include "code/code_lexer.h"
#include <vector>
#include <cstdio>
#include <string>

static int g_fail = 0;
static int g_checks = 0;
static void check(bool ok, const char *name)
{
	g_checks++;
	if (ok) printf("PASS %s\n", name);
	else { printf("FAIL %s\n", name); g_fail++; }
}


static Ckeyword_node *mk_num_node(const char *v)
{
	Ckeyword_node *n = new Ckeyword_node();
	n->kind = "Number";
	n->value = v;
	return n;
}

static Ckeyword_node *mk_stmt(Ckeyword *kw)
{
	Ckeyword_node *n = new Ckeyword_node();
	n->kind = "VarDecl";//any statement kind routed to keyword->execute
	n->keyword = kw;
	return n;
}


static int run_source_rc(const char *src, const char *pth)
{
	const char *kw = "E:\\github\\iwant\\doc\\interpret\\knowledge\\c_min.kw";
	FILE *fp = fopen(pth, "wb");
	if (fp == nullptr) return -1;
	fwrite(src, 1, strlen(src), fp);
	fclose(fp);

	CcodeLexer lx;
	if (lx.knowledge.load((char *)kw) != 0) return -2;
	std::vector<CodeToken> tk;
	if (lx.scan((char *)pth, tk) < 0) return -3;
	CcodeParser ps;
	ps.knowledge.load((char *)kw);
	if (ps.parse_tokens(tk) != 0) return -4;
	Ckeyword_tree tr;
	tr.build(ps.root, "c");
	Ckeyword_exec ex;
	int rc = ex.exec_tree(tr);
	remove(pth);
	return rc;
}

int main()
{
	Ckeyword_tree tree;

	Ckeyword *kif = tree.make_keyword("if");
	check(kif != nullptr, "make if");
	check(kif != nullptr && kif->alias == "if", "if alias");
	check(kif != nullptr && kif->name == "Cif", "if class");

	Ckeyword *kw = tree.make_keyword("while");
	check(kw != nullptr && kw->name == "Cwhile", "while class");

	Ckeyword *kr = tree.make_keyword("return");
	check(kr != nullptr && kr->name == "Creturn", "return class");

	Ckeyword *ku = tree.make_keyword("zzz_unknown");
	check(ku != nullptr && ku->alias == "zzz_unknown", "unknown alias kept");
	check(ku != nullptr && ku->name == "Ckeyword_zzz_unknown", "unknown uses generic class");

	check(tree.make_keyword(nullptr) == nullptr, "null word returns null");


	// ---- Round 055: statement layer first execution (if + print gap)
	{
		Ckeyword *kif = tree.make_keyword("if");
		Ckeyword *kpr = tree.make_keyword("print");
		check(kif != nullptr && kpr != nullptr, "statement keywords");

		Ckeyword_exec ctx;
		int before = ctx.gaps;

		Ckeyword_node *pn = mk_stmt(kpr);
		check(ctx.exec(pn) != 0, "gap keyword reports non-zero");
		check(ctx.gaps == before + 1, "gap count incremented");
		check(kpr->result.as_string() == "gap:print", "gap result string");

		Ckeyword_node *idX = new Ckeyword_node(); idX->kind = "Ident"; idX->value = "x";
		Ckeyword_node *asgX = new Ckeyword_node(); asgX->kind = "Assign";
		asgX->add(idX); asgX->add(mk_num_node("5"));

		Ckeyword_node *ifT = new Ckeyword_node();
		ifT->kind = "If"; ifT->keyword = kif;
		ifT->add(mk_num_node("1"));
		ifT->add(asgX);
		check(ctx.exec(ifT) == 0, "if true executes");
		Cvalue xv;
		check(ctx.get("x", xv) == 0 && xv.as_int() == 5, "if true runs assign body");
		check(kif->result.as_bool(), "if result true");

		Ckeyword_node *idY = new Ckeyword_node(); idY->kind = "Ident"; idY->value = "y";
		Ckeyword_node *asgY = new Ckeyword_node(); asgY->kind = "Assign";
		asgY->add(idY); asgY->add(mk_num_node("9"));

		Ckeyword_node *ifF = new Ckeyword_node();
		ifF->kind = "If"; ifF->keyword = kif;
		ifF->add(mk_num_node("0"));
		ifF->add(asgY);
		check(ctx.exec(ifF) == 0, "if false executes");
		Cvalue yv;
		check(ctx.get("y", yv) != 0, "if false skips body");
		check(!kif->result.as_bool(), "if result false");
	}


	// ---- Round 063: source -> tokens -> AST -> keyword tree -> exec
	{
		const char *srcPath = "E:\\github\\iwant\\ai\\object-factory\\tmp_parse_063.c";
		const char *source = "x = 1 + 2;";
		FILE *fp = fopen(srcPath, "wb");
		check(fp != nullptr && fwrite(source, 1, strlen(source), fp) == strlen(source), "write source");
		if (fp != nullptr) fclose(fp);

		CcodeLexer lexer;
		std::vector<CodeToken> toks;
		check(lexer.scan((char *)srcPath, toks) >= 0 && toks.size() > 0, "lex tokens");

		CcodeParser parser;
		check(parser.parse_tokens(toks) == 0, "parse no errors");
		check(parser.root.kids.size() > 0, "program has statements");

		Ckeyword_tree tree;
		check(tree.build(parser.root) > 0 && tree.root != nullptr, "keyword tree built");

		Ckeyword_exec exec;
		check(exec.exec(tree.root) == 0, "exec program");
		Cvalue xv;
		check(exec.get("x", xv) == 0 && xv.as_int() == 3, "x == 3 from source");

		remove(srcPath);
	}


	// ---- Round 064: source-level if and while
	{
		const char *kwPath = "E:\\github\\iwant\\doc\\interpret\\knowledge\\c_min.kw";
		const char *p1 = "E:\\github\\iwant\\ai\\object-factory\\tmp_if_064.c";
		const char *src1 = "x = 0; if (1) { x = 7; } else { x = 9; }";
		FILE *fp = fopen(p1, "wb");
		check(fp != nullptr && fwrite(src1, 1, strlen(src1), fp) == strlen(src1), "if source written");
		if (fp != nullptr) fclose(fp);

		CcodeLexer lx; std::vector<CodeToken> tk;
		check(lx.knowledge.load((char *)kwPath) == 0, "if knowledge");
		check(lx.scan((char *)p1, tk) >= 0, "if lex");
		CcodeParser ps;
		ps.knowledge.load((char *)kwPath);
		check(ps.parse_tokens(tk) == 0, "if parse");
		Ckeyword_tree tr;
		check(tr.build(ps.root) > 0, "if tree");
		Ckeyword_exec ex;
		check(ex.exec(tr.root) == 0, "if exec");
		Cvalue xv;
		check(ex.get("x", xv) == 0 && xv.as_int() == 7, "if true branch x==7");
		remove(p1);

		const char *p2 = "E:\\github\\iwant\\ai\\object-factory\\tmp_while_064.c";
		const char *src2 = "i = 0; while (i < 3) { i = i + 1; }";
		FILE *fp2 = fopen(p2, "wb");
		check(fp2 != nullptr && fwrite(src2, 1, strlen(src2), fp2) == strlen(src2), "while source written");
		if (fp2 != nullptr) fclose(fp2);

		CcodeLexer lx2; std::vector<CodeToken> tk2;
		check(lx2.knowledge.load((char *)kwPath) == 0, "while knowledge");
		check(lx2.scan((char *)p2, tk2) >= 0, "while lex");
		CcodeParser ps2;
		ps2.knowledge.load((char *)kwPath);
		check(ps2.parse_tokens(tk2) == 0, "while parse");
		Ckeyword_tree tr2;
		check(tr2.build(ps2.root) > 0, "while tree");
		Ckeyword_exec ex2;
		check(ex2.exec(tr2.root) == 0, "while exec");
		Cvalue iv;
		check(ex2.get("i", iv) == 0 && iv.as_int() == 3, "while loop i==3");
		remove(p2);
	}


	// ---- Round 065: else branch, nested if, loop with inner if
	{
		const char *kwPath = "E:\\github\\iwant\\doc\\interpret\\knowledge\\c_min.kw";
		const char *src = "x = 0; if (0) { x = 9; } else { x = 5; }"
			" a = 0; if (1) { if (1) { a = 3; } }"
			" m = 0; n = 0; while (n < 3) { n = n + 1; if (n == 2) { m = 42; } }";
		const char *pth = "E:\\github\\iwant\\ai\\object-factory\\tmp_cf_065.c";
		FILE *fp = fopen(pth, "wb");
		check(fp != nullptr && fwrite(src, 1, strlen(src), fp) == strlen(src), "cf source written");
		if (fp != nullptr) fclose(fp);

		CcodeLexer lx; std::vector<CodeToken> tk;
		check(lx.knowledge.load((char *)kwPath) == 0, "cf knowledge");
		check(lx.scan((char *)pth, tk) >= 0, "cf lex");
		CcodeParser ps;
		ps.knowledge.load((char *)kwPath);
		check(ps.parse_tokens(tk) == 0, "cf parse");
		Ckeyword_tree tr;
		check(tr.build(ps.root) > 0, "cf tree");
		Ckeyword_exec ex;
		check(ex.exec(tr.root) == 0, "cf exec");

		Cvalue v;
		check(ex.get("x", v) == 0 && v.as_int() == 5, "else branch x==5");
		check(ex.get("a", v) == 0 && v.as_int() == 3, "nested if a==3");
		check(ex.get("n", v) == 0 && v.as_int() == 3, "while n==3");
		check(ex.get("m", v) == 0 && v.as_int() == 42, "inner if m==42 (outer declared)");
		remove(pth);
	}


	// ---- Round 066: for + break/continue
	{
		const char *kwPath = "E:\\github\\iwant\\doc\\interpret\\knowledge\\c_min.kw";
		const char *src =
			" s = 0; for (i = 0; i < 4; i = i + 1) { s = s + i; }"
			" k = 0; while (k < 10) { k = k + 1; if (k == 3) { break; } }"
			" c = 0; t = 0; while (c < 5) { c = c + 1; if (c == 2) { continue; } t = t + 1; }";
		const char *pth = "E:\\github\\iwant\\ai\\object-factory\\tmp_loop_066.c";
		FILE *fp = fopen(pth, "wb");
		check(fp != nullptr && fwrite(src, 1, strlen(src), fp) == strlen(src), "loop source written");
		if (fp != nullptr) fclose(fp);

		CcodeLexer lx; std::vector<CodeToken> tk;
		check(lx.knowledge.load((char *)kwPath) == 0, "loop knowledge");
		check(lx.scan((char *)pth, tk) >= 0, "loop lex");
		CcodeParser ps;
		ps.knowledge.load((char *)kwPath);
		check(ps.parse_tokens(tk) == 0, "loop parse");
		Ckeyword_tree tr;
		check(tr.build(ps.root) > 0, "loop tree");
		Ckeyword_exec ex;
		check(ex.exec(tr.root) == 0, "loop exec");

		Cvalue v;
		check(ex.get("s", v) == 0 && v.as_int() == 6, "for sum s==6");
		check(ex.get("k", v) == 0 && v.as_int() == 3, "break stops at k==3");
		check(ex.get("c", v) == 0 && v.as_int() == 5, "continue loop c==5");
		check(ex.get("t", v) == 0 && v.as_int() == 4, "continue skips t++ once");
		remove(pth);
	}


	// ---- Round 068: function definition + call + return
	{
		const char *kwPath = "E:\\github\\iwant\\doc\\interpret\\knowledge\\c_min.kw";
		const char *src = "int f() { return 3; } int g(int a) { return a + 1; } x = f(); y = g(2);";
		const char *pth = "E:\\github\\iwant\\ai\\object-factory\\tmp_fn_068.c";
		FILE *fp = fopen(pth, "wb");
		check(fp != nullptr && fwrite(src, 1, strlen(src), fp) == strlen(src), "fn source written");
		if (fp != nullptr) fclose(fp);

		CcodeLexer lx; std::vector<CodeToken> tk;
		check(lx.knowledge.load((char *)kwPath) == 0, "fn knowledge");
		check(lx.scan((char *)pth, tk) >= 0, "fn lex");
		CcodeParser ps;
		ps.knowledge.load((char *)kwPath);
		check(ps.parse_tokens(tk) == 0, "fn parse");
		Ckeyword_tree tr;
		check(tr.build(ps.root) > 0, "fn tree");
		Ckeyword_exec ex;
		check(ex.exec(tr.root) == 0, "fn exec");

		Cvalue v;
		check(ex.get("x", v) == 0 && v.as_int() == 3, "zero-arg f() == 3");
		check(ex.get("y", v) == 0 && v.as_int() == 3, "g(2) == 3");
		remove(pth);
	}


	// ---- Round 069: recursion (factorial)
	{
		const char *kwPath = "E:\\github\\iwant\\doc\\interpret\\knowledge\\c_min.kw";
		const char *src = "int fact(int n) { if (n <= 1) { return 1; } return n * fact(n - 1); } r = fact(5);";
		const char *pth = "E:\\github\\iwant\\ai\\object-factory\\tmp_rec_069.c";
		FILE *fp = fopen(pth, "wb");
		check(fp != nullptr && fwrite(src, 1, strlen(src), fp) == strlen(src), "rec source written");
		if (fp != nullptr) fclose(fp);

		CcodeLexer lx; std::vector<CodeToken> tk;
		check(lx.knowledge.load((char *)kwPath) == 0, "rec knowledge");
		check(lx.scan((char *)pth, tk) >= 0, "rec lex");
		CcodeParser ps;
		ps.knowledge.load((char *)kwPath);
		check(ps.parse_tokens(tk) == 0, "rec parse");
		Ckeyword_tree tr;
		check(tr.build(ps.root) > 0, "rec tree");
		Ckeyword_exec ex;
		check(ex.exec(tr.root) == 0, "rec exec");

		Cvalue v;
		check(ex.get("r", v) == 0 && v.as_int() == 120, "fact(5) == 120");
		remove(pth);
	}


	// ---- Round 070: switch / array index / deeper recursion
	{
		const char *kwPath = "E:\\github\\iwant\\doc\\interpret\\knowledge\\c_min.kw";
		const char *src =
			" x = 0; switch (2) { case 1: x = 10; break; case 2: x = 20; break; default: x = 30; }"
			" int a[3]; a[0] = 5; a[1] = 7; y = a[0] + a[1];"
			" int sum(int n) { if (n <= 0) { return 0; } return n + sum(n - 1); } z = sum(100);";
		const char *pth = "E:\\github\\iwant\\ai\\object-factory\\tmp_sw_070.c";
		FILE *fp = fopen(pth, "wb");
		check(fp != nullptr && fwrite(src, 1, strlen(src), fp) == strlen(src), "sw source written");
		if (fp != nullptr) fclose(fp);

		CcodeLexer lx; std::vector<CodeToken> tk;
		check(lx.knowledge.load((char *)kwPath) == 0, "sw knowledge");
		check(lx.scan((char *)pth, tk) >= 0, "sw lex");
		CcodeParser ps;
		ps.knowledge.load((char *)kwPath);
		check(ps.parse_tokens(tk) == 0, "sw parse");
		Ckeyword_tree tr;
		check(tr.build(ps.root) > 0, "sw tree");
		Ckeyword_exec ex;
		check(ex.exec(tr.root) == 0, "sw exec");

		Cvalue v;
		check(ex.get("x", v) == 0 && v.as_int() == 20, "switch case 2 -> x==20");
		check(ex.get("y", v) == 0 && v.as_int() == 12, "array index y==12");
		check(ex.get("z", v) == 0 && v.as_int() == 5050, "sum(100)==5050 (depth 100)");
		remove(pth);
	}


	// ---- Round 072: python branch (indentation, no block scope)
	{
		const char *kwPath = "E:\\github\\iwant\\doc\\interpret\\knowledge\\py_min.kw";
		const char *src = "x = 1\nif x == 1:\n    y = 2\ni = 0\nwhile i < 3:\n    i = i + 1\n";
		const char *pth = "E:\\github\\iwant\\ai\\object-factory\\tmp_py_072.py";
		FILE *fp = fopen(pth, "wb");
		check(fp != nullptr && fwrite(src, 1, strlen(src), fp) == strlen(src), "py source written");
		if (fp != nullptr) fclose(fp);

		CcodeLexer lx; std::vector<CodeToken> tk;
		check(lx.knowledge.load((char *)kwPath) == 0, "py knowledge");
		check(lx.scan((char *)pth, tk) >= 0, "py lex");
		CcodeParser ps;
		ps.knowledge.load((char *)kwPath);
		check(ps.parse_tokens(tk) == 0, "py parse");
		Ckeyword_tree tr;
		check(tr.build(ps.root, "py") > 0, "py tree (language carried)");
		// Round 072 finding: executor language is a separate switch; default is C semantics
		Ckeyword_exec ex;
		check(ex.exec(tr.root) == 0, "py exec (default lang)");
		Cvalue v;
		check(ex.get("y", v) != 0, "default lang loses py block var (documents gap)");

		Ckeyword_exec ex2;
		ex2.language = "py";
		check(ex2.exec(tr.root) == 0, "py exec (language=py)");
		check(ex2.get("y", v) == 0 && v.as_int() == 2, "py if y==2 with language=py");
		check(ex2.get("i", v) == 0 && v.as_int() == 3, "py while i==3");

		Ckeyword_exec ex3;
		check(ex3.exec_tree(tr) == 0, "exec_tree runs");
		check(ex3.get("y", v) == 0 && v.as_int() == 2, "exec_tree inherits py language");
		remove(pth);
	}


	// ---- Round 074: budget exceeded must fail loudly (B10 fix)
	{
		const char *kwPath = "E:\\github\\iwant\\doc\\interpret\\knowledge\\c_min.kw";
		const char *src = "int sum(int n) { if (n <= 0) { return 0; } return n + sum(n - 1); } z = sum(300);";
		const char *pth = "E:\\github\\iwant\\ai\\object-factory\\tmp_budget_074.c";
		FILE *fp = fopen(pth, "wb");
		check(fp != nullptr && fwrite(src, 1, strlen(src), fp) == strlen(src), "budget source written");
		if (fp != nullptr) fclose(fp);

		CcodeLexer lx; std::vector<CodeToken> tk;
		lx.knowledge.load((char *)kwPath);
		check(lx.scan((char *)pth, tk) >= 0, "budget lex");
		CcodeParser ps;
		ps.knowledge.load((char *)kwPath);
		check(ps.parse_tokens(tk) == 0, "budget parse");
		Ckeyword_tree tr;
		check(tr.build(ps.root, "c") > 0, "budget tree");
		Ckeyword_exec ex;
		check(ex.exec_tree(tr) != 0, "budget exceeded returns non-zero");
		Cvalue v;
		check(ex.get("z", v) != 0, "no silent truncated result");
		remove(pth);
	}


	// ---- Round 075: error propagation audit (unknown identifier in each construct)
	{
		check(run_source_rc("if (zzz) { x = 1; }", "E:\\github\\iwant\\ai\\object-factory\\tmp_e075a.c") != 0, "if condition error propagates");
		check(run_source_rc("while (zzz) { x = 1; }", "E:\\github\\iwant\\ai\\object-factory\\tmp_e075b.c") != 0, "while condition error propagates");
		check(run_source_rc("x = zzz + 1;", "E:\\github\\iwant\\ai\\object-factory\\tmp_e075c.c") != 0, "binary operand error propagates");
		check(run_source_rc("switch (zzz) { case 1: x = 1; }", "E:\\github\\iwant\\ai\\object-factory\\tmp_e075d.c") != 0, "switch condition error propagates");
	}


	// ---- Round 076: raise parses and fails at execution (G83)
	{
		const char *kwPath = "E:\\github\\iwant\\doc\\interpret\\knowledge\\c_min.kw";
		const char *src = "raise 1;";
		const char *pth = "E:\\github\\iwant\\ai\\object-factory\\tmp_raise_076.c";
		FILE *fp = fopen(pth, "wb");
		check(fp != nullptr && fwrite(src, 1, strlen(src), fp) == strlen(src), "raise source written");
		if (fp != nullptr) fclose(fp);

		CcodeLexer lx; std::vector<CodeToken> tk;
		lx.knowledge.load((char *)kwPath);
		check(lx.scan((char *)pth, tk) >= 0, "raise lex");
		CcodeParser ps;
		ps.knowledge.load((char *)kwPath);
		check(ps.parse_tokens(tk) == 0, "raise parses");
		Ckeyword_tree tr;
		check(tr.build(ps.root, "c") > 0, "raise tree");
		Ckeyword_exec ex;
		check(ex.exec_tree(tr) != 0, "raise fails at exec");
		check(ex.output.find("raise:") != std::string::npos, "raise error message");
		remove(pth);
	}


	// ---- Round 080: multi-parameter functions
	{
		const char *kwPath = "E:\\github\\iwant\\doc\\interpret\\knowledge\\c_min.kw";
		const char *src = "int add(int a, int b) { return a + b; }"
			" int sum3(int a, int b, int c) { return a + b + c; }"
			" int sub(int a, int b) { return a - b; }"
			" x = add(2, 3); y = sum3(1, 2, 3); z = sub(9, 4); w = sub(4, 9);";
		const char *pth = "E:\\github\\iwant\\ai\\object-factory\\tmp_multi_080.c";
		FILE *fp = fopen(pth, "wb");
		check(fp != nullptr && fwrite(src, 1, strlen(src), fp) == strlen(src), "multi source written");
		if (fp != nullptr) fclose(fp);

		CcodeLexer lx; std::vector<CodeToken> tk;
		lx.knowledge.load((char *)kwPath);
		check(lx.scan((char *)pth, tk) >= 0, "multi lex");
		CcodeParser ps;
		ps.knowledge.load((char *)kwPath);
		check(ps.parse_tokens(tk) == 0, "multi parse");
		Ckeyword_tree tr;
		check(tr.build(ps.root, "c") > 0, "multi tree");
		Ckeyword_exec ex;
		check(ex.exec_tree(tr) == 0, "multi exec");

		Cvalue v;
		check(ex.get("x", v) == 0 && v.as_int() == 5, "add(2,3)==5");
		check(ex.get("y", v) == 0 && v.as_int() == 6, "sum3(1,2,3)==6");
		check(ex.get("z", v) == 0 && v.as_int() == 5, "sub(9,4)==5 (order matters)");
		check(ex.get("w", v) == 0 && v.as_int() == -5, "sub(4,9)==-5 (order matters)");
		remove(pth);
	}


	// ---- Round 082: default parameter values
	{
		const char *kwPath = "E:\\github\\iwant\\doc\\interpret\\knowledge\\c_min.kw";
		const char *src = "int inc(int a, int b = 2) { return a + b; }"
			" int dec(int a, int b) { return a - b; }"
			" x = inc(1); y = inc(1, 10); z = dec(5, 2);";
		const char *pth = "E:\\github\\iwant\\ai\\object-factory\\tmp_def_082.c";
		FILE *fp = fopen(pth, "wb");
		check(fp != nullptr && fwrite(src, 1, strlen(src), fp) == strlen(src), "default source written");
		if (fp != nullptr) fclose(fp);

		CcodeLexer lx; std::vector<CodeToken> tk;
		lx.knowledge.load((char *)kwPath);
		check(lx.scan((char *)pth, tk) >= 0, "default lex");
		CcodeParser ps;
		ps.knowledge.load((char *)kwPath);
		check(ps.parse_tokens(tk) == 0, "default parse");
		Ckeyword_tree tr;
		check(tr.build(ps.root, "c") > 0, "default tree");
		Ckeyword_exec ex;
		check(ex.exec_tree(tr) == 0, "default exec");

		Cvalue v;
		check(ex.get("x", v) == 0 && v.as_int() == 3, "inc(1) uses default b=2 -> 3");
		check(ex.get("y", v) == 0 && v.as_int() == 11, "inc(1,10) overrides default -> 11");
		check(ex.get("z", v) == 0 && v.as_int() == 3, "dec(5,2) -> 3");
		remove(pth);

		check(run_source_rc("int inc(int a, int b = 2) { return a + b; } q = inc();",
			"E:\\github\\iwant\\ai\\object-factory\\tmp_def_082b.c") != 0, "missing non-default arg still fails");
	}


	// ---- Round 083: C-like assert (pass, paren form, fail with message)
	{
		const char *kwPath = "E:\\github\\iwant\\doc\\interpret\\knowledge\\c_min.kw";
		const char *p1 = "E:\\github\\iwant\\ai\\object-factory\\tmp_as83a.c";
		const char *s1 = "assert 1; x = 5;";
		FILE *fp = fopen(p1, "wb");
		check(fp != nullptr && fwrite(s1, 1, strlen(s1), fp) == strlen(s1), "assert source written");
		if (fp != nullptr) fclose(fp);

		CcodeLexer lx; std::vector<CodeToken> tk;
		lx.knowledge.load((char *)kwPath);
		check(lx.scan((char *)p1, tk) >= 0, "assert lex");
		CcodeParser ps;
		ps.knowledge.load((char *)kwPath);
		check(ps.parse_tokens(tk) == 0, "assert parse");
		Ckeyword_tree tr;
		check(tr.build(ps.root, "c") > 0, "assert tree");
		Ckeyword_exec ex;
		check(ex.exec_tree(tr) == 0, "assert 1 passes");
		Cvalue v;
		check(ex.get("x", v) == 0 && v.as_int() == 5, "assert 1 continues");
		remove(p1);

		check(run_source_rc("assert(1); y = 6;", "E:\\github\\iwant\\ai\\object-factory\\tmp_as83b.c") == 0, "assert(1) paren form");

		const char *p3 = "E:\\github\\iwant\\ai\\object-factory\\tmp_as83c.c";
		const char *s3 = "assert 0;";
		FILE *fp3 = fopen(p3, "wb");
		check(fp3 != nullptr && fwrite(s3, 1, strlen(s3), fp3) == strlen(s3), "assert fail source");
		if (fp3 != nullptr) fclose(fp3);
		CcodeLexer lx3; std::vector<CodeToken> tk3;
		lx3.knowledge.load((char *)kwPath);
		lx3.scan((char *)p3, tk3);
		CcodeParser ps3;
		ps3.knowledge.load((char *)kwPath);
		ps3.parse_tokens(tk3);
		Ckeyword_tree tr3;
		tr3.build(ps3.root, "c");
		Ckeyword_exec ex3;
		check(ex3.exec_tree(tr3) != 0, "assert 0 fails");
		check(ex3.output.find("assertion failed") != std::string::npos, "assert failure message");
		remove(p3);
	}

	printf("checks=%d fail=%d\n", g_checks, g_fail);
	return (g_fail == 0) ? 0 : 1;
}
