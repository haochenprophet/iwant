#ifndef UNSIGNED_H
#define UNSIGNED_H

#include "keyword.h"

namespace n_unsigned {
	class Cunsigned :public n_keyword::Ckeyword
	{
	public:
		Cunsigned();
		int my_init(void *p=nullptr);
	};
}

using namespace n_unsigned;

#endif
