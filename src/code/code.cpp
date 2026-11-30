#include "code.h"
#if CODE_ACTION_USE_GEN
#include "code_action_gen_compat.i"
#else
#include "code_action.i"
#endif
#include "template/temp_def.h"
#include <fstream>
#include <algorithm>
#include <string>
#include <vector>
#include <stdlib.h>

int Ccode::my_init(void *p)
{
	this->name = "Ccode";
	this->alias = "code";
	this->temp = GLOBAL_CLASS_TEMP;
	this->s_tag = "[tag]";
	this->s_cpp_tag = ".cpp";
	this->s_cpp_rep = " ";//not empty, can use one space
	this->st = "";
	this->init_file();
	this->se = EXTERN_KEYWOED;
	this->s_term= ".cpp";
	this->s_extra = "";
	this->code_buf = nullptr;
	this->s_kdb = getenv("CODE_KDB") ? getenv("CODE_KDB") : "code.kdb";
	return 0;
}

Ccode::Ccode()
{
	this->my_init();
	if (0 == this->allot((int)CODE_BUF_LEN, (void **)&this->code_buf)) exit(-1);//allot memory fail
}

Ccode::~Ccode()
{
	this->delete_allot((void **)&this->code_buf);
}

int Ccode::init_file(char * url )
{
	if (url)//init path
	{
		this->file_h.f_name = url;
		this->file_cpp.f_name = url;
		this->file_func.f_name = url;
		this->file_h.f_name += GLOBAL_CODE_H;
		this->file_cpp.f_name += GLOBAL_CODE_I;
		this->file_func.f_name += GLOBAL_CODE_FUNC_I;
		return 0;
	}

	this->file_h.f_name = GLOBAL_CODE_H;
	this->file_cpp.f_name = GLOBAL_CODE_I;
	this->file_func.f_name = GLOBAL_CODE_FUNC_I;
	return 0;
}

int Ccode::set_package_action(void *p)
{
	if (!(this->action&(ACTION_T)CodeAtcion::set_package)) return -1;
	if (this->package.length() < 1) return -1;

	this->file_h.f_name = this->package+"_"+GLOBAL_CODE_H;
	this->file_cpp.f_name = this->package + "_"+GLOBAL_CODE_I;
	this->file_func.f_name = this->package + "_"+GLOBAL_CODE_FUNC_I;
	return 0;
}

int Ccode::create_action(void *p)
{
	if (!p) return -1;
	this->st = GLOBAL_CLASS_TEMP;//global_class string template
	this->sp = (string *)p;
	this->s_replace(this->sp, &this->s_cpp_tag, &this->s_cpp_rep);//	std::cout << *this->sp<<endl;//test ok
	this->s_replace(&this->st, &this->s_tag, this->sp);// this->sp= clas name

	if (this->action&(ACTION_T)CodeAtcion::create_c)
	{
		std::cout << this->st;//test
		this->file_cpp.f_append(&this->st);//Cclass class; //test ok
	}

/*//remove create  extern to .h file
	if (this->action&(ACTION_T)CodeAtcion::create_h) {
		this->se = EXTERN_KEYWOED;
		this->se += this->st;//	std::cout << this->se;//test ok
		this->file_h.f_append(&this->se); //extern Cclass class; //test ok
	}
*/
	if (this->action&(ACTION_T)CodeAtcion::create_func) {
		this->st = ADD_ME_TEMP;//note change tag template
		this->sp = (string *)p;//*.cpp
		this->s_replace(this->sp, &this->s_cpp_tag, &this->s_cpp_rep);//	std::cout << *this->sp<<endl;//test ok
		this->s_replace(&this->st, &this->s_tag, this->sp);// this->sp= clas name
		this->s_replace(&this->st, (char*)" .", (char *)".");// replace " .where()" to ".where()"
		this->file_func.f_append(&this->st);//p->addMe(g_[tag].where());
	}
	return 0;
}

int Ccode::func(void *p)//this ext function for object class and should be optimization
{
	if (this->action&(ACTION_T)CodeAtcion::create_h || this->action&(ACTION_T)CodeAtcion::create_c || this->action&(ACTION_T)CodeAtcion::create_func)
	{
		this->create_action(p);
	}

	return 0;
}

int Ccode::create(char * cp)//cp point class name
{
	if(cp==nullptr) return -1;
	
	std::cout<<cp<<endl;//test

	return 0;
}

