#ifndef DELETE_H
#define DELETE_H

#include "keyword.h"

namespace n_delete {
	class Cdelete :public n_keyword::Ckeyword
	{
	public:
		Cdelete();
		int my_init(void *p=nullptr);
	};
}

using namespace n_delete;

#endif
