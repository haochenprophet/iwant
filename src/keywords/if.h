#ifndef IF_H
#define IF_H

#include "keyword.h"

namespace n_if {
	class Cif :public n_keyword::Ckeyword
	{
	public:
		Cif();
		int my_init(void *p=nullptr);
		int execute(n_keyword::Ccontext *ctx);
	};
}

using namespace n_if;

#endif
