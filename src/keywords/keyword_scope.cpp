#include "keyword_scope.h"

namespace n_keyword {

	Cfunction::Cfunction()
	{
		this->body = nullptr;
		this->call_count = 0;
		this->is_expression = false;
	}

	Cfunction::~Cfunction()
	{
	}

	Cscope::Cscope(Cscope *parent)
	{
		this->parent = parent;
	}

	Cscope::~Cscope()
	{
	}

	int Cscope::declare(const std::string &name, const Cvalue &v)
	{
		if (name.empty()) return 1;
		this->vars[name] = v;
		return 0;
	}

	bool Cscope::has(const std::string &name) const
	{
		const Cscope *s = this;

		while (s)
		{
			if (s->vars.find(name) != s->vars.end()) return true;
			s = s->parent;
		}
		return false;
	}

	int Cscope::get(const std::string &name, Cvalue &out) const
	{
		const Cscope *s = this;

		while (s)
		{
			std::map<std::string, Cvalue>::const_iterator it = s->vars.find(name);
			if (it != s->vars.end())
			{
				out = it->second;
				return 0;
			}
			s = s->parent;
		}
		return 1;
	}

	int Cscope::set(const std::string &name, const Cvalue &v)
	{
		Cscope *s = this;

		while (s)
		{
			std::map<std::string, Cvalue>::iterator it = s->vars.find(name);
			if (it != s->vars.end())
			{
				it->second = v;
				return 0;
			}
			s = s->parent;
		}
		//assigning an undeclared name creates it in the current scope (dynamic languages)
		this->vars[name] = v;
		return 0;
	}
}

//#define SCOPE_TEST 0//1
#if SCOPE_TEST
int main()
{
	Cscope s;
	Cvalue v;
	s.declare("x", Cvalue::make_int(3));
	return s.get("x", v) == 0 && v.as_int() == 3 ? 0 : 1;
}
#endif
