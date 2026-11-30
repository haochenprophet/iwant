#ifndef IN_H
#define IN_H

#include "keyword.h"

namespace n_in {
	class Cin :public n_keyword::Ckeyword
	{
	public:
		Cin();
		int my_init(void *p=nullptr);
	};
}

using namespace n_in;

#endif
