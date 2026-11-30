#ifndef ENDFOREACH_H
#define ENDFOREACH_H

#include "keyword.h"

namespace n_endforeach {
	class Cendforeach :public n_keyword::Ckeyword
	{
	public:
		Cendforeach();
		int my_init(void *p=nullptr);
		int execute(n_keyword::Ccontext *ctx);
	};
}

using namespace n_endforeach;

#endif
