#ifndef ENDSWITCH_H
#define ENDSWITCH_H

#include "keyword.h"

namespace n_endswitch {
	class Cendswitch :public n_keyword::Ckeyword
	{
	public:
		Cendswitch();
		int my_init(void *p=nullptr);
	};
}

using namespace n_endswitch;

#endif