void Ccode::create_head()
{
	if (this->action&(ACTION_T)CodeAtcion::create_h) {
		this->file_h.create();

		if (this->action&(ACTION_T)CodeAtcion::set_package)
		{
			sprintf(this->code_buf, G_CODE_H_DEFINE_PACKAGE,this->upper_str.c_str(), this->upper_str.c_str());//package upper
			this->file_h.f_append(this->code_buf);//Cclass class; //test
			sprintf(this->code_buf, G_CODE_ALL_H_PACKAGE, this->package.c_str());
			this->file_h.f_append(this->code_buf);
		}
		else
		{
			this->file_h.f_append((char *)G_CODE_H_DEFINE);//Cclass class; //test
			this->file_h.f_append((char *)G_CODE_ALL_H);
		}

	}

	if (this->action&(ACTION_T)CodeAtcion::create_c)	{
		this->file_cpp.create();//create file

		if (this->action&(ACTION_T)CodeAtcion::set_package)
		{
			sprintf(this->code_buf, G_CODE_I_DEFINE_PACKAGE, this->upper_str.c_str(),this->upper_str.c_str());
			this->file_cpp.f_append(this->code_buf);//Cclass class; //test
			sprintf(this->code_buf, G_CODE_ALL_H_PACKAGE, this->package.c_str());
			this->file_cpp.f_append(this->code_buf);
		}
		else
		{
			this->file_cpp.f_append((char *)G_CODE_I_DEFINE);
			this->file_cpp.f_append((char *)G_CODE_ALL_H);//Cclass class; //test
		}
	}

	if (this->action&(ACTION_T)CodeAtcion::create_func) {
		this->file_func.create();


		if (this->action&(ACTION_T)CodeAtcion::set_package)
		{
			sprintf(this->code_buf, G_CODE_FUNC_I_DEFINE_PACKAGE,this->upper_str.c_str(),this->upper_str.c_str());
			this->file_func.f_append(this->code_buf);//Cclass class; //test
			sprintf(this->code_buf, G_CODE_ADD_OBJECT_PACKAGE, this->package.c_str());
			this->file_func.f_append(this->code_buf);
		}
		else
		{
			this->file_func.f_append((char *)G_CODE_FUNC_I_DEFINE);
			this->file_func.f_append((char *)G_CODE_ADD_OBJECT);
		}
	}

}

void Ccode::create_tail()
{
	if (this->action&(ACTION_T)CodeAtcion::create_h) {
		
		if (this->action&(ACTION_T)CodeAtcion::create_func) {
			if (this->action&(ACTION_T)CodeAtcion::set_package)
			{
				sprintf(this->code_buf, G_CODE_ADD_OBJECT_H_PACKAGE,this->package.c_str());
				this->file_h.f_append(this->code_buf);//Cclass class; //test
			}
			else
			{
				this->file_h.f_append((char *)G_CODE_ADD_OBJECT_H);//h
			}
		}

		this->file_h.f_append((char *)"#endif\n");//G_CODE_FUNC_I
	}

	if (this->action&(ACTION_T)CodeAtcion::create_c){
		this->file_cpp.f_append((char *)"\t#include \"");//is
		if (this->action&(ACTION_T)CodeAtcion::set_package)
		{
			sprintf(this->code_buf, GLOBAL_CODE_FUNC_I_PACKAGE, this->package.c_str());
			this->file_cpp.f_append(this->code_buf);//Cclass class; //test
		}
		else
		{
			this->file_cpp.f_append((char *)GLOBAL_CODE_FUNC_I);//#include "g_code_func.i"
		}
		this->file_cpp.f_append((char *)"\"\n#endif\n");//is
	}

	if (this->action&(ACTION_T)CodeAtcion::create_func) {
		this->file_func.f_append((char *)"\n}\n");
		this->file_func.f_append((char *)"#endif\n");//i
	}
}

int Ccode::create_cmd(int argc, char *argv[])
{
	Cpath p;
	p.s_term = this->s_term;
	this->set_package_action();//package_file_name
	this->create_head();
	do {
		argc--; if (argc<1)	break;
		p.s_url = argv[argc];
		p.list_s(0);
		p.execute((Object *)this);//p->execute c->func  ,Cross-class execute method
	} while (argc>0);
	this->create_tail();
	return 0;
}

static bool code_is_intel_word(const char *word)
{
	return 0 == strcmp(word, "lang") || 0 == strcmp(word, "tokenize") || 0 == strcmp(word, "parse") || 0 == strcmp(word, "store") || 0 == strcmp(word, "check") || 0 == strcmp(word, "ir") || 0 == strcmp(word, "gen") || 0 == strcmp(word, "verify") || 0 == strcmp(word, "debug") || 0 == strcmp(word, "selfhost") || 0 == strcmp(word, "repair") || 0 == strcmp(word, "actiongen") || 0 == strcmp(word, "scan") || 0 == strcmp(word, "opt") || 0 == strcmp(word, "tree") || 0 == strcmp(word, "tree_find") || 0 == strcmp(word, "vcs") || 0 == strcmp(word, "opt-flow") || 0 == strcmp(word, "tree-flow");//P89: opt-flow|tree-flow answer "--help" from the data help file
}

