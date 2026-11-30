#ifndef __PROPERTY_H
#define __PROPERTY_H

#include "keyword.h"

namespace n___property {
	class C__property :public n_keyword::Ckeyword
	{
	public:
		C__property();
		int my_init(void *p=nullptr);
		int execute(n_keyword::Ccontext *ctx);
	};
}

using namespace n___property;

#endif
