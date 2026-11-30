#ifndef TEMPLATE_H
#define TEMPLATE_H

#include "keyword.h"

namespace n_template {
	class Ctemplate :public n_keyword::Ckeyword
	{
	public:
		Ctemplate();
		int my_init(void *p=nullptr);
	};
}

using namespace n_template;

#endif
