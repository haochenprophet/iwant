#ifndef __ALIGNOF_H
#define __ALIGNOF_H

#include "keyword.h"

namespace n___alignof {
	class C__alignof :public n_keyword::Ckeyword
	{
	public:
		C__alignof();
		int my_init(void *p=nullptr);
	};
}

using namespace n___alignof;

#endif
