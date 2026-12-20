#include "keywords.h"
#include "keywords_action.i"

#include "code/code_knowledge.h"
#include "code/code_lexer.h"
#include "code/code_parser.h"
#include "keyword_exec.h"
#include "keyword_php.h"
#include "keyword_preprocess.h"
#include "keyword_sql.h"
#include "keyword_tree.h"
#include "keyword.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include <string>
#include <vector>

namespace n_keyword {

	extern n_keyword::Ckeyword *make_keyword_all(const char *word);
	extern const char *keyword_words[];

	Ckeywords::Ckeywords()
	{
		this->trace = 0;
		this->nodes = 0;
		this->keyword_nodes = 0;
		this->parse_errors = 0;
		this->steps = 0;
		this->gaps = 0;
		this->my_init();
	}

	Ckeywords::~Ckeywords()
	{
	}

	int Ckeywords::my_init(void *p)
	{
		this->name = "Ckeywords";
		this->alias = "keywords";
		return 0;
	}

	std::string Ckeywords::detect_lang(const std::string &path)
	{
		size_t dot = path.find_last_of('.');

		if (dot != std::string::npos)
		{
			std::string ext = path.substr(dot);
			if (ext == ".c") return "c";
			if (ext == ".py") return "py";
			if (ext == ".java") return "java";
			if (ext == ".php") return "php";
			if (ext == ".js" || ext == ".mjs" || ext == ".cjs") return "js";
			if (ext == ".ts" || ext == ".tsx") return "ts";
			if (ext == ".cs") return "cs";
			if (ext == ".go") return "go";
			if (ext == ".rs") return "rs";
			if (ext == ".sql") return "sql";
			if (ext == ".mm" || ext == ".m") return "objc";
			if (ext == ".swift") return "swift";
			if (ext == ".kt" || ext == ".kts") return "kotlin";
			if (ext == ".rb") return "ruby";
			if (ext == ".pl" || ext == ".pm") return "perl";
			if (ext == ".lua") return "lua";
			if (ext == ".sh" || ext == ".bash") return "sh";
			if (ext == ".scala" || ext == ".sc") return "scala";
			if (ext == ".dart") return "dart";
			if (ext == ".r") return "r";
			if (ext == ".groovy" || ext == ".gvy") return "groovy";
		}
		return "cpp";
	}

	std::string Ckeywords::default_kdb(const std::string &lang)
	{
		const char *env = getenv("CODE_KDB");
		if (env && env[0]) return std::string(env);
		if (lang == "py" || lang == "python") return std::string("ai/interpret/knowledge/py.kdb");
		if (lang == "java") return std::string("ai/interpret/knowledge/java.kdb");
		if (lang == "php") return std::string("ai/interpret/knowledge/php.kdb");
		if (lang == "c") return std::string("ai/interpret/knowledge/c.kdb");
		if (lang == "js" || lang == "javascript") return std::string("ai/interpret/knowledge/js.kdb");
		if (lang == "ts" || lang == "typescript") return std::string("ai/interpret/knowledge/ts.kdb");
		if (lang == "cs" || lang == "csharp") return std::string("ai/interpret/knowledge/cs.kdb");
		if (lang == "go" || lang == "golang") return std::string("ai/interpret/knowledge/go.kdb");
		if (lang == "rs" || lang == "rust") return std::string("ai/interpret/knowledge/rs.kdb");
		if (lang == "objc" || lang == "objective-c" || lang == "objectivec") return std::string("ai/interpret/knowledge/objc.kdb");
		if (lang == "swift") return std::string("ai/interpret/knowledge/swift.kdb");
		if (lang == "kotlin" || lang == "kt") return std::string("ai/interpret/knowledge/kotlin.kdb");
		if (lang == "ruby" || lang == "rb") return std::string("ai/interpret/knowledge/ruby.kdb");
		if (lang == "perl" || lang == "pl") return std::string("ai/interpret/knowledge/perl.kdb");
		if (lang == "lua") return std::string("ai/interpret/knowledge/lua.kdb");
		if (lang == "sh" || lang == "shell" || lang == "bash") return std::string("ai/interpret/knowledge/shell.kdb");
		if (lang == "scala") return std::string("ai/interpret/knowledge/scala.kdb");
		if (lang == "dart") return std::string("ai/interpret/knowledge/dart.kdb");
		if (lang == "r") return std::string("ai/interpret/knowledge/r.kdb");
		if (lang == "matlab") return std::string("ai/interpret/knowledge/matlab.kdb");
		if (lang == "groovy") return std::string("ai/interpret/knowledge/groovy.kdb");
		return std::string("ai/interpret/knowledge/cpp.kdb");
	}

