#include "code_optimize.h"
#include <cerrno>
#include <climits>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <fstream>
#include <string>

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
	this->nodes_before = 0;
	this->nodes_after = 0;
	this->rule_counts.clear();
	this->enabled_rules.clear();
	this->rules_explicit = 0;
	this->cli_rules = 0;
	this->cli_range_first = 0;
	this->cli_range_last = 0;
	this->cli_rules_text.clear();
	this->range_first = 0;
	this->range_last = 0;
	this->range_skipped = 0;
	return 0;
}

static const char *g_opt_rule_names[] = {
	"const_fold", "unary_fold", "mul_one", "add_zero", "mul_zero",
	"if_const", "while_zero", "dead_after_term", nullptr
};

//P84/P85: true when name is one of the optimization rule codes.
static bool opt_rule_known(const std::string &name)
{
	int k;

	for (k = 0; g_opt_rule_names[k]; ++k)
		if (0 == name.compare(g_opt_rule_names[k])) return true;
	return false;
}

//P84/P85: parse a comma separated rule name list into enabled. Leading spaces/tabs
//are skipped and empty names are ignored (P84 semantics); an unknown rule prints
//"Error:unknown opt rule:<name>" and returns -1. Return 0 on success.
static int parse_opt_rule_list(const std::string &text, std::set<std::string> &enabled)
{
	size_t start = 0;

	for (;;)
	{
		size_t comma = text.find(',', start);
		std::string name = (comma == std::string::npos) ? text.substr(start) : text.substr(start, comma - start);
		size_t i;

		for (i = 0; i < name.size(); ++i)
		{
			if (name[i] == ' ' || name[i] == '\t') continue;
			break;
		}
		if (i > 0) name.erase(0, i);
		if (!name.empty())
		{
			if (!opt_rule_known(name))
			{
				printf("Error:unknown opt rule:%s\n", name.c_str());
				return -1;
			}
			enabled.insert(name);
		}
		if (comma == std::string::npos) break;
		start = comma + 1;
	}
	return 0;
}

int CcodeOptimize::load_rules()
{
	const char *env = getenv("CODE_OPT_RULES");
	const char *file = getenv("CODE_OPT_RULE_FILE");

	this->enabled_rules.clear();
	this->rules_explicit = 0;
	if (file && '\0' != file[0] && (nullptr == env || '\0' == env[0]))
		return this->load_rules_file(file);
	if (nullptr == env || '\0' == env[0]) return 0;
	this->rules_explicit = 1;
	return parse_opt_rule_list(env, this->enabled_rules);
}

int CcodeOptimize::load_rules_file(const char *path)
{
	std::ifstream in(path, std::ios::binary);
	std::string text;
	char buf[4096];
	size_t cursor = 0;
	int k;

	if (!in.is_open())
	{
		printf("Error:can not open opt rule file:%s\n", path);
		return -1;
	}
	while (in.read(buf, sizeof(buf)) || in.gcount() > 0) text.append(buf, (size_t)in.gcount());
	in.close();
	if (std::string::npos == text.find("\"rules\""))
	{
		printf("Error:bad opt rule file:%s\n", path);
		return -1;
	}
	this->rules_explicit = 1;
	for (;;)
	{
		size_t key = text.find("\"code\"", cursor);
		size_t colon;
		size_t q1;
		size_t q2;
		size_t ekey;
		size_t ecolon;
		std::string code;
		int enabled;
		bool known = false;

		if (key == std::string::npos) break;
		colon = text.find(':', key);
		if (colon == std::string::npos) { printf("Error:bad opt rule file:%s\n", path); return -1; }
		q1 = text.find('"', colon + 1);
		if (q1 == std::string::npos) { printf("Error:bad opt rule file:%s\n", path); return -1; }
		q2 = text.find('"', q1 + 1);
		if (q2 == std::string::npos) { printf("Error:bad opt rule file:%s\n", path); return -1; }
		code = text.substr(q1 + 1, q2 - q1 - 1);
		ekey = text.find("\"enabled\"", q2);
		if (ekey == std::string::npos) { printf("Error:bad opt rule file:%s\n", path); return -1; }
		ecolon = text.find(':', ekey);
		if (ecolon == std::string::npos) { printf("Error:bad opt rule file:%s\n", path); return -1; }
		enabled = (int)strtol(text.c_str() + ecolon + 1, nullptr, 10);
		for (k = 0; g_opt_rule_names[k]; ++k)
			if (0 == code.compare(g_opt_rule_names[k])) { known = true; break; }
		if (!known)
		{
			printf("Error:unknown opt rule:%s\n", code.c_str());
			return -1;
		}
		if (enabled) this->enabled_rules.insert(code);
		cursor = q2 + 1;
	}
	return 0;
}