//Command line help words accepted before/after a command word.
static bool code_is_help_word(const char *word)
{
	if (nullptr == word) return false;
	if (0 == strcmp(word, "help")) return true;
	if (0 == strcmp(word, "-h")) return true;
	if (0 == strcmp(word, "--help")) return true;
	if (0 == strcmp(word, "-help")) return true;
	if (0 == strcmp(word, "/?")) return true;
	return false;
}

//Topics served by the data driven help file (tree/tree_find use Ccode::tree_help;
//opt-flow/tree-flow are help topics for the external pipeline tools; tools lists
//the ai/code-package tools).
static bool code_is_data_help_topic(const char *topic)
{
	if (nullptr == topic) return false;
	return 0 == strcmp(topic, "general") || 0 == strcmp(topic, "opt") || 0 == strcmp(topic, "scan") || 0 == strcmp(topic, "gen") || 0 == strcmp(topic, "verify") || 0 == strcmp(topic, "debug") || 0 == strcmp(topic, "opt-flow") || 0 == strcmp(topic, "tree-flow") || 0 == strcmp(topic, "tools");
}

//One data driven help record: "help <topic> <priority> <body...>"
struct CodeHelpEntry
{
	std::string topic;
	int priority;
	std::string body;
};

static bool code_help_priority_less(const CodeHelpEntry &a, const CodeHelpEntry &b)
{
	return a.priority < b.priority;
}

static bool code_help_topic_priority_less(const CodeHelpEntry &a, const CodeHelpEntry &b)
{
	if (a.topic != b.topic) return a.topic < b.topic;
	return a.priority < b.priority;
}

//Parse "help <topic> <priority> <body>"; body is the rest of the line.
static bool code_parse_help_line(const std::string &line, std::string &topic, int &priority, std::string &body)
{
	size_t pos = 5;//skip the "help " prefix
	size_t start;

	while (pos < line.size() && (' ' == line[pos] || '\t' == line[pos])) ++pos;
	start = pos;
	while (pos < line.size() && ' ' != line[pos] && '\t' != line[pos]) ++pos;
	if (pos == start) return false;
	topic = line.substr(start, pos - start);

	while (pos < line.size() && (' ' == line[pos] || '\t' == line[pos])) ++pos;
	start = pos;
	while (pos < line.size() && ' ' != line[pos] && '\t' != line[pos]) ++pos;
	if (pos == start) return false;
	priority = atoi(line.substr(start, pos - start).c_str());

	while (pos < line.size() && (' ' == line[pos] || '\t' == line[pos])) ++pos;
	body = line.substr(pos);
	return !body.empty();
}

//Resolve the data driven help file path: CODE_HELP_FILE or the package default.
static const char *code_help_file_path()
{
	const char *path = getenv(CODE_HELP_FILE_ENV);

	if (nullptr == path || '\0' == path[0]) path = CODE_HELP_FILE_DEFAULT;
	return path;
}

//Load every "help <topic> <priority> <body>" record from CODE_HELP_FILE.
//Return false when the data file can not be opened; an opened file may yield 0 records.
static bool code_load_help_entries(std::vector<CodeHelpEntry> &entries)
{
	std::ifstream in;
	std::string line;

	entries.clear();
	in.open(code_help_file_path(), std::ios::binary);
	if (!in.is_open()) return false;//no help database: caller falls back
	while (std::getline(in, line))
	{
		CodeHelpEntry entry;

		if (!line.empty() && '\r' == line[line.size() - 1]) line.resize(line.size() - 1);
		if (0 != line.compare(0, 5, "help ")) continue;
		if (!code_parse_help_line(line, entry.topic, entry.priority, entry.body)) continue;
		entries.push_back(entry);
	}
	in.close();
	return true;
}

//True when the data driven help file can be opened for reading.
static bool code_help_file_readable()
{
	std::ifstream in;

	in.open(code_help_file_path(), std::ios::binary);
	if (!in.is_open()) return false;
	in.close();
	return true;
}

//Append in to out as a JSON string body: escape quote, backslash, CR, LF and tab.
static void code_help_json_escape(std::string &out, const std::string &in)
{
	size_t i;

	for (i = 0; i < in.size(); ++i)
	{
		char c = in[i];
		if ('"' == c || '\\' == c) { out += '\\'; out += c; }
		else if ('\n' == c) out += "\\n";
		else if ('\r' == c) out += "\\r";
		else if ('\t' == c) out += "\\t";
		else out += c;
	}
}

int Ccode::knowledge_cmd()
{
	CcodeKnowledge k;

	if (0 != k.load((char *)this->s_kdb.c_str())) return -1;
	k.summary();
	return 0;
}

int Ccode::tokenize_cmd()
{
	CcodeLexer lex;
	std::vector<CodeToken> tokens;

	if (0 != lex.knowledge.load((char *)this->s_kdb.c_str())) return -1;
	if (lex.scan((char *)this->s_source.c_str(), tokens) < 0) return -1;
	lex.dump(tokens);
	return 0;
}

