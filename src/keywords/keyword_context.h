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
	struct Cclass_field
	{
		std::string name;
		std::string type;
	};

	struct Cclass_method
	{
		std::string name;
		std::vector<std::string> params;
		void *body;
		Cclass_method() : body(nullptr) {}
	};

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
		std::map<std::string, std::vector<Cclass_field> > *classes;
		std::map<std::string, std::vector<Cclass_method> > *methods;
		std::vector<Cfunction*> *lambdas;
	private:
		std::map<std::string, Cfunction*> owned_functions;
		std::map<std::string, std::vector<Cclass_field> > owned_classes;
		std::map<std::string, std::vector<Cclass_method> > owned_methods;
		std::vector<Cfunction*> owned_lambdas;
		bool owns_functions;
		bool owns_classes;
		bool owns_lambdas;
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
		Cfunction *make_lambda(const std::vector<std::string> &params, void *body);
		int define_function(const std::string &name, const std::vector<std::string> &params,
			const std::vector<void*> &defaults, void *body);//Round 082: parameter defaults

		//classes/structs (field metadata; methods and inheritance are gaps)
		int define_class(const std::string &name);
		int add_class_field(const std::string &name, const std::string &field, const std::string &type);
		int inherit_class(const std::string &name, const std::string &base);
		bool has_class(const std::string &name);
		Cvalue make_object(const std::string &name);
		int add_class_method(const std::string &name, const std::string &method,
			const std::vector<std::string> &params, void *body);
		bool find_class_method(const std::string &name, const std::string &method, Cclass_method &out);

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
