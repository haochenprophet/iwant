#ifndef KEYWORD_EXEC_H
#define KEYWORD_EXEC_H

#include "keyword_context.h"
#include "keyword_node.h"

#include <string>
#include <vector>

namespace n_keyword {

	class Ckeyword_tree;

	//Ckeyword_exec: concrete execution context. It implements the AST hooks that
	//keywords use (child access, eval, exec) and the expression evaluator.
	class Ckeyword_exec : public n_keyword::Ccontext
	{
	public:
		long long eval_count;
		long long exec_count;
		int trace;
	public:
		Ckeyword_exec(n_keyword::Ccontext *parent = nullptr);
		~Ckeyword_exec();

		int node_child_count();
		void *node_child(int index);
		const char *node_child_kind(int index);
		const char *node_child_value(int index);
		int node_child_count(void *node);
		void *node_child(void *node, int index);
		const char *node_child_kind(void *node, int index);
		const char *node_child_value(void *node, int index);
		const char *node_kind();
		const char *node_value();

		int eval(void *node, n_keyword::Cvalue &out);
		int exec(void *node);
		int exec_tree(Ckeyword_tree &tree);//Round 073: run a built tree, inheriting its language
		int call_function(const std::string &name, std::vector<n_keyword::Cvalue> &args,
			n_keyword::Cvalue &out);
		int call_method(n_keyword::Cvalue &object, const std::string &name,
			std::vector<n_keyword::Cvalue> &args, n_keyword::Cvalue &out);
		int call_lambda(Cfunction *f, std::vector<n_keyword::Cvalue> &args, n_keyword::Cvalue &out);
		int call_builtin(const std::string &name, std::vector<n_keyword::Cvalue> &args,
			n_keyword::Cvalue &out);
	private:
		Ckeyword_node *as_node(void *p);
		int eval_ident(Ckeyword_node *n, n_keyword::Cvalue &out);
		int eval_binary(Ckeyword_node *n, n_keyword::Cvalue &out);
		int eval_unary(Ckeyword_node *n, n_keyword::Cvalue &out);
		int eval_call(Ckeyword_node *n, n_keyword::Cvalue &out);
		int eval_index(Ckeyword_node *n, n_keyword::Cvalue &out);
		int eval_member(Ckeyword_node *n, n_keyword::Cvalue &out);
		int assign(Ckeyword_node *lhs, const n_keyword::Cvalue &v);
		int exec_block(Ckeyword_node *n);
		int exec_sequence(Ckeyword_node *n);
		int apply_binary(const std::string &op, const n_keyword::Cvalue &a,
			const n_keyword::Cvalue &b, n_keyword::Cvalue &out);
	};
}

using namespace n_keyword;

#endif
