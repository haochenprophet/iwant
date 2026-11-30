#ifndef SHORT_H
#define SHORT_H

#include "keyword.h"

namespace n_short {
	class Cshort :public n_keyword::Ckeyword
	{
	public:
		Cshort();
		int my_init(void *p=nullptr);
	};
}

using namespace n_short;

#endif
