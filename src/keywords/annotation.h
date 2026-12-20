#ifndef ANNOTATION_H
#define ANNOTATION_H

#include "keyword.h"

namespace n_annotation {
	class Cannotation :public n_keyword::Ckeyword
	{
	public:
		Cannotation();
		int my_init(void *p=nullptr);
		int execute(n_keyword::Ccontext *ctx);
	};
}

using namespace n_annotation;

#endif
