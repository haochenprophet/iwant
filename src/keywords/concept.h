#ifndef CONCEPT_H
#define CONCEPT_H

#include "keyword.h"

namespace n_concept {
	class Cconcept :public n_keyword::Ckeyword
	{
	public:
		Cconcept();
		int my_init(void *p=nullptr);
	};
}

using namespace n_concept;

#endif
