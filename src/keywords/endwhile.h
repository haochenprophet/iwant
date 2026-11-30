#ifndef ENDWHILE_H
#define ENDWHILE_H

#include "keyword.h"

namespace n_endwhile {
	class Cendwhile :public n_keyword::Ckeyword
	{
	public:
		Cendwhile();
		int my_init(void *p=nullptr);
	};
}

using namespace n_endwhile;

#endif
