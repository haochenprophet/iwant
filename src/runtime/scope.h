#ifndef RUNTIME_SCOPE_H
#define RUNTIME_SCOPE_H

#include "runtime/value.h"

#include <map>
#include <string>
#include <vector>

namespace n_runtime {

	//Cfunction: a callable defined by the interpreted source (name/params/body node).
	class Cfunction
	{
	public:
		std::string name;
		std::vector<std::string> params;
		void *body;
	public:
		Cfunction();
		~Cfunction();
	};

	//Cscope: lexical variable scope chain. Functions live in Ccontext (global table
	//until closures are implemented), variables follow the parent chain.
	class Cscope
	{
	public:
		Cscope *parent;
		std::map<std::string, Cvalue> vars;
	public:
		Cscope(Cscope *parent = nullptr);
		~Cscope();
		int declare(const std::string &name, const Cvalue &v);
		bool has(const std::string &name) const;
		int get(const std::string &name, Cvalue &out) const;
		int set(const std::string &name, const Cvalue &v);
	};
}

using namespace n_runtime;

#endif
