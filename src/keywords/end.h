#ifndef END_H
#define END_H

#include "keyword.h"

namespace n_end {
	class Cend :public n_keyword::Ckeyword
	{
	public:
		Cend();
		int my_init(void *p=nullptr);
	};
}

using namespace n_end;

#endif
