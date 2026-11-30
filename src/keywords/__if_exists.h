#ifndef __IF_EXISTS_H
#define __IF_EXISTS_H

#include "keyword.h"

namespace n___if_exists {
	class C__if_exists :public n_keyword::Ckeyword
	{
	public:
		C__if_exists();
		int my_init(void *p=nullptr);
		int execute(n_keyword::Ccontext *ctx);
	};
}

using namespace n___if_exists;

#endif
