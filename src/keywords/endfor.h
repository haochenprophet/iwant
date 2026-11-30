#ifndef ENDFOR_H
#define ENDFOR_H

#include "keyword.h"

namespace n_endfor {
	class Cendfor :public n_keyword::Ckeyword
	{
	public:
		Cendfor();
		int my_init(void *p=nullptr);
	};
}

using namespace n_endfor;

#endif