int Ccode::parse_cmd()
{
	CcodeParser p;

	p.s_term = this->s_kdb;
	if (0 != p.parse_file((char *)this->s_source.c_str())) return -1;
	return p.errors > 0 ? 1 : 0;
}

int Ccode::store_cmd()
{
	CcodeStore st;
	int errors;

	if (0 == this->s_mode.compare("import-json"))
	{
		if (0 != st.import_json((char *)this->s_kdb.c_str())) return -1;
		st.summary();
		errors = st.validate();
		printf("store_errors=%d\n", errors);
		if (this->s_source.empty())
		{
			printf("Error:import-json needs an output kdb path\n");
			return -1;
		}
		if (0 != st.export_kdb((char *)this->s_source.c_str())) return -1;
		printf("store_export=%s\n", this->s_source.c_str());
		return errors > 0 ? 1 : 0;
	}
	if (0 != st.load((char *)this->s_kdb.c_str())) return -1;
	st.summary();
	st.db_status();
	errors = st.validate();
	printf("store_errors=%d\n", errors);
	if (0 == this->s_mode.compare("export"))
	{
		if (this->s_source.empty())
		{
			printf("Error:store export needs an output path\n");
			return -1;
		}
		if (0 != st.export_kdb((char *)this->s_source.c_str())) return -1;
		printf("store_export=%s\n", this->s_source.c_str());
	}
	else if (0 == this->s_mode.compare("export-json"))
	{
		if (this->s_source.empty())
		{
			printf("Error:store export-json needs an output path\n");
			return -1;
		}
		if (0 != st.export_json((char *)this->s_source.c_str())) return -1;
	}
	return errors > 0 ? 1 : 0;
}

int Ccode::check_cmd()
{
	CcodeSemantic s;

	s.s_term = this->s_kdb;
	if (0 != s.check_file((char *)this->s_source.c_str())) return -1;
	return s.errors > 0 ? 1 : 0;
}

int Ccode::ir_cmd()
{
	CcodeIR ir;

	ir.s_term = this->s_kdb;
	if (ir.build_file((char *)this->s_source.c_str()) < 0) return -1;
	ir.dump();
	return ir.parser.errors > 0 ? 1 : 0;
}

int Ccode::gen_cmd()
{
	CcodeGen g;

	g.s_term = this->s_kdb;
	if (!this->s_style.empty())
	{
		int style = atoi(this->s_style.c_str());
		if (style < 0 || style > 1)
		{
			printf("Error:unsupported style:%s (0|1)\n", this->s_style.c_str());
			return -1;
		}
		g.style = style;
	}
	if (0 != g.gen_file((char *)this->s_source.c_str(), (char *)this->s_mode.c_str(),
		this->s_out.empty() ? nullptr : (char *)this->s_out.c_str())) return -1;
	return g.parser.errors > 0 ? 1 : 0;
}

int Ccode::verify_cmd()
{
	CcodeVerify v;

	v.s_term = this->s_kdb;
	return v.verify_file((char *)this->s_source.c_str(), (char *)this->s_mode.c_str());
}

int Ccode::debug_cmd()
{
	CcodeDebug d;

	d.s_term = this->s_kdb;
	return d.debug_file((char *)this->s_source.c_str(), (char *)this->s_mode.c_str(),
		this->s_out.empty() ? nullptr : (char *)this->s_out.c_str());
}

int Ccode::selfhost_cmd()
{
	CcodeSelfGen g;

	if (g.load_words((char *)this->s_source.c_str()) < 0) return -1;
	return g.gen_all((char *)this->s_out.c_str());
}

int Ccode::repair_cmd()
{
	CcodeRepair r;

	r.s_term = this->s_kdb;
	return r.repair_file((char *)this->s_source.c_str(), (char *)this->s_mode.c_str(),
		this->s_out.empty() ? nullptr : (char *)this->s_out.c_str());
}

int Ccode::actiongen_cmd()
{
	CcodeActionGen g;

	if (g.load_spec((char *)this->s_source.c_str()) < 0) return -1;
	if (0 == this->s_mode.compare("compat")) return g.gen_compat((char *)this->s_out.c_str());
	return g.gen_all((char *)this->s_out.c_str());
}

int Ccode::scan_cmd()
{
	CcodeScan s;

	s.s_term = this->s_kdb;
	return s.scan_dir((char *)this->s_source.c_str(), (char *)this->s_mode.c_str(),
		this->s_out.empty() ? nullptr : (char *)this->s_out.c_str());
}

