#ifndef KEYWORD_CONTEXT_H
#define KEYWORD_CONTEXT_H

#include "keyword_value.h"
#include "keyword_scope.h"

#include <map>
#include <string>
#include <vector>

namespace n_keyword {

	enum class ControlFlow
	{
		none = 0,
		break_,
		continue_,
		return_,
		goto_,
		error,
	};

	//Ccontext: execution context passed down the code tree.
	//Keywords receive this pointer, read the current node through the IAST hooks and
	//call eval/exec recursively. Every keyword stores its own result; Ccontext stores
	//the running result, return value, scope chain, output and budget.
	//AST hooks are pure virtual so src/keywords does not depend on a separate interpreter package.
	class Ccontext
	{
	public:
		Ccontext *parent;
		Cscope *scope;
		ControlFlow control;
		Cvalue result;
		Cvalue return_value;
		std::string goto_label;
		std::string output;
		std::string language;
		int depth;
		int max_depth;
		long long steps;
		long long max_steps;
		int gaps;
		void *current;//current AST node
		std::map<std::string, Cfunction*> *functions;
	private:
		std::map<std::string, Cfunction*> owned_functions;
		bool owns_functions;
	public:
		Ccontext(Ccontext *parent = nullptr);
		virtual ~Ccontext();

		//AST interface, implemented by Ckeyword_exec in keyword_exec.cpp
		virtual int node_child_count() = 0;
		virtual void *node_child(int index) = 0;
		virtual const char *node_child_kind(int index) = 0;
		virtual const char *node_child_value(int index) = 0;
		//any-node accessors (needed by switch/case and nested keyword handlers)
		virtual int node_child_count(void *node) = 0;
		virtual void *node_child(void *node, int index) = 0;
		virtual const char *node_child_kind(void *node, int index) = 0;
		virtual const char *node_child_value(void *node, int index) = 0;
		virtual const char *node_kind() = 0;
		virtual const char *node_value() = 0;
		virtual int eval(void *node, Cvalue &out) = 0;
		virtual int exec(void *node) = 0;
		virtual int call_function(const std::string &name, std::vector<Cvalue> &args, Cvalue &out) = 0;
		virtual int call_builtin(const std::string &name, std::vector<Cvalue> &args, Cvalue &out) = 0;

		//scope chain
		int push_scope();
		int pop_scope();
		int declare(const std::string &name, const Cvalue &v);
		int get(const std::string &name, Cvalue &out);
		int set(const std::string &name, const Cvalue &v);

		//functions (global table; closures are a documented gap)
		int define_function(const std::string &name, const std::vector<std::string> &params, void *body);

		//flow control
		int set_control(ControlFlow c);
		int set_goto(const std::string &label);
		bool stopped() const;
		int reset_control();
		int tick();
		int emit(const std::string &text);
		int error(const std::string &text);
		int gap(const std::string &word);
	};
}

using namespace n_keyword;

#endif
