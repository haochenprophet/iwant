#include "gets.h"

#ifndef CGETS_BUFSIZE
#define CGETS_BUFSIZE 65536
#endif
#include <stdio.h>

int Cgets::my_init(void *p)
{
	this->name = "Cgets";
	this->alias = "gets";
	return 0;
}

Cgets::Cgets()
{
	this->my_init();
}

Cgets::~Cgets()
{

}

char* Cgets::gets_c(char* str)
{
	// gets() was removed in C11 because it cannot be bounded; this compatibility
	// wrapper reads at most CGETS_BUFSIZE-1 bytes (input longer than that is
	// truncated) and strips one trailing newline.  Prefer fgets().
	char* ret;

	if (str == nullptr) return nullptr;
	ret = fgets(str, CGETS_BUFSIZE, stdin);
	if (ret != nullptr)
	{
		size_t n = strlen(str);

		if (n > 0 && str[n - 1] == '\n') str[--n] = '\0';
		if (n > 0 && str[n - 1] == '\r') str[--n] = '\0';
	}
	return ret;
}

#ifndef GETS_TEST
#define GETS_TEST 0//1
#endif

#if GETS_TEST
#include "all/all_h_include.h"int main(int argc, char *argv[])
{
	std::cout << "GETS_TEST\n\n";

	return 0;
}
#endif 