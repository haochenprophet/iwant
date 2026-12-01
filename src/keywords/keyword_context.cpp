#include "keyword_context.h"

namespace n_keyword {

	Ccontext::Ccontext(Ccontext *parent)
	{
		this->parent = parent;
		this->control = ControlFlow::none;
		this->depth = parent ? parent->depth + 1 : 0;
		this->max_depth = parent ? parent->max_depth : 256;
		this->steps = 0;
		this->max_steps = parent ? parent->max_steps : 1000000;
		this->gaps = 0;
		this->current = nullptr;
		this->language = parent ? parent->language : std::string();
		if (parent)
		{
			this->scope = new Cscope(parent->scope);
			this->functions = parent->functions;
			this->owns_functions = false;
		}
		else
		{
			this->scope = new Cscope(nullptr);
			this->functions = &this->owned_functions;
			this->owns_functions = true;
		}
	}

	Ccontext::~Ccontext()
	{
		if (this->scope)
		{
			delete this->scope;
			this->scope = nullptr;
		}
		if (this->owns_functions)
		{
			std::map<std::string, Cfunction*>::iterator it;
			for (it = this->owned_functions.begin(); it != this->owned_functions.end(); ++it)
			{
				delete it->second;
			}
			this->owned_functions.clear();
		}
	}

	int Ccontext::push_scope()
	{
		this->scope = new Cscope(this->scope);
		return 0;
	}

	int Ccontext::pop_scope()
	{
		Cscope *old = this->scope;

		if (!old) return 1;
		this->scope = old->parent;
		delete old;
		return 0;
	}

	int Ccontext::declare(const std::string &name, const Cvalue &v)
	{
		if (!this->scope) return 1;
		return this->scope->declare(name, v);
	}

	int Ccontext::get(const std::string &name, Cvalue &out)
	{
		if (!this->scope) return 1;
		return this->scope->get(name, out);
	}

	int Ccontext::set(const std::string &name, const Cvalue &v)
	{
		if (!this->scope) return 1;
		return this->scope->set(name, v);
	}

	int Ccontext::define_function(const std::string &name, const std::vector<std::string> &params, void *body)
	{
		Cfunction *f;
		std::map<std::string, Cfunction*>::iterator it;

		if (name.empty() || !this->functions) return 1;
		it = this->functions->find(name);
		if (it != this->functions->end())
		{
			delete it->second;
			this->functions->erase(it);
		}
		f = new Cfunction();
		f->name = name;
		f->params = params;
		f->body = body;
		(*this->functions)[name] = f;
		return 0;
	}

	int Ccontext::set_control(ControlFlow c)
	{
		this->control = c;
		return 0;
	}

	int Ccontext::set_goto(const std::string &label)
	{
		this->goto_label = label;
		this->control = ControlFlow::goto_;
		return 0;
	}

	bool Ccontext::stopped() const
	{
		return this->control != ControlFlow::none;
	}

	int Ccontext::reset_control()
	{
		this->control = ControlFlow::none;
		return 0;
	}

	int Ccontext::tick()
	{
		++this->steps;
		if (this->max_steps > 0 && this->steps > this->max_steps)
		{
			return this->error("step budget exceeded");
		}
		return 0;
	}

	int Ccontext::emit(const std::string &text)
	{
		this->output += text;
		return 0;
	}

	int Ccontext::error(const std::string &text)
	{
		this->output += "error: ";
		this->output += text;
		this->output += "\n";
		this->control = ControlFlow::error;
		return 1;
	}

	int Ccontext::gap(const std::string &word)
	{
		++this->gaps;
		this->output += "[gap] keyword not implemented: ";
		this->output += word;
		this->output += "\n";
		return 1;
	}
}

//#define CONTEXT_TEST 0//1
#if CONTEXT_TEST
int main()
{
	//Ccontext is abstract; concrete execution is tested in keywords/keyword_exec
	return 0;
}
#endif
