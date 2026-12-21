#ifndef TREE_SPEC_H
#define TREE_SPEC_H

#include <map>
#include <string>
#include <vector>

namespace n_tree {

	//Universal tree categories. The string name is stored on the root node so
	//new problem domains can be added without changing the core data model.
	enum class CtreeCategory
	{
		generic = 0,
		file,
		source,
		code,
		knowledge,
		object,
		time,
		power,
		clock,
		reset,
		voltage,
		data,
		dependency,
		decision,
		custom,
	};

	const char *ctree_category_name(CtreeCategory category);
	CtreeCategory ctree_category_from_name(const std::string &name);


	//Ordered token stream retained by code/source builders for interpreter use.
	enum class CtreeTokenKind
	{
		identifier = 0,
		keyword = 1,
		number = 2,
		string = 3,
		operator_ = 4,
		punct = 5,
		comment = 6,
		newline = 7,
		indent = 8,
		dedent = 9,
		error = 10,
		eof = 11,
	};

	struct CtreeToken
	{
		int kind;
		std::string text;
		int line;
		int col;
		int end_line;
		int end_col;
		size_t offset;
		size_t length;
		CtreeToken()
			: kind((int)CtreeTokenKind::identifier), line(1), col(1), end_line(1), end_col(1),
			offset(0), length(0) {}
	};

	const char *ctree_token_kind_name(int kind);

	struct CtreeDiagnostic
	{
		std::string severity;//info/warning/error
		std::string code;//unknown-language/profile-missing/unterminated-string/...
		std::string message;
		int line;
		int col;
		size_t offset;
		size_t length;
		CtreeDiagnostic() : line(0), col(0), offset(0), length(0) {}
	};

	struct CtreeBuildOptions
	{
		std::string root_name;
		std::string language;
		std::string kind;
		std::string knowledge_dir;
		bool include_comments;
		bool include_expressions;
		bool include_relations;
		bool follow_symlinks;
		bool include_empty_dirs;
		bool source_only;
		int max_depth;
		size_t max_nodes;//0 = unlimited
		CtreeBuildOptions()
			: include_comments(true), include_expressions(true), include_relations(false),
			follow_symlinks(false), include_empty_dirs(true), source_only(false),
			max_depth(128), max_nodes(0) {}
	};

	//Declarative node used by knowledge/domain/object/time/spec builders.
	struct CtreeSpecNode
	{
		std::string id;
		std::string parent;
		std::string kind;
		std::string name;
		std::string value;
		std::map<std::string, std::string> attrs;
		long long start_time;
		long long at_time;
		long long end_time;
		double x;
		double y;
		double z;
		std::string object_uuid;
		int order;
		CtreeSpecNode()
			: start_time(0), at_time(0), end_time(0), x(0), y(0), z(0), order(0) {}
	};

	//A single tree specification. Nodes with empty parent attach to the synthetic
	//root described by kind/name/attrs; other nodes attach by parent id or name.
	struct CtreeSpec
	{
		std::string kind;
		std::string name;
		std::string domain;
		std::map<std::string, std::string> attrs;
		std::vector<CtreeSpecNode> nodes;
	};

	//Line-oriented spec text:
	//  tree <kind> <name>
	//  attr <key>=<value>
	//  node <id> [parent=<id>] [kind=<kind>] [name=<name>] [value=<text>] [x=.. y=.. z=..]
	//       [start=<unix>] [at=<unix>] [end=<unix>] [key=value ...]
	//Values may be quoted with double quotes; '#' starts a comment line.
	int ctree_spec_parse_text(const std::string &text, CtreeSpec &out, std::string *err = nullptr);
	int ctree_spec_validate(const CtreeSpec &spec, std::string *err = nullptr);

}

using namespace n_tree;

#endif
