#ifndef BOOL_H
#define BOOL_H

#include "keyword.h"

namespace n_bool {
	class Cbool :public n_keyword::Ckeyword
	{
	public:
		Cbool();
		int my_init(void *p=nullptr);
	};
}

using namespace n_bool;

#endif
