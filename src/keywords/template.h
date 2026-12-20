#ifndef KEYWORDS_TEMPLATE_H
#define KEYWORDS_TEMPLATE_H

#include "keyword.h"

namespace n_template {
	class Ctemplate :public n_keyword::Ckeyword
	{
	public:
		Ctemplate();
		int my_init(void *p=nullptr);
		int execute(n_keyword::Ccontext *ctx);
	};
}

using namespace n_template;

#endif