int CcodeOptimize::rule_on(const char *code)
{
	if (!this->rules_explicit) return 1;
	return this->enabled_rules.find(code) != this->enabled_rules.end();
}

//P77: true when a node may be optimized. Range disabled (first<=0) -> always true;
//range enabled -> only positioned nodes inside [range_first, range_last].
bool CcodeOptimize::in_range(const CodeNode &n)
{
	if (this->range_first <= 0) return true;
	if (n.line <= 0) return false;
	return n.line >= this->range_first && n.line <= this->range_last;
}

CodeNode CcodeOptimize::pass_algebraic(CodeNode n)
{
	size_t i;

	for (i = 0; i < n.kids.size(); ++i) n.kids[i] = this->pass_algebraic(n.kids[i]);
	//P77: children are already optimized; a node outside the range (or without a
	//position) is returned untouched. Counting range_skipped here is once per node:
	//pass_algebraic is the first pass to visit every original node.
	if (!this->in_range(n))
	{
		if (this->range_first > 0 && n.line <= 0) ++this->range_skipped;
		return n;
	}

	if (n.kind == "Binary" && n.kids.size() >= 2)
	{
		bool left_num = (n.kids[0].kind == "Number");
		bool right_num = (n.kids[1].kind == "Number");
		long long a = left_num ? strtoll(n.kids[0].value.c_str(), nullptr, 10) : 0;
		long long b = right_num ? strtoll(n.kids[1].value.c_str(), nullptr, 10) : 0;
		if (left_num && right_num && this->rule_on("const_fold"))
		{
			long long r = 0;
			bool ok = true;
			int cmp = (a < b) ? -1 : ((a > b) ? 1 : 0);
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
		if (0 == n.value.compare("*") && this->rule_on("mul_one"))
		{
			if (right_num && 1 == b) { ++this->identities; ++this->rule_counts["mul_one"]; return n.kids[0]; }
			if (left_num && 1 == a) { ++this->identities; ++this->rule_counts["mul_one"]; return n.kids[1]; }
		}
		if (0 == n.value.compare("*") && this->rule_on("mul_zero"))
		{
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
		if ((0 == n.value.compare("+") || 0 == n.value.compare("-")) && this->rule_on("add_zero"))
		{
			if (right_num && 0 == b) { ++this->identities; ++this->rule_counts["add_zero"]; return n.kids[0]; }
			if (0 == n.value.compare("+") && left_num && 0 == a) { ++this->identities; ++this->rule_counts["add_zero"]; return n.kids[1]; }
		}
	}
	if (n.kind == "Unary" && 0 == n.value.compare("-") && n.kids.size() == 1 &&
		n.kids[0].kind == "Number" && this->rule_on("unary_fold"))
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
	return n;
}

CodeNode CcodeOptimize::pass_control(CodeNode n)
{
	size_t i;
	CodeNode out;

	for (i = 0; i < n.kids.size(); ++i) n.kids[i] = this->pass_control(n.kids[i]);
	if (!this->in_range(n)) return n;//P77: range filter, keep out-of-range nodes as is
	if (n.kind == "If" && !n.kids.empty() && n.kids[0].kind == "Number" && this->rule_on("if_const"))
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
		0 == atoi(n.kids[0].value.c_str()) && this->rule_on("while_zero"))
	{
		++this->if_removed;
		++this->rule_counts["while_zero"];
		out.kind = "Empty";
		return out;
	}
	return n;
}

CodeNode CcodeOptimize::pass_dead(CodeNode n)
{
	size_t i;
	CodeNode out;

	for (i = 0; i < n.kids.size(); ++i) n.kids[i] = this->pass_dead(n.kids[i]);
	if (!this->in_range(n)) return n;//P77: range filter, keep out-of-range nodes as is
	if (n.kind == "Block" && this->rule_on("dead_after_term"))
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
	return n;
}

CodeNode CcodeOptimize::optimize(CodeNode n)
{
	n = this->pass_algebraic(n);
	n = this->pass_control(n);
	n = this->pass_dead(n);
	return n;
}

//P77: parse CODE_OPT_RANGE="first:last". Return 1 valid, 0 empty, -1 invalid
//(missing ':'; non-numeric/negative/zero first; first>last; overflow; trailing text).
static int parse_opt_range(const char *text, int *first, int *last)
{
	const char *colon;
	char *end = nullptr;
	long a;
	long b;

	if (nullptr == text || '\0' == text[0]) return 0;
	colon = strchr(text, ':');
	if (nullptr == colon) return -1;
	errno = 0;
	a = strtol(text, &end, 10);
	if (ERANGE == errno || end != colon || a < 1 || a > INT_MAX) return -1;
	errno = 0;
	b = strtol(colon + 1, &end, 10);
	if (ERANGE == errno || '\0' != *end || b < a || b > INT_MAX) return -1;
	*first = (int)a;
	*last = (int)b;
	return 1;
}

//P85: apply one opt CLI option. "--rules=a,b" replaces the enabled rule set
//(wins over CODE_OPT_RULES / CODE_OPT_RULE_FILE); "--range=first:last" replaces
//the source line window (wins over CODE_OPT_RANGE). Unknown option, unknown rule
//name or invalid range prints an Error line and returns -1.
int CcodeOptimize::apply_cli_options(const char *option)
{
	std::string opt;
	std::string value;

	if (nullptr == option || '\0' == option[0]) return 0;
	opt = option;
	if (0 == opt.compare(0, 8, "--rules="))
	{
		value = opt.substr(8);
		this->enabled_rules.clear();
		if (0 != parse_opt_rule_list(value, this->enabled_rules)) return -1;
		this->rules_explicit = 1;
		this->cli_rules = 1;
		this->cli_rules_text = value;
		return 0;
	}
	if (0 == opt.compare(0, 8, "--range="))
	{
		int first = 0;
		int last = 0;

		value = opt.substr(8);
		if (1 != parse_opt_range(value.c_str(), &first, &last))
		{
			//one range syntax for both sources: keep the P77 wording
			printf("Error:invalid CODE_OPT_RANGE:%s\n", value.c_str());
			return -1;
		}
		this->cli_range_first = first;
		this->cli_range_last = last;
		return 0;
	}
	printf("Error:unknown opt option:%s\n", opt.c_str());
	return -1;
}

int CcodeOptimize::optimize_file(char *path)
{
	std::vector<CodeToken> toks;
	const char *range;
	int first = 0;
	int last = 0;
	int n;

	this->range_first = 0;
	this->range_last = 0;
	this->range_skipped = 0;
	if (this->cli_range_first > 0)
	{
		//P85: --range wins, CODE_OPT_RANGE is not read
		this->range_first = this->cli_range_first;
		this->range_last = this->cli_range_last;
	}
	else
	{
		range = getenv("CODE_OPT_RANGE");
		if (nullptr != range && '\0' != range[0])
		{
			if (parse_opt_range(range, &first, &last) < 0)
			{
				printf("Error:invalid CODE_OPT_RANGE:%s\n", range);
				return -1;
			}
			this->range_first = first;
			this->range_last = last;
		}
	}
	//P85: --rules wins, CODE_OPT_RULES / CODE_OPT_RULE_FILE are not read
	if (0 == this->cli_rules && this->load_rules() < 0) return -1;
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
	if (errors < 0) return -1;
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
	printf("opt_range first=%d last=%d skipped=%d\n", this->range_first, this->range_last, this->range_skipped);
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
