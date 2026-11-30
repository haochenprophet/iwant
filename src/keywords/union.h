#ifndef UNION_H
#define UNION_H

#include "keyword.h"

namespace n_union {
	class Cunion :public n_keyword::Ckeyword
	{
	public:
		Cunion();
		int my_init(void *p=nullptr);
	};
}

using namespace n_union;

#endif
