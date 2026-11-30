#ifndef ARRAY_H
#define ARRAY_H

#include "keyword.h"

namespace n_array {
	class Carray :public n_keyword::Ckeyword
	{
	public:
		Carray();
		int my_init(void *p=nullptr);
	};
}

using namespace n_array;

#endif
