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
			this->classes = parent->classes;
			this->methods = parent->methods;
			this->lambdas = parent->lambdas;
			this->owns_functions = false;
			this->owns_classes = false;
			this->owns_lambdas = false;
		}
		else
		{
			this->scope = new Cscope(nullptr);
			this->functions = &this->owned_functions;
			this->classes = &this->owned_classes;
			this->methods = &this->owned_methods;
			this->lambdas = &this->owned_lambdas;
			this->owns_functions = true;
			this->owns_classes = true;
			this->owns_lambdas = true;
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
		if (this->owns_lambdas)
		{
			for (size_t i = 0; i < this->owned_lambdas.size(); ++i) delete this->owned_lambdas[i];
			this->owned_lambdas.clear();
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
		return this->define_function(name, params, std::vector<void*>(), body);
	}

	int Ccontext::define_function(const std::string &name, const std::vector<std::string> &params,
		const std::vector<void*> &defaults, void *body)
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
		f->defaults = defaults;//Round 082
		f->body = body;
		(*this->functions)[name] = f;
		return 0;
	}

	Cfunction *Ccontext::make_lambda(const std::vector<std::string> &params, void *body)
	{
		Cfunction *f = new Cfunction();
		f->name = "<lambda>";
		f->params = params;
		f->body = body;
		f->is_expression = true;
		if (this->lambdas) this->lambdas->push_back(f);
		return f;
	}

	int Ccontext::define_class(const std::string &name)
	{
		if (name.empty() || !this->classes) return 1;
		(*this->classes)[name].clear();
		if (this->methods) (*this->methods)[name].clear();
		return 0;
	}

	int Ccontext::add_class_field(const std::string &name, const std::string &field, const std::string &type)
	{
		Cclass_field f;
		if (name.empty() || field.empty() || !this->classes) return 1;
		f.name = field;
		f.type = type;
		(*this->classes)[name].push_back(f);
		return 0;
	}

	int Ccontext::inherit_class(const std::string &name, const std::string &base)
	{
		std::map<std::string, std::vector<Cclass_field> >::iterator bi;
		std::map<std::string, std::vector<Cclass_method> >::iterator mi;
		std::vector<Cclass_field> *dst;
		size_t i;

		if (name.empty() || base.empty() || name == base || !this->classes || !this->methods) return 1;
		bi = this->classes->find(base);
		if (bi == this->classes->end()) return 1;
		dst = &(*this->classes)[name];
		for (i = 0; i < bi->second.size(); ++i)
		{
			bool exists = false;
			size_t j;
			for (j = 0; j < dst->size(); ++j) if ((*dst)[j].name == bi->second[i].name) { exists = true; break; }
			if (!exists) dst->push_back(bi->second[i]);
		}
		mi = this->methods->find(base);
		if (mi != this->methods->end())
		{
			std::vector<Cclass_method> &dm = (*this->methods)[name];
			for (i = 0; i < mi->second.size(); ++i) dm.push_back(mi->second[i]);
		}
		return 0;
	}

	bool Ccontext::has_class(const std::string &name)
	{
		if (!this->classes) return false;
		return this->classes->find(name) != this->classes->end();
	}

	Cvalue Ccontext::make_object(const std::string &name)
	{
		Cvalue obj = Cvalue::make_object();
		std::map<std::string, std::vector<Cclass_field> >::iterator it;
		size_t i;
		std::string type;

		if (!this->classes) return obj;
		obj.fields["__class"] = Cvalue::make_string(name);
		it = this->classes->find(name);
		if (it == this->classes->end()) return obj;
		for (i = 0; i < it->second.size(); ++i)
		{
			type = it->second[i].type;
			if (type == "int" || type == "long" || type == "short" || type == "char" ||
				type == "unsigned" || type == "size_t") obj.fields[it->second[i].name] = Cvalue::make_int(0);
			else if (type == "float" || type == "double" || type == "real") obj.fields[it->second[i].name] = Cvalue::make_real(0.0);
			else if (type == "bool" || type == "boolean") obj.fields[it->second[i].name] = Cvalue::make_bool(false);
			else if (type == "string" || type == "std::string") obj.fields[it->second[i].name] = Cvalue::make_string("");
			else if (this->has_class(type)) obj.fields[it->second[i].name] = this->make_object(type);
			else obj.fields[it->second[i].name] = Cvalue::make_none();
		}
		return obj;
	}

	int Ccontext::add_class_method(const std::string &name, const std::string &method,
		const std::vector<std::string> &params, void *body)
	{
		Cclass_method m;
		if (name.empty() || method.empty() || !this->methods) return 1;
		m.name = method;
		m.params = params;
		m.body = body;
		(*this->methods)[name].push_back(m);
		return 0;
	}

	bool Ccontext::find_class_method(const std::string &name, const std::string &method, Cclass_method &out)
	{
		std::map<std::string, std::vector<Cclass_method> >::iterator it;
		size_t i;

		if (!this->methods) return false;
		it = this->methods->find(name);
		if (it == this->methods->end()) return false;
		for (i = it->second.size(); i > 0; --i)
		{
			if (it->second[i - 1].name == method)
			{
				out = it->second[i - 1];
				return true;
			}
		}
		return false;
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
