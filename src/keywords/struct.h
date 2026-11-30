#ifndef STRUCT_H
#define STRUCT_H

#include "keyword.h"

namespace n_struct {
	class Cstruct :public n_keyword::Ckeyword
	{
	public:
		Cstruct();
		int my_init(void *p=nullptr);
	};
}

using namespace n_struct;

#endif