	int Ckeywords::run_file(const char *path, const char *lang, const char *kdb, int trace)
	{
		CcodeKnowledge knowledge;
		CcodeLexer lexer;
		CcodeParser parser;
		Ckeyword_tree tree;
		Ckeyword_exec ctx;
		std::vector<CodeToken> tokens;
		std::string language = lang ? lang : "cpp";
		std::string knowledge_path = (kdb && kdb[0]) ? std::string(kdb) : this->default_kdb(language);
		int rc;

		this->nodes = 0;
		this->keyword_nodes = 0;
		this->parse_errors = 0;
		this->steps = 0;
		this->gaps = 0;
		this->output.clear();

		if (language == "sql")
		{
			Ckeyword_sql sql;
			this->output.clear();
			rc = sql.run_file(path, this->output);
			printf("%s", this->output.c_str());
			if (!this->output.empty() && this->output[this->output.size() - 1] != '\n') printf("\n");
			printf("keywords_source=%s language=sql parse_errors=0 nodes=0 keyword_nodes=0 steps=0 gaps=0 result=%s\n",
				path ? path : "", rc == 0 ? "pass" : "fail");
			this->main_return_value = rc == 0 ? 0 : 1;
			return this->main_return_value;
		}

		if (0 != knowledge.load((char *)knowledge_path.c_str()))
		{
			printf("keywords_error=knowledge_load_failed path=%s\n", knowledge_path.c_str());
			this->main_return_value = 1;
			return 1;
		}
		lexer.knowledge = knowledge;
		if (lexer.scan((char *)path, tokens) < 0)
		{
			printf("keywords_error=source_open_failed path=%s\n", path ? path : "");
			this->main_return_value = 1;
			return 1;
		}
		parser.knowledge = knowledge;
		if (language == "c" || language == "cpp" || language == "java") preprocess_conditions(tokens);
		if (language == "php") php_expand_alt(tokens);
		parser.parse_tokens(tokens);
		this->parse_errors = parser.errors;
		if (0 != tree.build(parser.root))
		{
			this->nodes = tree.nodes;
			this->keyword_nodes = tree.keywords;
		}

		ctx.language = language;
		ctx.trace = trace;
		rc = ctx.exec(tree.root);
		this->output = ctx.output;
		this->steps = ctx.steps;
		this->gaps = ctx.gaps;
		printf("%s", this->output.c_str());
		if (!this->output.empty() && this->output[this->output.size() - 1] != '\n') printf("\n");
		printf("keywords_source=%s language=%s parse_errors=%d nodes=%d keyword_nodes=%d steps=%lld gaps=%d result=%s\n",
			path ? path : "", language.c_str(), this->parse_errors, this->nodes, this->keyword_nodes,
			this->steps, this->gaps,
			(rc == 0 && this->parse_errors == 0 && ctx.control != n_keyword::ControlFlow::error) ? "pass" : "fail");
		this->main_return_value = (rc == 0 && this->parse_errors == 0 &&
			ctx.control != n_keyword::ControlFlow::error) ? 0 : 1;
		return this->main_return_value;
	}

	int Ckeywords::write_temp(const std::string &text, std::string &path)
	{
		char name[L_tmpnam];
		FILE *fp;

		if (!tmpnam(name)) return 1;
		fp = fopen(name, "wb");
		if (!fp) return 1;
		if (!text.empty()) fwrite(text.data(), 1, text.size(), fp);
		fclose(fp);
		path = name;
		return 0;
	}

	int Ckeywords::run_cmd()
	{
		if (this->s_source.empty())
		{
			printf("keywords_error=missing_source\n");
			return 1;
		}
		if (this->s_lang.empty()) this->s_lang = this->detect_lang(this->s_source);
		if (this->s_kdb.empty()) this->s_kdb = this->default_kdb(this->s_lang);
		return this->run_file(this->s_source.c_str(), this->s_lang.c_str(), this->s_kdb.c_str(), this->trace);
	}

	int Ckeywords::eval_cmd()
	{
		std::string path;
		std::string source = this->s_source;
		int rc;

		if (source.empty())
		{
			printf("keywords_error=missing_source\n");
			return 1;
		}
		if (this->s_lang.empty()) this->s_lang = "cpp";
		if (this->s_kdb.empty()) this->s_kdb = this->default_kdb(this->s_lang);
		if (this->s_lang != "py" && this->s_lang != "python" && this->s_lang != "sql")
		{
			//CLI eval wraps an expression in the shared C-like parser; all
			//keyword-profile languages except Python/SQL accept the trailing ';'.
			if (source.find(';') == std::string::npos) source += ";\n";
		}
		else if (!source.empty() && source[source.size() - 1] != '\n')
		{
			source += "\n";
		}
		if (0 != this->write_temp(source, path))
		{
			printf("keywords_error=temp_write_failed\n");
			return 1;
		}
		rc = this->run_file(path.c_str(), this->s_lang.c_str(), this->s_kdb.c_str(), this->trace);
		remove(path.c_str());
		return rc;
	}

	int Ckeywords::trace_cmd()
	{
		this->trace = 1;
		return this->run_cmd();
	}

