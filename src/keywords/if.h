#ifndef IF_H
#define IF_H

#include "keyword.h"

namespace n_if {
	class Cif :public n_keyword::Ckeyword
	{
	public:
		Cif();
		int my_init(void *p=nullptr);
	};
}

using namespace n_if;

#endif
