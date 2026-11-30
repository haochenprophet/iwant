#ifndef INTERPRET_CONTEXT_H
#define INTERPRET_CONTEXT_H

#include "runtime/context.h"
#include "interpret/interpret_node.h"

#include <string>
#include <vector>

namespace n_interpret {

	//Cexec_context: concrete execution context. It implements the AST hooks that
	//keywords use (child access, eval, exec) and the expression evaluator.
	class Cexec_context : public n_runtime::Ccontext
	{
	public:
		long long eval_count;
		long long exec_count;
		int trace;
	public:
		Cexec_context(n_runtime::Ccontext *parent = nullptr);
		~Cexec_context();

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

		int eval(void *node, n_runtime::Cvalue &out);
		int exec(void *node);
		int call_function(const std::string &name, std::vector<n_runtime::Cvalue> &args,
			n_runtime::Cvalue &out);
		int call_builtin(const std::string &name, std::vector<n_runtime::Cvalue> &args,
			n_runtime::Cvalue &out);
	private:
		Cnode *as_node(void *p);
		int eval_ident(Cnode *n, n_runtime::Cvalue &out);
		int eval_binary(Cnode *n, n_runtime::Cvalue &out);
		int eval_unary(Cnode *n, n_runtime::Cvalue &out);
		int eval_call(Cnode *n, n_runtime::Cvalue &out);
		int eval_index(Cnode *n, n_runtime::Cvalue &out);
		int assign(Cnode *lhs, const n_runtime::Cvalue &v);
		int exec_block(Cnode *n);
		int apply_binary(const std::string &op, const n_runtime::Cvalue &a,
			const n_runtime::Cvalue &b, n_runtime::Cvalue &out);
	};
}

using namespace n_interpret;

#endif