	int Ckeywords::status_cmd()
	{
		int scanned = 0;
		int gaps = 0;
		int types = 0;
		int control = 0;
		int literals = 0;
		int modifiers = 0;
		int functions = 0;
		int classes = 0;
		int other = 0;
		int i;
		std::string gap_words;

		for (i = 0; keyword_words[i]; ++i)
		{
			n_keyword::Ckeyword *k = make_keyword_all(keyword_words[i]);
			n_keyword::KeywordKind kind;
			if (!k) continue;
			kind = k->resolve_kind();
			++scanned;
			switch (kind)
			{
			case n_keyword::KeywordKind::type_: ++types; break;
			case n_keyword::KeywordKind::if_:
			case n_keyword::KeywordKind::else_:
			case n_keyword::KeywordKind::elif_:
			case n_keyword::KeywordKind::while_:
			case n_keyword::KeywordKind::for_:
			case n_keyword::KeywordKind::do_:
			case n_keyword::KeywordKind::switch_:
			case n_keyword::KeywordKind::case_:
			case n_keyword::KeywordKind::default_:
			case n_keyword::KeywordKind::break_:
			case n_keyword::KeywordKind::continue_:
			case n_keyword::KeywordKind::return_:
			case n_keyword::KeywordKind::pass_: ++control; break;
			case n_keyword::KeywordKind::literal_: ++literals; break;
			case n_keyword::KeywordKind::modifier_: ++modifiers; break;
			case n_keyword::KeywordKind::function_: ++functions; break;
			case n_keyword::KeywordKind::class_:
			case n_keyword::KeywordKind::enum_:
			case n_keyword::KeywordKind::typedef_: ++classes; break;
			case n_keyword::KeywordKind::gap_:
				++gaps;
				if (gap_words.size() < 2000)
				{
					if (!gap_words.empty()) gap_words += ",";
					gap_words += keyword_words[i];
				}
				break;
			default: ++other; break;
			}
			delete k;
		}
		{
			int executable = types + control + literals + functions + classes;
			int recognized = scanned - gaps;
			printf("keywords version=0.2 keywords=%d recognized=%d executable=%d specifier=%d other=%d gap=%d status=%s\n",
				scanned, recognized, executable, modifiers, other, gaps, gaps ? "partial" : "ready");
			printf("keywords keyword_categories type=%d control=%d literal=%d modifier=%d function=%d class=%d other=%d\n",
				types, control, literals, modifiers, functions, classes, other);
		}
		if (!gap_words.empty()) printf("keywords gap_words=%s\n", gap_words.c_str());
		printf("keywords actions=run,eval,trace,status\n");
		printf("keywords languages=c,cpp,java,php,py,js,ts,cs,go,rs,objc,swift,kotlin,ruby,perl,lua,sh,scala,dart,r,matlab,groovy,sql (profile-driven)\n");
		printf("keywords node_results=on keyword_results=on scope_chain=on\n");
		return 0;
	}

	int Ckeywords::help(void *p)
	{
		printf("Usage: keywords <action> <source> [knowledge.kdb] [--lang c|cpp|java|php|py|js|ts|cs|go|rs|objc|swift|kotlin|ruby|perl|lua|sh|scala|dart|r|matlab|groovy|sql] [--trace]\n");
		printf("Example: keywords run ai/interpret/validation/samples/cpp/fib.cpp --lang cpp\n");
		printf("         keywords eval \"print(1+2)\" --lang py\n");
		this->action_help(keywords_action, (int)KEYWORDS_ACTION_COUNT);
		return 0;
	}

	int Ckeywords::do_action(void *a)
	{
		if (this->action == (ACTION_T)KeywordsAtcion::run) return this->run_cmd();
		if (this->action == (ACTION_T)KeywordsAtcion::eval) return this->eval_cmd();
		if (this->action == (ACTION_T)KeywordsAtcion::trace_run) return this->trace_cmd();
		if (this->action == (ACTION_T)KeywordsAtcion::status) return this->status_cmd();
		return this->help();
	}

	int Ckeywords::deal_cmd(int argc, char *argv[])
	{
		int i;

		if (argc < 2) return this->help();
		this->cmd.argc = argc;
		this->cmd.argv = argv;
		this->action = this->get_action(keywords_action, (int)KEYWORDS_ACTION_COUNT, argv[1]);
		if (this->action == 0)
		{
			printf("keywords_error=unknown_action action=%s\n", argv[1]);
			this->main_return_value = 2;
			this->help();
			return 2;
		}
		this->s_source.clear();
		this->s_kdb.clear();
		this->s_lang.clear();
		this->trace = 0;
		for (i = 2; i < argc; ++i)
		{
			if (0 == strcmp(argv[i], "--lang") && i + 1 < argc)
			{
				this->s_lang = argv[++i];
			}
			else if (0 == strcmp(argv[i], "--kdb") && i + 1 < argc)
			{
				this->s_kdb = argv[++i];
			}
			else if (0 == strcmp(argv[i], "--trace"))
			{
				this->trace = 1;
			}
			else if (this->s_source.empty())
			{
				this->s_source = argv[i];
			}
			else if (this->s_kdb.empty())
			{
				this->s_kdb = argv[i];
			}
			else
			{
				printf("keywords_error=unexpected_argument value=%s\n", argv[i]);
				return 1;
			}
		}
		return this->do_action();
	}
}

#ifndef KEYWORDS_TEST
#define KEYWORDS_TEST 0//1
#endif

#if KEYWORDS_TEST
#include "all/all_h_include.h"
int main(int argc, char *argv[])
{
	WHERE_I;

	return 0;
}
#endif
