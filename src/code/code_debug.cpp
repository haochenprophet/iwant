#include "code_debug.h"
#include "code_ir.h"
#include <chrono>
#include <cstdio>
#include <cstring>
#include <fstream>

CcodeDebug::CcodeDebug()
{
	this->my_init();
}

CcodeDebug::~CcodeDebug()
{
}

int CcodeDebug::my_init(void *p)
{
	this->name = "CcodeDebug";
	this->alias = "code_debug";
	this->stages = 0;
	this->failed_stage = -1;
	return 0;
}

int CcodeDebug::add(const char *stage, bool ok, long long ms, const std::string &detail)
{
	char buf[512];

	snprintf(buf, sizeof(buf), "trace:stage=%s status=%s ms=%lld %s",
		stage ? stage : "?", ok ? "ok" : "fail", ms, detail.c_str());
	this->trace.push_back(std::string(buf));
	printf("%s\n", buf);
	++this->stages;
	if (!ok)
	{
		this->failed_at(stage);
		printf("trace_result=fail stages=%d\n", this->stages);
	}
	return ok ? 0 : 1;
}

int CcodeDebug::failed_at(const char *stage)
{
	(void)stage;
	this->failed_stage = this->stages - 1;
	return -1;
}

int CcodeDebug::flush_trace()
{
	std::ofstream out;

	if (this->trace_path.empty()) return 0;
	out.open(this->trace_path.c_str());
	if (!out.is_open())
	{
		printf("Error:can not create the trace file:%s\n", this->trace_path.c_str());
		return -1;
	}
	for (size_t i = 0; i < this->trace.size(); ++i) out << this->trace[i] << "\n";
	out.close();
	if (!out) return -1;
	printf("trace=%s\n", this->trace_path.c_str());
	return 0;
}

int CcodeDebug::debug_file(char *source, char *target, char *trace_out)
{
	using clock = std::chrono::steady_clock;
	CcodeLexer lex;
	CcodeParser parser;
	CcodeSemantic sem;
	CcodeIR ir;
	CcodeGen gen;
	CcodeVerify verify;
	std::vector<CodeToken> tokens;
	std::string tmp;
	bool ok;
	long long ms;

	if (nullptr == source || nullptr == target) return 1;
	this->trace.clear();
	this->stages = 0;
	this->failed_stage = -1;
	this->trace_path = (nullptr != trace_out) ? trace_out : "";
	if (this->trace_path.empty()) this->trace_path = "";

	//stage 1: lex
	auto t0 = clock::now();
	ok = (0 == lex.knowledge.load((char *)this->s_term.c_str())) && (lex.scan(source, tokens) >= 0);
	ms = (long long)std::chrono::duration_cast<std::chrono::milliseconds>(clock::now() - t0).count();
	{
		char detail[128];
		snprintf(detail, sizeof(detail), "tokens=%u", (unsigned int)tokens.size());
		if (this->add("lex", ok, ms, detail) != 0) { this->flush_trace(); return 1; }
	}

	//stage 2: parse
	t0 = clock::now();
	parser.knowledge = lex.knowledge;
	parser.parse_tokens(tokens);
	ok = (parser.errors == 0);
	ms = (long long)std::chrono::duration_cast<std::chrono::milliseconds>(clock::now() - t0).count();
	{
		char detail[128];
		snprintf(detail, sizeof(detail), "ast_nodes=%d parse_errors=%d",
			parser.count_nodes(parser.root), parser.errors);
		if (this->add("parse", ok, ms, detail) != 0) { this->flush_trace(); return 1; }
	}

	//stage 3: semantic
	t0 = clock::now();
	sem.s_term = this->s_term;
	sem.check_file(source);
	ok = (sem.errors == 0);
	ms = (long long)std::chrono::duration_cast<std::chrono::milliseconds>(clock::now() - t0).count();
	{
		char detail[128];
		snprintf(detail, sizeof(detail), "symbols=%u sem_errors=%d",
			(unsigned int)sem.symbols.size(), sem.errors);
		if (this->add("semantic", ok, ms, detail) != 0) { this->flush_trace(); return 1; }
	}

	//stage 4: ir
	t0 = clock::now();
	ir.s_term = this->s_term;
	ok = (ir.build_file(source) > 0) && (ir.parser.errors == 0);
	ms = (long long)std::chrono::duration_cast<std::chrono::milliseconds>(clock::now() - t0).count();
	{
		char detail[128];
		snprintf(detail, sizeof(detail), "ir_nodes=%d", ir.count());
		if (this->add("ir", ok, ms, detail) != 0) { this->flush_trace(); return 1; }
	}

	//stage 5: gen (write to temp path)
	verify.temp_path(tmp, (0 == strcmp(target, "py") || 0 == strcmp(target, "python")) ? ".py" : ".cpp");
	t0 = clock::now();
	gen.s_term = this->s_term;
	ok = (0 == gen.gen_file(source, target, (char *)tmp.c_str()));
	ms = (long long)std::chrono::duration_cast<std::chrono::milliseconds>(clock::now() - t0).count();
	{
		char detail[512];
		snprintf(detail, sizeof(detail), "gen_lines=%d out=%s", gen.out_lines, tmp.c_str());
		if (this->add("gen", ok, ms, detail) != 0) { this->flush_trace(); return 1; }
	}

	//stage 6: verify
	t0 = clock::now();
	verify.s_term = this->s_term;
	{
		int ret = verify.verify_file(source, target);
		ok = (0 == ret);
		ms = (long long)std::chrono::duration_cast<std::chrono::milliseconds>(clock::now() - t0).count();
		char detail[256];
		snprintf(detail, sizeof(detail), "verify_exit=%d", ret);
		if (this->add("verify", ok, ms, detail) != 0) { this->flush_trace(); return 1; }
	}

	this->flush_trace();
	printf("trace_result=ok stages=%d\n", this->stages);
	return 0;
}

#ifndef CODE_DEBUG_TEST
#define CODE_DEBUG_TEST 0//1
#endif

#if CODE_DEBUG_TEST
int main(int argc, char *argv[])
{
	CcodeDebug d;

	if (argc < 4) return -1;
	d.s_term = argv[2];
	return d.debug_file(argv[1], argv[3], nullptr);
}
#endif