int Ccode::opt_cmd()
{
	CcodeOptimize o;

	o.s_term = this->s_kdb;
	//P85: --rules/--range on the command line win over CODE_OPT_RULES/CODE_OPT_RANGE
	if (!this->s_style.empty() && 0 != o.apply_cli_options(this->s_style.c_str())) return -1;
	if (!this->s_extra.empty() && 0 != o.apply_cli_options(this->s_extra.c_str())) return -1;
	return o.run((char *)this->s_source.c_str(),
		this->s_mode.empty() ? nullptr : (char *)this->s_mode.c_str(),
		this->s_out.empty() ? nullptr : (char *)this->s_out.c_str());
}

int Ccode::tree_cmd()
{
	Ccode_tree tree;

	if (this->s_source.empty())
	{
		printf("Error:tree needs a <source_file>\n");
		this->tree_help();
		return 1;
	}
	tree.s_term = this->s_kdb;
	if (tree.build_file((char *)this->s_source.c_str(),
		this->s_mode.empty() ? nullptr : (char *)this->s_mode.c_str()) < 0)
	{
		printf("Hint:code_cli.exe help tree\n");
		return -1;
	}
	tree.dump();
	tree.stats();
	if (!this->s_out.empty() && tree.export_json((char *)this->s_out.c_str()) < 0) return -1;
	return 0;
}

int Ccode::tree_find_cmd()
{
	Ccode_tree tree;
	std::vector<int> hits;
	std::string kind = this->s_mode;
	std::string name = this->s_out;
	const char *mode = "exact";
	const char *max_env = nullptr;
	const char *json_path = nullptr;
	unsigned int total = 0;
	long max_hits = 0;
	size_t i;

	if (this->s_source.empty() || this->s_mode.empty())
	{
		if (this->s_source.empty()) printf("Error:tree_find needs a <source_file>\n");
		if (this->s_mode.empty()) printf("Error:tree_find needs a <kind>\n");
		this->tree_help();
		return 1;
	}
	tree.s_term = this->s_kdb;
	if (tree.build_file((char *)this->s_source.c_str(), nullptr) < 0)
	{
		printf("Hint:code_cli.exe help tree\n");
		return -1;
	}
	tree.find(kind.empty() ? nullptr : kind.c_str(), name.empty() ? nullptr : name.c_str(), hits);
	if (hits.empty() && !name.empty())
	{
		//exact name match failed: retry with substring contains mode
		mode = "contains";
		tree.find_contains(kind.empty() ? nullptr : kind.c_str(), name.c_str(), hits);
	}
	if (hits.empty())
	{
		printf("tree_find=none mode=%s kind=%s name=%s\n", mode, kind.c_str(), name.c_str());
		printf("Hint:check <kind>|<name>, see:code_cli.exe help tree\n");
		return 1;
	}
	total = (unsigned int)hits.size();
	max_env = getenv("CODE_TREE_FIND_MAX");
	if (max_env && '\0' != max_env[0])
	{
		char *end = nullptr;
		max_hits = strtol(max_env, &end, 10);
		if (end != max_env && max_hits > 0 && hits.size() > (size_t)max_hits)
			hits.resize((size_t)max_hits);
	}
	for (i = 0; i < hits.size(); ++i)
	{
		CodeTreeItem &item = tree.items[(size_t)hits[i]];
		printf("tree_match index=%d path=%s line=%d type=%s\n", hits[i],
			tree.path_of(hits[i]).c_str(), item.line, item.type.c_str());
	}
	json_path = getenv("CODE_TREE_FIND_JSON");
	if (json_path && '\0' != json_path[0])
	{
		std::ofstream out;
		std::string text = tree.to_json_hits(hits);

		out.open(json_path, std::ios::binary);
		if (!out.is_open())
		{
			printf("Error:can not create tree json:%s\n", json_path);
			return -1;
		}
		out << text;
		out.close();
		printf("tree_find_json=%s hits=%u\n", json_path, (unsigned int)hits.size());
	}
	printf("tree_find=ok matches=%u mode=%s kind=%s name=%s total=%u\n", (unsigned int)hits.size(), mode,
		kind.c_str(), name.c_str(), total);
	return 0;
}

int Ccode::vcs_cmd()
{
	Ccode_vcs vcs;

	return vcs.run(this->s_args);
}

int Ccode::vcs_help()
{
	Ccode_vcs vcs;

	return vcs.cmd_help();
}

