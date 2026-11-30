#ifndef _IFDEF_H
#define _IFDEF_H

#include "keyword.h"

namespace n__ifdef {
	class C_ifdef :public n_keyword::Ckeyword
	{
	public:
		C_ifdef();
		int my_init(void *p=nullptr);
	};
}

using namespace n__ifdef;

#endif
