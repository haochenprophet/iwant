#ifndef FALSE_H
#define FALSE_H

#include "keyword.h"

namespace n_false {
	class Cfalse :public n_keyword::Ckeyword
	{
	public:
		Cfalse();
		int my_init(void *p=nullptr);
	};
}

using namespace n_false;

#endif
