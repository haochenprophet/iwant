#include "keywords/keyword_tree.h"
#include "keywords/keyword_exec.h"
#include "code/code_lexer.h"
#include <cstdio>
#include <cstring>
#include <vector>

static const char *KW = "E:\\github\\iwant\\doc\\interpret\\knowledge\\c_min.kw";

static int run(const char *src, const char *path, int *out_rc, long long *out_z)
{
	FILE *fp = fopen(path, "wb");
	if (fp == nullptr) return -1;
	fwrite(src, 1, strlen(src), fp);
	fclose(fp);

	CcodeLexer lx;
	if (lx.knowledge.load((char *)KW) != 0) return -2;
	std::vector<CodeToken> tk;
	if (lx.scan((char *)path, tk) < 0) return -3;
	CcodeParser ps;
	ps.knowledge.load((char *)KW);
	if (ps.parse_tokens(tk) != 0) return -4;
	Ckeyword_tree tr;
	tr.build(ps.root, "c");
	Ckeyword_exec ex;
	*out_rc = ex.exec_tree(tr);
	n_keyword::Cvalue v;
	*out_z = (ex.get("z", v) == 0) ? v.as_int() : -1;
	remove(path);
	return 0;
}

int main()
{
	int rc = 0;
	long long z = 0;

	const char *s200 = "int sum(int n) { if (n <= 0) { return 0; } return n + sum(n - 1); } z = sum(200);";
	int e1 = run(s200, "E:\\github\\iwant\\ai\\object-factory\\tmp_b200.c", &rc, &z);
	printf("depth200: err=%d rc=%d z=%lld\n", e1, rc, z);

	const char *s300 = "int sum(int n) { if (n <= 0) { return 0; } return n + sum(n - 1); } z = sum(300);";
	int e2 = run(s300, "E:\\github\\iwant\\ai\\object-factory\\tmp_b300.c", &rc, &z);
	printf("depth300: err=%d rc=%d z=%lld\n", e2, rc, z);

	return (e1 != 0 || e2 != 0) ? 1 : 0;
}