int Ccode::do_action(void *a)
{
	if (this->action == (ACTION_T)CodeAtcion::lang) this->set_main_ret(this->knowledge_cmd());
	else if (this->action == (ACTION_T)CodeAtcion::tokenize) this->set_main_ret(this->tokenize_cmd());
	else if (this->action == (ACTION_T)CodeAtcion::parse) this->set_main_ret(this->parse_cmd());
	else if (this->action == (ACTION_T)CodeAtcion::store) this->set_main_ret(this->store_cmd());
	else if (this->action == (ACTION_T)CodeAtcion::check) this->set_main_ret(this->check_cmd());
	else if (this->action == (ACTION_T)CodeAtcion::ir) this->set_main_ret(this->ir_cmd());
	else if (this->action == (ACTION_T)CodeAtcion::gen) this->set_main_ret(this->gen_cmd());
	else if (this->action == (ACTION_T)CodeAtcion::verify) this->set_main_ret(this->verify_cmd());
	else if (this->action == (ACTION_T)CodeAtcion::debug) this->set_main_ret(this->debug_cmd());
	else if (this->action == (ACTION_T)CodeAtcion::selfhost) this->set_main_ret(this->selfhost_cmd());
	else if (this->action == (ACTION_T)CodeAtcion::repair) this->set_main_ret(this->repair_cmd());
	else if (this->action == (ACTION_T)CodeAtcion::actiongen) this->set_main_ret(this->actiongen_cmd());
	else if (this->action == (ACTION_T)CodeAtcion::scan) this->set_main_ret(this->scan_cmd());
	else if (this->action == (ACTION_T)CodeAtcion::opt) this->set_main_ret(this->opt_cmd());
	else if (this->action == (ACTION_T)CodeAtcion::tree) this->set_main_ret(this->tree_cmd());
	else if (this->action == (ACTION_T)CodeAtcion::tree_find) this->set_main_ret(this->tree_find_cmd());
	else if (this->action == (ACTION_T)CodeAtcion::vcs) this->set_main_ret(this->vcs_cmd());
	else return -1;
	return 0;
}

