#include "gets.h"

#ifndef CGETS_BUFSIZE
#define CGETS_BUFSIZE 65536
#endif
#include <stdio.h>
#include <errno.h>
#include <limits.h>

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

char* Cgets::gets_c(char* str, size_t size)
{
	//Safe bounded replacement for the removed C11 gets().  Reads at most
	//size-1 bytes, strips one trailing newline/CR, and consumes the rest of an
	//overlong line so the stream stays line-aligned.  On truncation the
	//returned string is still valid but errno is set to EOVERFLOW.
	char* ret;
	size_t n;
	int overflow = 0;

	if (str == nullptr || size == 0 || size > (size_t)INT_MAX)
	{
		errno = EINVAL;
		return nullptr;
	}
	ret = fgets(str, (int)size, stdin);
	if (ret == nullptr) return nullptr;
	n = strlen(str);
	if (n > 0 && str[n - 1] == '\n')
	{
		str[--n] = '\0';
	}
	else if (n + 1 == size && !feof(stdin))
	{
		int ch;

		overflow = 1;
		while ((ch = fgetc(stdin)) != EOF && ch != '\n') {}
	}
	if (n > 0 && str[n - 1] == '\r') str[--n] = '\0';
	if (overflow) errno = EOVERFLOW;
	return ret;
}

char* Cgets::gets_c(char* str)
{
	//The C11-removed gets() has no destination capacity and cannot be made
	//memory-safe.  Keep the symbol for source compatibility, but fail safely
	//instead of overflowing the caller's buffer.  Use gets_c(str, size) or
	//fgets().
	(void)str;
	errno = EINVAL;
	return nullptr;
}

#ifndef GETS_TEST
#define GETS_TEST 0//1
#endif

#if GETS_TEST
#include "all/all_h_include.h"
int main(int argc, char *argv[])
{
	std::cout << "GETS_TEST\n\n";

	return 0;
}
#endif 