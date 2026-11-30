#ifndef __UUIDOF_H
#define __UUIDOF_H

#include "keyword.h"

namespace n___uuidof {
	class C__uuidof :public n_keyword::Ckeyword
	{
	public:
		C__uuidof();
		int my_init(void *p=nullptr);
	};
}

using namespace n___uuidof;

#endif
