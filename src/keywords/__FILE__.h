#ifndef __FILE___H
#define __FILE___H

#include "keyword.h"

namespace n___FILE__ {
	class C__FILE__ :public n_keyword::Ckeyword
	{
	public:
		C__FILE__();
		int my_init(void *p=nullptr);
		int execute(n_keyword::Ccontext *ctx);
	};
}

using namespace n___FILE__;

#endif
