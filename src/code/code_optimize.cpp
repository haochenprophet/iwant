#include "code_optimize.h"
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <fstream>

CcodeOptimize::CcodeOptimize()
{
	this->my_init();
}

CcodeOptimize::~CcodeOptimize()
{
}

int CcodeOptimize::my_init(void *p)
{
	this->name = "CcodeOptimize";
	this->alias = "code_optimize";
	this->folded = 0;
	this->if_removed = 0;
	this->identities = 0;
	this->dead_removed = 0;
	this->rule_counts.clear();
	this->nodes_before = 0;
	this->nodes_after = 0;
	return 0;
}

CodeNode CcodeOptimize::optimize(CodeNode n)
{
	size_t i;
	CodeNode out;

	for (i = 0; i < n.kids.size(); ++i) n.kids[i] = this->optimize(n.kids[i]);
	if (n.kind == "Block")
	{
		std::vector<CodeNode> kept;
		bool terminated = false;
		for (i = 0; i < n.kids.size(); ++i)
		{
			if (terminated) { ++this->dead_removed; ++this->rule_counts["dead_after_term"]; continue; }
			kept.push_back(n.kids[i]);
			if (n.kids[i].kind == "Return" || n.kids[i].kind == "Break" || n.kids[i].kind == "Continue")
				terminated = true;
		}
		if (kept.size() != n.kids.size()) n.kids = kept;
		if (n.kids.empty()) { out.kind = "Empty"; return out; }
	}

	if (n.kind == "Binary" && n.kids.size() >= 2)
	{
		bool left_num = (n.kids[0].kind == "Number");
		bool right_num = (n.kids[1].kind == "Number");
		long long a = left_num ? strtoll(n.kids[0].value.c_str(), nullptr, 10) : 0;
		long long b = right_num ? strtoll(n.kids[1].value.c_str(), nullptr, 10) : 0;
		if (left_num && right_num)
		{
			long long r = 0;
			bool ok = true;
			int cmp = 0;
			cmp = (a < b) ? -1 : ((a > b) ? 1 : 0);
			if (0 == n.value.compare("+")) r = a + b;
			else if (0 == n.value.compare("-")) r = a - b;
			else if (0 == n.value.compare("*")) r = a * b;
			else if (0 == n.value.compare("/")) { if (0 == b) ok = false; else r = a / b; }
			else if (0 == n.value.compare("%")) { if (0 == b) ok = false; else r = a % b; }
			else if (0 == n.value.compare("==")) r = (0 == cmp);
			else if (0 == n.value.compare("!=")) r = (0 != cmp);
			else if (0 == n.value.compare("<")) r = (cmp < 0);
			else if (0 == n.value.compare(">")) r = (cmp > 0);
			else if (0 == n.value.compare("<=")) r = (cmp <= 0);
			else if (0 == n.value.compare(">=")) r = (cmp >= 0);
			else ok = false;
			if (ok)
			{
				char buf[64];
				CodeNode num;
				snprintf(buf, sizeof(buf), "%lld", r);
				num.kind = "Number";
				num.value = buf;
				++this->folded;
				++this->rule_counts["const_fold"];
				return num;
			}
		}
		//identity simplifications
		if (0 == n.value.compare("*"))
		{
			if (right_num && 1 == b) { ++this->identities; ++this->rule_counts["mul_one"]; return n.kids[0]; }
			if (left_num && 1 == a) { ++this->identities; ++this->rule_counts["mul_one"]; return n.kids[1]; }
			if ((left_num && 0 == a) || (right_num && 0 == b))
			{
				CodeNode zero;
				zero.kind = "Number";
				zero.value = "0";
				++this->identities;
				++this->rule_counts["mul_zero"];
				return zero;
			}
		}
		if (0 == n.value.compare("+"))
		{
			if (right_num && 0 == b) { ++this->identities; ++this->rule_counts["add_zero"]; return n.kids[0]; }
			if (left_num && 0 == a) { ++this->identities; ++this->rule_counts["add_zero"]; return n.kids[1]; }
		}
		if (0 == n.value.compare("-") && right_num && 0 == b) { ++this->identities; ++this->rule_counts["add_zero"]; return n.kids[0]; }
	}
	if (n.kind == "Unary" && 0 == n.value.compare("-") && n.kids.size() == 1 && n.kids[0].kind == "Number")
	{
		char buf[64];
		CodeNode num;
		snprintf(buf, sizeof(buf), "%lld", -strtoll(n.kids[0].value.c_str(), nullptr, 10));
		num.kind = "Number";
		num.value = buf;
		++this->folded;
		++this->rule_counts["unary_fold"];
		return num;
	}
	if (n.kind == "If" && !n.kids.empty() && n.kids[0].kind == "Number")
	{
		int cond = atoi(n.kids[0].value.c_str());
		++this->if_removed;
		++this->rule_counts["if_const"];
		if (cond) return (n.kids.size() > 1) ? n.kids[1] : CodeNode();
		if (n.kids.size() > 2) return n.kids[2];
		out.kind = "Empty";
		return out;
	}
	if (n.kind == "While" && !n.kids.empty() && n.kids[0].kind == "Number" &&
		0 == atoi(n.kids[0].value.c_str()))
	{
		++this->if_removed;
		++this->rule_counts["while_zero"];
		out.kind = "Empty";
		return out;
	}
	return n;
}