int Ccode::deal_cmd(int argc, char *argv[])
{
	//this->list_cmd(argc, argv);//test
	if (argc < 2)	return this->help();
	if (code_is_help_word(argv[1]))
	{
		if (argc > 2 && 0 == strcmp(argv[2], "--json"))
		{
			this->s_mode = "--json";//help --json [topic]
			if (argc > 3) this->s_source = argv[3];//optional json topic
		}
		else if (argc > 2) this->s_source = argv[2];//help topic|all
		this->set_main_ret(this->help());
		return 0;
	}
	if (code_is_intel_word(argv[1]))
	{
		if (0 == strcmp(argv[1], "lang")) this->action = (ACTION_T)CodeAtcion::lang;
		if (0 == strcmp(argv[1], "tokenize")) this->action = (ACTION_T)CodeAtcion::tokenize;
		if (0 == strcmp(argv[1], "parse")) this->action = (ACTION_T)CodeAtcion::parse;
		if (0 == strcmp(argv[1], "store")) this->action = (ACTION_T)CodeAtcion::store;
		if (0 == strcmp(argv[1], "check")) this->action = (ACTION_T)CodeAtcion::check;
		if (0 == strcmp(argv[1], "ir")) this->action = (ACTION_T)CodeAtcion::ir;
		if (0 == strcmp(argv[1], "gen")) this->action = (ACTION_T)CodeAtcion::gen;
		if (0 == strcmp(argv[1], "verify")) this->action = (ACTION_T)CodeAtcion::verify;
		if (0 == strcmp(argv[1], "debug")) this->action = (ACTION_T)CodeAtcion::debug;
		if (0 == strcmp(argv[1], "selfhost")) this->action = (ACTION_T)CodeAtcion::selfhost;
		if (0 == strcmp(argv[1], "repair")) this->action = (ACTION_T)CodeAtcion::repair;
		if (0 == strcmp(argv[1], "actiongen")) this->action = (ACTION_T)CodeAtcion::actiongen;
		if (0 == strcmp(argv[1], "scan")) this->action = (ACTION_T)CodeAtcion::scan;
		if (0 == strcmp(argv[1], "opt")) this->action = (ACTION_T)CodeAtcion::opt;
		if (0 == strcmp(argv[1], "tree")) this->action = (ACTION_T)CodeAtcion::tree;
		if (0 == strcmp(argv[1], "tree_find")) this->action = (ACTION_T)CodeAtcion::tree_find;
		if (0 == strcmp(argv[1], "vcs")) this->action = (ACTION_T)CodeAtcion::vcs;
		if (this->action == (ACTION_T)CodeAtcion::vcs)
		{
			int j;

			this->s_args.clear();
			for (j = 2; j < argc; ++j) this->s_args.push_back(argv[j]);
			this->s_kdb = "code.kdb";
			return this->do_action();
		}
		if (this->action == (ACTION_T)CodeAtcion::lang)
		{
			if (argc > 2) this->s_kdb = argv[2];
		}
		else if (this->action == (ACTION_T)CodeAtcion::store)
		{
			if (argc > 2) this->s_kdb = argv[2];
			if (argc > 3) this->s_mode = argv[3];
			if (argc > 4) this->s_source = argv[4];
		}
		else if (this->action == (ACTION_T)CodeAtcion::scan)
		{
			if (argc > 2) this->s_source = argv[2];
			if (argc > 3) this->s_mode = argv[3];
			if (argc > 4) this->s_out = argv[4];
		}
		else if (this->action == (ACTION_T)CodeAtcion::selfhost || this->action == (ACTION_T)CodeAtcion::actiongen)
		{
			if (argc > 2) this->s_source = argv[2];
			if (argc > 3) this->s_out = argv[3];
			if (this->action == (ACTION_T)CodeAtcion::actiongen && argc > 4) this->s_mode = argv[4];
		}
		else if (this->action == (ACTION_T)CodeAtcion::gen || this->action == (ACTION_T)CodeAtcion::verify || this->action == (ACTION_T)CodeAtcion::debug || this->action == (ACTION_T)CodeAtcion::repair || this->action == (ACTION_T)CodeAtcion::opt || this->action == (ACTION_T)CodeAtcion::tree || this->action == (ACTION_T)CodeAtcion::tree_find)
		{
			if (argc > 2) this->s_source = argv[2];
			if (argc > 3) this->s_kdb = argv[3];
			if (argc > 4) this->s_mode = argv[4];
			if (argc > 5) this->s_out = argv[5];
			if (this->action == (ACTION_T)CodeAtcion::gen && argc > 6) this->s_style = argv[6];
			if (this->action == (ACTION_T)CodeAtcion::opt)
			{
				//P85: opt CLI options follow the out slot: argv[6] and argv[7].
				//Windows PowerShell drops an empty "" argument, so an option can
				//also land in the out slot: a leading -- there is an option too.
				const char *first_opt = (argc > 6) ? argv[6] : nullptr;
				const char *second_opt = (argc > 7) ? argv[7] : nullptr;

				if (argc > 5 && 0 == strncmp(argv[5], "--", 2))
				{
					second_opt = first_opt;
					first_opt = argv[5];
					this->s_out.clear();
				}
				if (nullptr != first_opt) this->s_style = first_opt;
				if (nullptr != second_opt) this->s_extra = second_opt;
			}
		}
		else
		{
			if (argc > 2) this->s_source = argv[2];
			if (argc > 3) this->s_kdb = argv[3];
		}
		{
			int i;//help word can follow the command or any argument
			for (i = 2; i < argc; ++i)
			{
				if (!code_is_help_word(argv[i])) continue;
				if (this->action == (ACTION_T)CodeAtcion::tree || this->action == (ACTION_T)CodeAtcion::tree_find)
				{
					this->set_main_ret(this->tree_help());
				}
				else
				{
					//data driven help: opt|scan|gen|verify|debug ... --help
					if (this->intel_help(argv[1]) < 1) printf("Hint:code_cli.exe help\n");
					this->set_main_ret(0);
				}
				return 0;
			}
		}
		if (this->s_kdb.empty()) this->s_kdb = "code.kdb";
		return this->do_action();
	}
	//get action
	if (argc < 4) this->action = ((int)CodeAtcion::create_c | (int)CodeAtcion::create_func | (int)CodeAtcion::create_h);
	if (this->action == 0) this->action = this->get_action(code_action, (int)CODE_ACTION_COUNT, argv[3]);
	if (this->action == 0) this->action = atoll(argv[3]);//no name 
	if (this->action == 0) return -1;
	if (argc > 2) {
		this->action |= (ACTION_T)CodeAtcion::set_package;
		this->package = argv[2];//<pack_name>
		this->set_upper_str(this->package);//uper_package
	 }
	if (this->action&(ACTION_T)CodeAtcion::create_h || this->action&(ACTION_T)CodeAtcion::create_c || this->action&(ACTION_T)CodeAtcion::create_func)
	{
		this->init_file(argv[1]);//add path
		this->create_cmd(argc, argv);
	}

	return 0;
}

//Load "help <topic> <priority> <body>" records from CODE_HELP_FILE (default
//knowledge/help_text.kdb) and print the bodies matching topic, ordered by priority.
//Return the printed body count; an unreadable file or 0 matches returns 0.
int Ccode::intel_help(const char *topic)
{
	std::vector<CodeHelpEntry> entries;
	std::vector<CodeHelpEntry> hits;
	size_t i;
	int count = 0;

	if (nullptr == topic || '\0' == topic[0]) return 0;
	if (!code_load_help_entries(entries)) return 0;//no help database: caller falls back
	for (i = 0; i < entries.size(); ++i)
	{
		if (0 != entries[i].topic.compare(topic)) continue;
		hits.push_back(entries[i]);
	}
	if (hits.empty()) return 0;
	std::stable_sort(hits.begin(), hits.end(), code_help_priority_less);
	for (i = 0; i < hits.size(); ++i)
	{
		printf("%s\n", hits[i].body.c_str());
		++count;
	}
	return count;
}

