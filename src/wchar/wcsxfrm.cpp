#include "wcsxfrm.h"
int Cwcsxfrm::my_init(void *p)
{
	this->name = "Cwcsxfrm";
	this->alias = "wcsxfrm";
	return 0;
}

Cwcsxfrm::Cwcsxfrm()
{
	this->my_init();
}

Cwcsxfrm::~Cwcsxfrm()
{
}

size_t Cwcsxfrm::wcsxfrm_c(wchar_t* dest, const wchar_t* src, size_t n)
{
	return wcsxfrm(dest, src, n);
}

#ifndef WCSXFRM_TEST
#define WCSXFRM_TEST 0//1
#endif

#if WCSXFRM_TEST
#include "all/all_h_include.h"
int main(int argc, char *argv[])
{
	std::cout << "WCSXFRM_TEST\n\n";
	return 0;
}
#endif