int CcodeOptimize::optimize_file(char *path)
{
	std::vector<CodeToken> toks;
	int n;

	if (0 != this->lexer.knowledge.load((char *)this->s_term.c_str())) return -1;
	n = this->lexer.scan(path, toks);
	if (n < 0) return -1;
	this->knowledge = this->lexer.knowledge;
	this->parser.knowledge = this->lexer.knowledge;
	this->parser.parse_tokens(toks);
	this->nodes_before = this->parser.count_nodes(this->parser.root);
	this->parser.root = this->optimize(this->parser.root);
	this->nodes_after = this->parser.count_nodes(this->parser.root);
	return this->parser.errors;
}

int CcodeOptimize::run(char *path, char *target, char *out_path)
{
	int errors;
	std::string text;

	errors = this->optimize_file(path);
	this->dump_stats();
	if (errors > 0) return errors;
	if (target && '\0' != target[0])
	{
		if (0 != this->gen.gen_ast(this->parser.root, target, text)) return -1;
		if (out_path && '\0' != out_path[0])
		{
			std::ofstream out(out_path, std::ios::binary);
			if (!out.is_open()) { printf("Error:can not create the file:%s\n", out_path); return -1; }
			out << text;
			out.close();
			printf("opt_target=%s out=%s\n", target, out_path);
		}
		else
		{
			printf("opt_target=%s\n%s", target, text.c_str());
		}
	}
	return errors > 0 ? 1 : 0;
}

int CcodeOptimize::dump_stats()
{
	printf("opt_stats folded=%d if_removed=%d identities=%d dead_removed=%d nodes_before=%d nodes_after=%d parse_errors=%d\n",
		this->folded, this->if_removed, this->identities, this->dead_removed, this->nodes_before,
		this->nodes_after, this->parser.errors);
	printf("opt_rules const_fold=%d unary_fold=%d mul_one=%d add_zero=%d mul_zero=%d if_const=%d "
		"while_zero=%d dead_after_term=%d\n",
		this->rule_counts["const_fold"], this->rule_counts["unary_fold"], this->rule_counts["mul_one"],
		this->rule_counts["add_zero"], this->rule_counts["mul_zero"], this->rule_counts["if_const"],
		this->rule_counts["while_zero"], this->rule_counts["dead_after_term"]);
	return 0;
}

#ifndef CODE_OPTIMIZE_TEST
#define CODE_OPTIMIZE_TEST 0//1
#endif

#if CODE_OPTIMIZE_TEST
int main(int argc, char *argv[])
{
	CcodeOptimize opt;

	if (argc < 3) return -1;
	opt.s_term = argv[2];
	return opt.run(argv[1], nullptr, nullptr);
}
#endif