//Print every "help <topic> <priority> <body>" record from CODE_HELP_FILE as one
//line of JSON: {"schema":"help_text/1","topics":[{"topic":"..","priority":N,"body":".."}]}
//An empty topic selects all records ordered by topic then priority, a non-empty
//topic selects only its records. Return the printed record count; an unreadable
//data file returns 0 without output (an opened file still prints a valid array).
int Ccode::intel_help_json(const char *topic)
{
	std::vector<CodeHelpEntry> entries;
	std::string text = "{\"schema\":\"help_text/1\",\"topics\":[";
	size_t i;
	int count = 0;

	if (!code_load_help_entries(entries)) return 0;//no help database: caller falls back
	if (nullptr != topic && '\0' != topic[0])
	{
		std::vector<CodeHelpEntry> hits;

		for (i = 0; i < entries.size(); ++i)
		{
			if (0 != entries[i].topic.compare(topic)) continue;
			hits.push_back(entries[i]);
		}
		entries.swap(hits);
	}
	std::stable_sort(entries.begin(), entries.end(), code_help_topic_priority_less);
	for (i = 0; i < entries.size(); ++i)
	{
		if (count > 0) text += ',';
		text += "{\"topic\":\"";
		code_help_json_escape(text, entries[i].topic);
		text += "\",\"priority\":";
		text += std::to_string((long long)entries[i].priority);
		text += ",\"body\":\"";
		code_help_json_escape(text, entries[i].body);
		text += "\"}";
		++count;
	}
	text += "]}";
	printf("%s\n", text.c_str());
	return count;
}

int Ccode::tree_help()
{
	if (this->intel_help("tree") > 0) return 0;//data driven help wins

	Ccode_tree tree;

	return tree.help();//help text lives in Ccode_tree (code_tree.cpp)
}

int Ccode::help(void *p)
{
	bool help_json = (0 == this->s_mode.compare("--json"));
	bool data_topic;

	if (help_json)
	{
		const char *topic = this->s_source.empty() ? nullptr : this->s_source.c_str();

		if (!code_help_file_readable())
		{
			printf("Error:help data file missing, set CODE_HELP_FILE to knowledge\\help_text.kdb\n");
			return 1;
		}
		this->intel_help_json(topic);//machine readable help is the only output
		return 0;
	}
	if (0 == this->s_source.compare("all"))
	{
		std::vector<CodeHelpEntry> entries;
		std::vector<std::string> topics;
		size_t i;

		if (code_load_help_entries(entries) && !entries.empty())
		{
			for (i = 0; i < entries.size(); ++i)
			{
				if (std::find(topics.begin(), topics.end(), entries[i].topic) == topics.end())
					topics.push_back(entries[i].topic);
			}
			std::sort(topics.begin(), topics.end());
			for (i = 0; i < topics.size(); ++i) printf("topic: %s\n", topics[i].c_str());
			return 0;
		}
		this->s_source.clear();
		return this->help();//no data help file: fall back to the built in total help
	}
	if (0 == this->s_source.compare("vcs")) return this->vcs_help();
	data_topic = code_is_data_help_topic(this->s_source.c_str());
	if (0 == this->s_source.compare("tree") || 0 == this->s_source.compare("tree_find"))
		return this->tree_help();
	if (data_topic)
	{
		if (this->intel_help(this->s_source.c_str()) > 0) return 0;
		printf("Error:unknown help topic:%s\n", this->s_source.c_str());
		printf("Hint:data help file missing, set CODE_HELP_FILE to knowledge\\help_text.kdb\n");
		printf("Help topics:help | help tree | help tree_find\n");
		return 1;
	}
	if (!this->s_source.empty())
	{
		printf("Error:unknown help topic:%s\n", this->s_source.c_str());
		printf("Help topics:help | help tree | help tree_find\n");
		return 1;
	}
	this->intel_help("general");//data driven general help first, then the built in help
	printf("Usage:code_cli.exe <command> [args]\n");
	printf("Example:code_cli.exe tree samples\\tree_sample.cpp knowledge\\cpp.kdb\n");
	printf("Help topics:help | help tree | help tree_find\n");
	printf("Any command also accepts -h|--help, e.g.:code_cli.exe tree --help\n");
	printf("Legacy generator:code_cli.exe <src_path> <pack_name> <action>\n");
	this->action_help(code_action, (int)CODE_ACTION_COUNT);
	return 0;
}

#ifndef CODE_TEST
#define CODE_TEST 0//1
#endif

#if CODE_TEST

int main(int argc, char *argv[])
{
	if (argc < 2) {WHERE_I;}
	Ccode c;
	c.add_global_objects();
	if (argc < 2) { c.my_family(); return -1; }
	c.dispatch_cmd(argc, argv);
	return 0;
/*
	if (argc < 2)	return c.help();
	c.action = (ACTION_T)CodeAtcion::create_h + (ACTION_T)CodeAtcion::create_c + (ACTION_T)CodeAtcion::create_func;
	return c.deal_cmd(argc,argv);
*/
}
#endif 